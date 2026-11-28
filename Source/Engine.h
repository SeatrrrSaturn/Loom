#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "Module.h"
#include "Patch.h"

namespace loom
{

// ---------------------------------------------------------------------------
// The audio engine owns the compiled patch graph. The message thread only
// pushes new patch descriptions and parameter values through lock-free slots.
// ---------------------------------------------------------------------------
class LoomEngine
{
public:
    LoomEngine();
    ~LoomEngine();

    void prepare (double sampleRate);
    void reset();

    void setPatch (const PatchSpec& spec);                 // message thread
    void setParam (int instanceId, int index, float value);// message thread

    void process (float* left, float* right, int numSamples, const juce::MidiBuffer& midi);

    float getLevel (int instanceId) const;
    int   loadedModuleCount() const { return loadedCount.load (std::memory_order_relaxed); }

    // SCOPE modules record their input into a small ring buffer for the UI.
    static constexpr int kScopeSize = 256;
    bool copyScope (int instanceId, float* dst, int numSamples) const;

private:
    struct Node
    {
        const ModuleDesc* desc = nullptr;
        std::unique_ptr<Module> module;
        int instanceId = 0;
        int paramCount = 0;
        bool scopeNode = false;
        std::vector<std::pair<int, int>> inputs[kMaxPorts]; // per input jack: (node, output jack)
        bool connected[kMaxPorts] {};
        std::vector<float> inBuf, outBuf;
        float smoothed[kMaxParams] {};
    };

    void applyPending();
    void rebuild (const PatchSpec& spec);

    std::atomic<float> paramValues[kMaxInstances][kMaxParams];
    std::atomic<float> levels[kMaxInstances];
    std::atomic<int>   scopeWrite[kMaxInstances];
    float              scopeData[kMaxInstances][kScopeSize] {};

    std::vector<Node> graph;
    double currentSampleRate = 48000.0;
    float  smoothCoefficient = 0.0026f;

    std::mutex pendingLock;
    PatchSpec pendingSpec;
    bool pendingValid = false;
    std::atomic<bool> hasPending { false };
    std::atomic<int> loadedCount { 0 };

    struct MidiEvent { int offset; int note; float velocity; bool on; };
    std::vector<MidiEvent> midiEvents;
    bool held[128] {};
    int  heldCount = 0;
    int  lastNote = 60;
    float lastVelocity = 0.0f;
    bool triggerFlag = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoomEngine)
};

} // namespace loom
