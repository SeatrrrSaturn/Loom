#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Patch.h"

namespace loom::theme
{

// ---------------------------------------------------------------------------
// Three looks: flat dark (the original), light ("day mode") and skeuomorphic.
// The palette below is mutated by setStyle(), so every draw call can keep using
// theme::col::… while the whole UI changes look.
// ---------------------------------------------------------------------------
enum class Style { Flat, Light, Skeuo };

Style style();
void  setStyle (Style newStyle, bool persist = true);
Style loadSavedStyle();
bool  isLight();
bool  isSkeuo();
juce::String styleName (Style s);

namespace col
{
inline juce::Colour bg          { 0xff0b0d10 };
inline juce::Colour bgGrid      { 0xff14171b };
inline juce::Colour panel       { 0xff171a1f };
inline juce::Colour panelTop    { 0xff1e2229 };
inline juce::Colour panelDeep   { 0xff101317 };
inline juce::Colour line        { 0xff2c333b };
inline juce::Colour lineBright  { 0xff454e5a };
inline juce::Colour text        { 0xffc6cdd7 };
inline juce::Colour textDim     { 0xff7d8795 };
inline juce::Colour textFaint   { 0xff555e6a };
inline juce::Colour accent      { 0xffe2a868 };
inline juce::Colour audio       { 0xff56c6b3 };
inline juce::Colour cv          { 0xffdda85c };
inline juce::Colour gate        { 0xffe06c60 };
inline juce::Colour trigger     { 0xff9c7ce2 };
}

juce::Colour forPort (PortKind kind);
juce::Colour forCategory (const juce::String& category);

juce::Font sans (float height, bool bold = false);
juce::Font micro (float height);
juce::Font zhSans (float height, bool bold = false);
juce::Font zhMicro (float height);
juce::String zhDebugInfo();

float  normToValue (const ParamSpec& spec, float t);
float  valueToNorm (const ParamSpec& spec, float value);
juce::String formatValue (const ParamSpec& spec, float value);

void drawKnob (juce::Graphics& g,
               juce::Point<float> centre,
               float radius,
               float normValue,
               float normDefault,
               juce::Colour accentColour,
               bool bipolar,
               int steps);

} // namespace loom::theme

