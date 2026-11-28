#include "PluginEditor.h"

namespace loom
{

namespace
{

class LoomLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LoomLookAndFeel() { refresh(); }

    void refresh()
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
        return theme::zhSans (juce::jmin (12.0f, (float) buttonHeight * 0.55f), true)
                   .withExtraKerningFactor (0.12f);
    }

    juce::Font getPopupMenuFont() override
    {
        return theme::zhSans (13.5f);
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
    theme::loadSavedStyle();

    lnf = std::make_unique<LoomLookAndFeel>();
    setLookAndFeel (lnf.get());

    addAndMakeVisible (canvas);

    for (auto* b : { &presetButton, &addButton, &fitButton, &initButton, &themeButton, &randomButton })
    {
        addAndMakeVisible (b);
        b->setColour (juce::TextButton::buttonColourId, theme::col::panelTop);
        b->setColour (juce::TextButton::textColourOffId, theme::col::text);
    }

    presetButton.setTooltip (juce::String::fromUTF8 ("\xe8\xbd\xbd\xe5\x85\xa5\xe5\x86\x85\xe7\xbd\xae patch"));
    addButton.setTooltip (juce::String::fromUTF8 ("\xe5\xbe\x80 patch \xe9\x87\x8c\xe6\xb7\xbb\xe5\x8a\xa0\xe6\xa8\xa1\xe5\x9d\x97"));
    fitButton.setTooltip (juce::String::fromUTF8 ("\xe5\x85\xa8\xe8\xa7\x88\xe6\x95\xb4\xe5\xbc\xa0 patch"));
    initButton.setTooltip (juce::String::fromUTF8 ("\xe6\x81\xa2\xe5\xa4\x8d\xe9\xbb\x98\xe8\xae\xa4\xe9\x9f\xb3\xe5\xba\x8f\xe5\x99\xa8\xe9\x9f\xb3\xe8\x89\xb2"));
    themeButton.setTooltip (juce::String::fromUTF8 ("\xe6\x89\x81\xe5\xb9\xb3 / \xe7\x99\xbd\xe5\xa4\xa9 / \xe6\x8b\x9f\xe7\x89\xa9"));
    randomButton.setTooltip (juce::String::fromUTF8 ("\xe9\x9a\x8f\xe6\x9c\xba\xe7\x94\x9f\xe6\x88\x90\xe4\xb8\x80\xe5\xa5\x97\xe5\xa3\xb0\xe9\x9f\xb3"));

    presetButton.onClick = [this] { showPresetMenu(); };
    themeButton.onClick  = [this] { showThemeMenu(); };
    randomButton.onClick = [this]
    {
        canvas.loadPatch (makeRandomPatch (juce::Random::getSystemRandom().nextInt()), true);
        canvas.fitView();
        updateStats();
    };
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
    stats = juce::String (canvas.moduleCount()) + juce::String::fromUTF8 (" \xe4\xb8\xaa\xe6\xa8\xa1\xe5\x9d\x97   \xc2\xb7   ")
          + juce::String (canvas.jackCount()) + juce::String::fromUTF8 (" \xe4\xb8\xaa\xe6\x8f\x92\xe5\xad\x94   \xc2\xb7   ")
          + juce::String (canvas.cableCount()) + juce::String::fromUTF8 (" \xe6\xa0\xb9\xe7\xba\xbf");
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
    g.setFont (theme::zhMicro (8.5f).withExtraKerningFactor (0.06f));
    g.drawText (juce::String::fromUTF8 ("\xe6\xa8\xa1\xe5\x9d\x97\xe5\x8c\x96\xe5\x90\x88\xe6\x88\x90\xe5\x99\xa8"), juce::Rectangle<float> (29.0f, 29.0f, 200.0f, 12.0f),
                juce::Justification::centredLeft, false);

    g.setColour (theme::col::textFaint);
    g.setFont (theme::zhSans (9.5f));
    g.drawText (stats, juce::Rectangle<float> (230.0f, 0.0f, 430.0f, (float) kHeaderHeight),
                juce::Justification::centredLeft, false);

    // footer
    auto footer = getLocalBounds().removeFromBottom (kFooterHeight).toFloat();
    g.setColour (theme::col::panelDeep);
    g.fillRect (footer);
    g.setColour (theme::col::line);
    g.drawLine (0.0f, footer.getY(), (float) getWidth(), footer.getY(), 1.0f);

    g.setColour (theme::col::textFaint);
    g.setFont (theme::zhMicro (9.0f));
    g.drawText (juce::String::fromUTF8 ("\xe5\x8f\xb3\xe9\x94\xae\xef\xbc\x9a\xe6\xb7\xbb\xe5\x8a\xa0 / \xe7\xbc\x96\xe8\xbe\x91      \xe6\x8b\x96\xe6\x8b\xbd\xe6\x8f\x92\xe5\xad\x94\xef\xbc\x9a\xe6\x8e\xa5\xe7\xba\xbf      \xe6\xbb\x9a\xe8\xbd\xae\xef\xbc\x9a\xe7\xbc\xa9\xe6\x94\xbe      Shift+\xe6\x8b\x96\xe6\x8b\xbd\xe6\x97\x8b\xe9\x92\xae\xef\xbc\x9a\xe7\xb2\xbe\xe8\xb0\x83"),
                footer.reduced (14.0f, 0.0f), juce::Justification::centredLeft, false);

    g.drawText ("LOOM v1.0.3  ·  SEATER SATURN", footer.reduced (14.0f, 0.0f),
                juce::Justification::centredRight, false);
}

void LoomEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (kHeaderHeight);

    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    auto buttons = header.removeFromRight (560).reduced (12, 11);
    initButton.setBounds (buttons.removeFromRight (56));
    buttons.removeFromRight (8);
    fitButton.setBounds (buttons.removeFromRight (46));
    buttons.removeFromRight (8);
    randomButton.setBounds (buttons.removeFromRight (56));
    buttons.removeFromRight (8);
    themeButton.setBounds (buttons.removeFromRight (60));
    buttons.removeFromRight (8);
    addButton.setBounds (buttons.removeFromRight (104));
    buttons.removeFromRight (8);
    presetButton.setBounds (buttons.removeFromRight (96));

    area.removeFromBottom (kFooterHeight);
    canvas.setBounds (area);
}

void LoomEditor::loadPatchForShot (const PatchSpec& spec)
{
    canvas.loadPatch (spec, false);
    canvas.fitView();
    updateStats();
    repaint();
}

void LoomEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto names = presetNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i]);

    menu.addSeparator();

    const auto userNames = userPresetNames();
    if (userNames.isEmpty())
    {
        menu.addItem (1000, juce::String::fromUTF8 ("\xe8\xbf\x98\xe6\xb2\xa1\xe6\x9c\x89\xe4\xbf\x9d\xe5\xad\x98\xe8\xbf\x87\xe9\xa2\x84\xe8\xae\xbe"), false, false);
    }
    else
    {
        for (int i = 0; i < userNames.size(); ++i)
            menu.addItem (1001 + i, userNames[i]);
    }

    menu.addSeparator();
    menu.addItem (900, juce::String::fromUTF8 ("\xe4\xbf\x9d\xe5\xad\x98\xe9\xa2\x84\xe8\xae\xbe\xe2\x80\xa6"));

    auto sp = juce::Component::SafePointer<LoomEditor> (this);
    auto userList = userNames;

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
                        [sp, userList] (int result)
                        {
                            if (sp == nullptr || result <= 0) return;

                            if (result == 900) { sp->savePresetDialog(); return; }
                            if (result >= 1001)
                            {
                                const auto name = userList[result - 1001];
                                PatchSpec spec;
                                if (loadUserPreset (name, spec))
                                {
                                    sp->canvas.loadPatch (spec, true);
                                    sp->canvas.fitView();
                                    sp->updateStats();
                                }
                                return;
                            }

                            sp->canvas.loadPatch (makePreset (result - 1), true);
                            sp->canvas.fitView();
                            sp->updateStats();
                        });
}

void LoomEditor::savePresetDialog()
{
    auto folder = userPresetFolder();
    const auto suggestion = folder.getChildFile (juce::String ("Patch ") + juce::String (userPresetNames().size() + 1) + ".loompatch");

    presetChooser = std::make_unique<juce::FileChooser> (
        juce::String::fromUTF8 ("\xe4\xbf\x9d\xe5\xad\x98\xe9\xa2\x84\xe8\xae\xbe"),
        suggestion, "*.loompatch", true, false, this);

    auto sp = juce::Component::SafePointer<LoomEditor> (this);
    presetChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                                [sp] (const juce::FileChooser& fc)
                                {
                                    if (sp == nullptr) return;
                                    auto file = fc.getResult();
                                    if (file == juce::File()) return;
                                    if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("loompatch");

                                    if (saveUserPreset (file.getFileNameWithoutExtension(), sp->canvas.patch()))
                                        sp->presetButton.setButtonText (file.getFileNameWithoutExtension());
                                });
}

void LoomEditor::applyStyle (theme::Style s, bool persist)
{
    theme::setStyle (s, persist);

    if (auto* l = dynamic_cast<LoomLookAndFeel*> (lnf.get()))
        l->refresh();

    for (auto* b : { &presetButton, &addButton, &fitButton, &initButton, &themeButton, &randomButton })
    {
        b->setColour (juce::TextButton::buttonColourId, theme::col::panelTop);
        b->setColour (juce::TextButton::textColourOffId, theme::col::text);
        b->repaint();
    }

    canvas.repaint();
    repaint();
}

void LoomEditor::showThemeMenu()
{
    juce::PopupMenu menu;
    const auto cur = theme::style();
    menu.addItem (1, theme::styleName (theme::Style::Flat),  true, cur == theme::Style::Flat);
    menu.addItem (2, theme::styleName (theme::Style::Light), true, cur == theme::Style::Light);
    menu.addItem (3, theme::styleName (theme::Style::Skeuo), true, cur == theme::Style::Skeuo);

    auto sp = juce::Component::SafePointer<LoomEditor> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&themeButton),
                        [sp] (int result)
                        {
                            if (sp == nullptr || result <= 0) return;
                            sp->applyStyle (result == 1 ? theme::Style::Flat
                                         : result == 2 ? theme::Style::Light
                                                       : theme::Style::Skeuo);
                        });
}

} // namespace loom


