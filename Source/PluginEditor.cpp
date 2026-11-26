#include "PluginEditor.h"

namespace loom
{

namespace
{

class LoomLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LoomLookAndFeel()
    {
        setColour (juce::TextButton::buttonColourId, theme::col::panelTop);
        setColour (juce::TextButton::buttonOnColourId, theme::col::accent);
        setColour (juce::TextButton::textColourOffId, theme::col::text);
        setColour (juce::TextButton::textColourOnId, theme::col::bg);

        setColour (juce::PopupMenu::backgroundColourId, theme::col::panel);
        setColour (juce::PopupMenu::textColourId, theme::col::text);
        setColour (juce::PopupMenu::headerTextColourId, theme::col::textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::col::accent.withAlpha (0.16f));
        setColour (juce::PopupMenu::highlightedTextColourId, theme::col::accent);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return theme::sans (juce::jmin (12.0f, (float) buttonHeight * 0.55f), true)
                   .withExtraKerningFactor (0.12f);
    }

    juce::Font getPopupMenuFont() override
    {
        return theme::sans (13.5f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                               const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (down ? theme::col::accent.withAlpha (0.22f)
                          : (over ? theme::col::panelTop.brighter (0.10f) : theme::col::panelTop));
        g.fillRect (r);
        g.setColour (over || down ? theme::col::accent.withAlpha (0.6f) : theme::col::line);
        g.drawRect (r, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b,
                         bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.findColour (juce::TextButton::textColourOffId)
                       .withAlpha (b.isEnabled() ? 1.0f : 0.4f));
        g.drawFittedText (b.getButtonText().toUpperCase(), b.getLocalBounds().reduced (6, 0),
                          juce::Justification::centred, 1);
    }
};

constexpr int kHeaderHeight = 48;
constexpr int kFooterHeight = 22;

} // namespace

LoomEditor::LoomEditor (LoomAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), canvas (p)
{
    lnf = std::make_unique<LoomLookAndFeel>();
    setLookAndFeel (lnf.get());

    addAndMakeVisible (canvas);

    for (auto* b : { &presetButton, &addButton, &fitButton, &initButton })
    {
        addAndMakeVisible (b);
        b->setColour (juce::TextButton::buttonColourId, theme::col::panelTop);
        b->setColour (juce::TextButton::textColourOffId, theme::col::text);
    }

    presetButton.setTooltip ("Load one of the built-in patches");
    addButton.setTooltip ("Add a module to the patch");
    fitButton.setTooltip ("Fit the whole patch in view");
    initButton.setTooltip ("Reset to the default sequencer voice");

    presetButton.onClick = [this] { showPresetMenu(); };
    addButton.onClick    = [this] { canvas.openAddMenu(); };
    fitButton.onClick    = [this] { canvas.fitView(); };
    initButton.onClick   = [this]
    {
        canvas.loadPatch (makeInitPatch(), true);
        canvas.fitView();
    };

    canvas.onModelChanged = [this]
    {
        updateStats();
        repaint (0, 0, getWidth(), kHeaderHeight);
    };

    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setSizeLimits (880, 540, 2600, 1600);

    setSize (1240, 790);

    canvas.loadPatch (proc.getPatchCopy(), false);
    canvas.fitView();
    updateStats();

    startTimerHz (4);
}

LoomEditor::~LoomEditor()
{
    stopTimer();
    canvas.onModelChanged = nullptr;
    setLookAndFeel (nullptr);
}

void LoomEditor::updateStats()
{
    stats = juce::String (canvas.moduleCount()) + " MODULES   ·   "
          + juce::String (canvas.jackCount()) + " JACKS   ·   "
          + juce::String (canvas.cableCount()) + " CABLES";
    lastModules = canvas.moduleCount();
    lastCables = canvas.cableCount();
}

void LoomEditor::timerCallback()
{
    if (canvas.moduleCount() != lastModules || canvas.cableCount() != lastCables)
    {
        updateStats();
        repaint (0, 0, getWidth(), kHeaderHeight);
    }
}

void LoomEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::col::bg);

    auto header = getLocalBounds().removeFromTop (kHeaderHeight).toFloat();

    g.setColour (theme::col::panel);
    g.fillRect (header);
    g.setColour (theme::col::line);
    g.drawLine (0.0f, (float) kHeaderHeight - 0.5f, (float) getWidth(), (float) kHeaderHeight - 0.5f, 1.0f);

    // brand
    g.setColour (theme::col::accent);
    g.fillRect (16.0f, 13.0f, 3.0f, 22.0f);

    g.setColour (theme::col::text);
    g.setFont (theme::sans (20.0f, true).withExtraKerningFactor (0.16f));
    g.drawText ("LOOM", juce::Rectangle<float> (28.0f, 8.0f, 120.0f, 24.0f),
                juce::Justification::centredLeft, false);

    g.setColour (theme::col::textDim);
    g.setFont (theme::micro (8.5f).withExtraKerningFactor (0.10f));
    g.drawText ("MODULAR SYNTHESIS", juce::Rectangle<float> (29.0f, 29.0f, 200.0f, 12.0f),
                juce::Justification::centredLeft, false);

    g.setColour (theme::col::textFaint);
    g.setFont (theme::micro (9.5f));
    g.drawText (stats, juce::Rectangle<float> (230.0f, 0.0f, 430.0f, (float) kHeaderHeight),
                juce::Justification::centredLeft, false);

    // footer
    auto footer = getLocalBounds().removeFromBottom (kFooterHeight).toFloat();
    g.setColour (theme::col::panelDeep);
    g.fillRect (footer);
    g.setColour (theme::col::line);
    g.drawLine (0.0f, footer.getY(), (float) getWidth(), footer.getY(), 1.0f);

    g.setColour (theme::col::textFaint);
    g.setFont (theme::micro (9.0f));
    g.drawText ("RIGHT-CLICK: ADD / EDIT      DRAG A JACK: PATCH      WHEEL: ZOOM      SHIFT+DRAG KNOB: FINE",
                footer.reduced (14.0f, 0.0f), juce::Justification::centredLeft, false);

    g.drawText ("LOOM v1.0.0  ·  SEATER SATURN", footer.reduced (14.0f, 0.0f),
                juce::Justification::centredRight, false);
}

void LoomEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (kHeaderHeight);

    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    auto buttons = header.removeFromRight (400).reduced (12, 11);
    initButton.setBounds (buttons.removeFromRight (56));
    buttons.removeFromRight (8);
    fitButton.setBounds (buttons.removeFromRight (46));
    buttons.removeFromRight (8);
    addButton.setBounds (buttons.removeFromRight (104));
    buttons.removeFromRight (8);
    presetButton.setBounds (buttons.removeFromRight (96));

    area.removeFromBottom (kFooterHeight);
    canvas.setBounds (area);
}

void LoomEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto names = presetNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i]);

    auto sp = juce::Component::SafePointer<LoomEditor> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
                        [sp] (int result)
                        {
                            if (sp == nullptr || result <= 0) return;
                            sp->canvas.loadPatch (makePreset (result - 1), true);
                            sp->canvas.fitView();
                            sp->updateStats();
                        });
}

} // namespace loom
