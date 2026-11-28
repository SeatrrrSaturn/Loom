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

    // used by the offline screenshot tool (no audio device is opened)
    void loadPatchForShot (const PatchSpec& spec);
    void applyThemeForShot (theme::Style s) { applyStyle (s, false); }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPresetMenu();
    void showThemeMenu();
    void savePresetDialog();
    void applyStyle (theme::Style s, bool persist = true);
    void updateStats();

    LoomAudioProcessor& proc;
    PatchCanvas canvas;

    juce::TextButton presetButton { juce::String::fromUTF8 ("\xe9\xa2\x84\xe8\xae\xbe") };
    juce::TextButton addButton    { juce::String::fromUTF8 ("+ \xe6\xa8\xa1\xe5\x9d\x97") };
    juce::TextButton fitButton    { juce::String::fromUTF8 ("\xe5\x85\xa8\xe8\xa7\x88") };
    juce::TextButton initButton   { juce::String::fromUTF8 ("\xe5\xa4\x8d\xe4\xbd\x8d") };
    juce::TextButton themeButton  { juce::String::fromUTF8 ("\xe4\xb8\xbb\xe9\xa2\x98") };
    juce::TextButton randomButton { juce::String::fromUTF8 ("\xe9\x9a\x8f\xe6\x9c\xba") };

    std::unique_ptr<juce::LookAndFeel_V4> lnf;
    std::unique_ptr<juce::FileChooser> presetChooser;
    juce::String stats;
    int lastModules = -1, lastCables = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoomEditor)
};

} // namespace loom

