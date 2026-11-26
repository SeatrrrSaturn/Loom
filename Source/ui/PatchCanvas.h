#pragma once

#include <array>
#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Patch.h"
#include "Theme.h"

namespace loom
{

class LoomAudioProcessor;

// ---------------------------------------------------------------------------
// The patch bay: free-form canvas holding module cards and cables.
// ---------------------------------------------------------------------------
class PatchCanvas : public juce::Component, private juce::Timer
{
public:
    explicit PatchCanvas (LoomAudioProcessor& processor);
    ~PatchCanvas() override;

    void loadPatch (const PatchSpec& spec, bool pushToProcessor);
    const PatchSpec& patch() const { return model; }

    int moduleCount() const { return (int) model.modules.size(); }
    int cableCount() const { return (int) model.cables.size(); }
    int jackCount() const;

    void fitView();
    void openAddMenu();

    std::function<void()> onModelChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct NodeView
    {
        int id = 0;
        const ModuleDesc* desc = nullptr;
        float x = 0.0f, y = 0.0f, w = 160.0f, h = 200.0f;

        std::array<float, kMaxParams> values {};
        juce::Rectangle<float> bounds, title;
        juce::Point<float> ins[kMaxPorts], outs[kMaxPorts];
        juce::Point<float> knobs[kMaxParams];
        bool insOn[kMaxPorts] {}, outsOn[kMaxPorts] {};
    };

    void timerCallback() override;

    void rebuildViews();
    void rebuildView (NodeView& view);
    juce::Rectangle<float> boundsFor (NodeView& view) const;
    void refreshConnections();

    NodeView* findNode (int id);
    const NodeView* findNode (int id) const;
    juce::Point<float> toWorld (juce::Point<float> screenPoint) const;
    juce::Point<float> toScreen (juce::Point<float> worldPoint) const;

    bool hitJack (juce::Point<float> world, int& idOut, int& portOut, bool& isOutput) const;
    bool hitCable (juce::Point<float> world, int& cableIndex) const;
    void addModuleAt (const juce::String& type, juce::Point<float> worldPos);
    void deleteModule (int id);
    void commit();

    void showAddMenu (juce::Point<float> worldPos);
    void showModuleMenu (int id);
    void showJackMenu (int id, int port, bool isOutput);
    void showCanvasMenu (juce::Point<float> worldPos);

    juce::Path cablePath (const PatchCable& cable) const;

    LoomAudioProcessor& processor;
    PatchSpec model;
    std::vector<NodeView> nodes;

    float zoom = 1.0f;
    juce::Point<float> pan { 16.0f, 16.0f };

    // interaction state
    int   dragModuleId = -1;
    juce::Point<float> dragOffset;
    int   dragParamId = -1, dragParamIndex = -1;
    float dragParamStart = 0.0f, dragParamNorm = 0.0f;
    bool  panning = false;
    juce::Point<float> panStart, panMouseStart;

    bool  cableDrag = false;
    int   cableSrcId = -1, cableSrcPort = 0;
    bool  cableFromOutput = true;
    juce::Point<float> cableCursor;

    int   hoverCable = -1;
    int   hoverJackId = -1, hoverJackPort = -1;
    bool  hoverJackIsOutput = false;
    int   hoverParamId = -1, hoverParamIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchCanvas)
};

} // namespace loom
