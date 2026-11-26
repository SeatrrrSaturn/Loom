#pragma once

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "ui/PatchCanvas.h"

namespace loom
{

class LoomEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoomEditor (LoomAudioProcessor&);
    ~LoomEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPresetMenu();
    void updateStats();

    LoomAudioProcessor& proc;
    PatchCanvas canvas;

    juce::TextButton presetButton { "PRESET" };
    juce::TextButton addButton    { "+ MODULE" };
    juce::TextButton fitButton    { "FIT" };
    juce::TextButton initButton   { "INIT" };

    std::unique_ptr<juce::LookAndFeel_V4> lnf;
    juce::String stats;
    int lastModules = -1, lastCables = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoomEditor)
};

} // namespace loom
