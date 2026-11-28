#include "Engine.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace loom
{

LoomEngine::LoomEngine()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (int i = 0; i < kMaxInstances; ++i)
    {
        levels[i].store (0.0f, std::memory_order_relaxed);
        scopeWrite[i].store (0, std::memory_order_relaxed);
        for (int k = 0; k < kScopeSize; ++k)
            scopeData[i][k] = 0.0f;
        for (int k = 0; k < kMaxParams; ++k)
            paramValues[i][k].store (nan, std::memory_order_relaxed);
    }
    midiEvents.reserve (512);
}

LoomEngine::~LoomEngine() = default;

void LoomEngine::prepare (double sampleRate)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    smoothCoefficient = (float) (1.0 - std::exp (-1.0 / (currentSampleRate * 0.008)));

    const std::lock_guard<std::mutex> sl (pendingLock);
    if (! pendingSpec.modules.empty())
        rebuild (pendingSpec);
}

void LoomEngine::reset()
{
    for (auto& n : graph)
        if (n.module != nullptr)
            n.module->reset();
}

void LoomEngine::setParam (int instanceId, int index, float value)
{
    if (instanceId < 0 || instanceId >= kMaxInstances || index < 0 || index >= kMaxParams)
        return;
    paramValues[instanceId][index].store (value, std::memory_order_relaxed);
}

void LoomEngine::setPatch (const PatchSpec& spec)
{
    {
        const std::lock_guard<std::mutex> sl (pendingLock);
        pendingSpec = spec;
        pendingValid = true;
        for (auto& m : pendingSpec.modules)
        {
            const auto* desc = Registry::find (m.type);
            if (desc == nullptr || m.id < 0 || m.id >= kMaxInstances)
                continue;
            for (size_t i = 0; i < desc->params.size(); ++i)
                paramValues[m.id][i].store (m.params[i], std::memory_order_relaxed);
        }
    }
    hasPending.store (true, std::memory_order_release);
}

void LoomEngine::applyPending()
{
    if (! hasPending.load (std::memory_order_acquire))
        return;

    PatchSpec spec;
    {
        std::unique_lock<std::mutex> lk (pendingLock, std::try_to_lock);
        if (! lk.owns_lock())
            return;   // try again on the next block
        spec = pendingSpec;
        pendingValid = false;
        hasPending.store (false, std::memory_order_release);
    }
    rebuild (spec);
}

float LoomEngine::getLevel (int instanceId) const
{
    if (instanceId < 0 || instanceId >= kMaxInstances)
        return 0.0f;
    return levels[instanceId].load (std::memory_order_relaxed);
}

void LoomEngine::rebuild (const PatchSpec& spec)
{
    // Keep live module instances (delay tails, filter state) when the patch
    // is edited rather than replaced wholesale.
    std::vector<std::pair<int, std::pair<juce::String, std::unique_ptr<Module>>>> surplus;
    for (auto& n : graph)
        surplus.emplace_back (n.instanceId, std::make_pair (juce::String (n.desc->id), std::move (n.module)));
    graph.clear();

    std::vector<Node> nodes;
    nodes.reserve (spec.modules.size());
    std::vector<int> patchIndex (kMaxInstances, -1);

    for (auto& m : spec.modules)
    {
        const auto* desc = Registry::find (m.type);
        if (desc == nullptr || m.id < 0 || m.id >= kMaxInstances || patchIndex[(size_t) m.id] >= 0)
            continue;

        Node node;
        node.desc = desc;
        node.instanceId = m.id;
        node.paramCount = (int) desc->params.size();
        node.scopeNode = juce::String (desc->id) == "scope";

        for (auto& s : surplus)
            if (s.first == m.id && s.second.first == m.type)
            {
                node.module = std::move (s.second.second);
                break;
            }

        if (node.module == nullptr)
        {
            node.module = desc->make();
            node.module->prepare (currentSampleRate);
        }

        for (int k = 0; k < node.paramCount; ++k)
        {
            float v = paramValues[m.id][k].load (std::memory_order_relaxed);
            if (! std::isfinite (v))
                v = (k < (int) m.params.size()) ? m.params[(size_t) k] : desc->params[(size_t) k].def;
            paramValues[m.id][k].store (v, std::memory_order_relaxed);
            node.smoothed[k] = v;
        }

        node.inBuf.assign (desc->ins.size(), 0.0f);
        node.outBuf.assign (desc->outs.size(), 0.0f);
        for (int k = 0; k < kMaxPorts; ++k)
            node.connected[k] = false;

        patchIndex[(size_t) m.id] = (int) nodes.size();
        nodes.push_back (std::move (node));
    }

    // Cables
    for (auto& c : spec.cables)
    {
        if (c.srcId < 0 || c.srcId >= kMaxInstances || c.dstId < 0 || c.dstId >= kMaxInstances)
            continue;

        const int a = patchIndex[(size_t) c.srcId];
        const int b = patchIndex[(size_t) c.dstId];
        if (a < 0 || b < 0)
            continue;

        const Node& srcNode = nodes[(size_t) a];
        const Node& dstNode = nodes[(size_t) b];
        if (c.srcPort < 0 || c.srcPort >= (int) srcNode.desc->outs.size())
            continue;
        if (c.dstPort < 0 || c.dstPort >= (int) dstNode.desc->ins.size() || c.dstPort >= kMaxPorts)
            continue;

        nodes[(size_t) b].inputs[c.dstPort].emplace_back (a, c.srcPort);
        nodes[(size_t) b].connected[c.dstPort] = true;
    }

    // Topological order. Cycles are simply left in creation order and read
    // their source's previous sample, which is the usual modular behaviour.
    const int count = (int) nodes.size();
    std::vector<std::vector<int>> adj ((size_t) count);
    std::vector<int> indeg ((size_t) count, 0);

    for (int d = 0; d < count; ++d)
        for (int k = 0; k < nodes[(size_t) d].desc->ins.size() && k < kMaxPorts; ++k)
            for (auto& src : nodes[(size_t) d].inputs[k])
            {
                if (src.first != d)
                {
                    adj[(size_t) src.first].push_back (d);
                    ++indeg[(size_t) d];
                }
            }

    std::vector<int> queue, order;
    order.reserve ((size_t) count);
    for (int i = 0; i < count; ++i)
        if (indeg[(size_t) i] == 0)
            queue.push_back (i);

    while (! queue.empty())
    {
        const int i = queue.back();
        queue.pop_back();
        order.push_back (i);

        for (int j : adj[(size_t) i])
            if (--indeg[(size_t) j] == 0)
                queue.push_back (j);
    }

    std::vector<int> mapping ((size_t) count, -1);
    std::vector<char> used ((size_t) count, 0);
    for (int i : order)
        used[(size_t) i] = 1;

    for (int i = 0; i < count; ++i)
        if (! used[(size_t) i])
            order.push_back (i);

    graph.reserve ((size_t) count);
    for (int i : order)
    {
        mapping[(size_t) i] = (int) graph.size();
        graph.push_back (std::move (nodes[(size_t) i]));
    }

    for (int d = 0; d < (int) graph.size(); ++d)
    {
        auto& node = graph[(size_t) d];
        for (int k = 0; k < kMaxPorts; ++k)
        {
            auto& list = node.inputs[k];
            for (auto& src : list)
            {
                src.first = mapping[(size_t) src.first];
                if (src.first < 0)
                    src.first = d;   // broken cable, feed itself (silence)
            }
        }
        if (node.module->sr != currentSampleRate)
            node.module->prepare (currentSampleRate);
    }

    loadedCount.store ((int) graph.size(), std::memory_order_relaxed);
}

void LoomEngine::process (float* left, float* right, int numSamples, const juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    applyPending();

    juce::FloatVectorOperations::clear (left, numSamples);
    juce::FloatVectorOperations::clear (right, numSamples);

    midiEvents.clear();
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
            midiEvents.push_back ({ metadata.samplePosition, msg.getNoteNumber(), msg.getFloatVelocity(), true });
        else if (msg.isNoteOff())
            midiEvents.push_back ({ metadata.samplePosition, msg.getNoteNumber(), 0.0f, false });
        else if (msg.isAllNotesOff())
        {
            for (int i = 0; i < 128; ++i) held[i] = false;
            heldCount = 0;
        }
    }

    ProcessContext ctx;
    ctx.outL = left;
    ctx.outR = right;
    ctx.sampleRate = currentSampleRate;

    size_t nextEvent = 0;
    triggerFlag = false;

    for (int s = 0; s < numSamples; ++s)
    {
        while (nextEvent < midiEvents.size() && midiEvents[nextEvent].offset <= s)
        {
            const auto& e = midiEvents[nextEvent];
            if (e.on && ! held[e.note])
            {
                held[e.note] = true;
                ++heldCount;
                triggerFlag = true;
            }
            else if (! e.on && held[e.note])
            {
                held[e.note] = false;
                --heldCount;
            }
            if (e.on)
            {
                lastNote = e.note;
                lastVelocity = e.velocity;
            }
            ++nextEvent;
        }

        ctx.index = s;
        ctx.midiGate = heldCount > 0 ? 1.0f : 0.0f;
        ctx.midiPitch = (float) (lastNote - 60) / 12.0f;
        ctx.midiVelocity = lastVelocity;
        ctx.midiTrig = triggerFlag ? 1.0f : 0.0f;

        for (auto& node : graph)
        {
            const bool* conn = node.connected;
            for (int k = 0; k < (int) node.desc->ins.size() && k < kMaxPorts; ++k)
            {
                if (! node.connected[k])
                {
                    node.inBuf[(size_t) k] = node.desc->ins[(size_t) k].defaultValue;
                }
                else
                {
                    float v = 0.0f;
                    for (auto& src : node.inputs[k])
                        v += graph[(size_t) src.first].outBuf[(size_t) src.second];
                    node.inBuf[(size_t) k] = v;
                }
            }

            for (int k = 0; k < node.paramCount; ++k)
            {
                const float target = paramValues[node.instanceId][k].load (std::memory_order_relaxed);
                node.smoothed[k] += (target - node.smoothed[k]) * smoothCoefficient;
                node.module->p[k] = node.smoothed[k];
            }

            ctx.inputsConnected = conn;
            ctx.level = &levels[node.instanceId];
            node.module->process (node.inBuf.data(), node.outBuf.data(), ctx);

            if (node.scopeNode && ! node.inBuf.empty())
            {
                const int w = scopeWrite[node.instanceId].load (std::memory_order_relaxed);
                scopeData[node.instanceId][w] = node.inBuf[0];
                scopeWrite[node.instanceId].store ((w + 1) & (kScopeSize - 1), std::memory_order_release);
            }
        }

        triggerFlag = false;

        left[s] = std::isfinite (left[s]) ? juce::jlimit (-1.0f, 1.0f, left[s]) : 0.0f;
        right[s] = std::isfinite (right[s]) ? juce::jlimit (-1.0f, 1.0f, right[s]) : 0.0f;
    }

    for (int i = 0; i < kMaxInstances; ++i)
    {
        const float v = levels[i].load (std::memory_order_relaxed) * 0.985f;
        levels[i].store (v, std::memory_order_relaxed);
    }
}

bool LoomEngine::copyScope (int instanceId, float* dst, int numSamples) const
{
    if (instanceId < 0 || instanceId >= kMaxInstances || dst == nullptr || numSamples <= 0)
        return false;

    const int n = juce::jmin (numSamples, kScopeSize);
    int idx = (scopeWrite[instanceId].load (std::memory_order_acquire) - n + kScopeSize) & (kScopeSize - 1);

    for (int i = 0; i < n; ++i)
    {
        dst[i] = scopeData[instanceId][idx];
        idx = (idx + 1) & (kScopeSize - 1);
    }

    return true;
}

} // namespace loom
