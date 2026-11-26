#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <cstring>

namespace loom
{

LoomAudioProcessor::LoomAudioProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    patch = makeInitPatch();
    synth.setPatch (patch);
}

bool LoomAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void LoomAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    monoScratch.setSize (1, juce::jmax (1, samplesPerBlock), false, false, true);

    {
        const std::lock_guard<std::mutex> sl (patchLock);
        synth.prepare (sampleRate);
        synth.setPatch (patch);
    }
    synth.reset();
}

void LoomAudioProcessor::releaseResources()
{
    synth.reset();
}

void LoomAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    buffer.clear();

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    if (right == nullptr)
    {
        if (monoScratch.getNumSamples() < numSamples)
            monoScratch.setSize (1, numSamples, false, false, true);
        right = monoScratch.getWritePointer (0);
    }

    synth.process (left, right, numSamples, midi);

    if (buffer.getNumChannels() > 1)
        for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
            buffer.clear (ch, 0, numSamples);
}

juce::AudioProcessorEditor* LoomAudioProcessor::createEditor()
{
    return new LoomEditor (*this);
}

void LoomAudioProcessor::commitPatch (const PatchSpec& spec)
{
    {
        const std::lock_guard<std::mutex> sl (patchLock);
        patch = spec;
    }
    synth.setPatch (spec);
}

PatchSpec LoomAudioProcessor::getPatchCopy() const
{
    const std::lock_guard<std::mutex> sl (patchLock);
    return patch;
}

void LoomAudioProcessor::setParamValue (int instanceId, int index, float value)
{
    synth.setParam (instanceId, index, value);

    // keep a copy for state saving without rebuilding the DSP graph
    const std::lock_guard<std::mutex> sl (patchLock);
    if (auto* m = patch.findModule (instanceId))
        if (index >= 0 && index < kMaxParams)
            m->params[(size_t) index] = value;
}

void LoomAudioProcessor::loadPreset (int index)
{
    commitPatch (makePreset (index));
}

void LoomAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const auto xml = patchToXml (getPatchCopy());
    const int bytes = (int) xml.getNumBytesAsUTF8() + 1;
    dest.setSize ((size_t) bytes);
    std::memcpy (dest.getData(), xml.toRawUTF8(), (size_t) bytes);
}

void LoomAudioProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;

    const juce::String text (juce::String::fromUTF8 (static_cast<const char*> (data), size));
    commitPatch (patchFromXml (text));
}

} // namespace loom

// ---------------------------------------------------------------------------
// JUCE entry point
// ---------------------------------------------------------------------------
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new loom::LoomAudioProcessor();
}
