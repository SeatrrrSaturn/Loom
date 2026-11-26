#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine.h"
#include "Patch.h"

namespace loom
{

class LoomAudioProcessor : public juce::AudioProcessor
{
public:
    LoomAudioProcessor();
    ~LoomAudioProcessor() override = default;

    // AudioProcessor
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Loom Modular"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override;
    void setStateInformation (const void* data, int size) override;

    // Loom
    void commitPatch (const PatchSpec& spec);
    PatchSpec getPatchCopy() const;
    void setParamValue (int instanceId, int index, float value);
    void loadPreset (int index);

    LoomEngine& engine() { return synth; }

private:
    LoomEngine synth;
    mutable std::mutex patchLock;
    PatchSpec patch;
    juce::AudioBuffer<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoomAudioProcessor)
};

} // namespace loom
