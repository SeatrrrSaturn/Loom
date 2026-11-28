#include "Theme.h"

namespace loom::theme
{

juce::Colour forPort (PortKind kind)
{
    switch (kind)
    {
        case PortKind::audio:   return col::audio;
        case PortKind::cv:      return col::cv;
        case PortKind::gate:    return col::gate;
        case PortKind::trigger: return col::trigger;
    }
    return col::textDim;
}

juce::Colour forCategory (const juce::String& category)
{
    if (category == "Sources")     return col::audio;
    if (category == "Oscillators") return col::accent;
    if (category == "Modulation")  return col::trigger;
    if (category == "Sequencing")  return col::gate;
    if (category == "Filters")     return juce::Colour (0xff6fa8e0);
    if (category == "Output")      return juce::Colour (0xff8fbf6a);
    return col::textDim;
}

juce::Font sans (float height, bool bold)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

static juce::Typeface::Ptr cjkFace();

juce::String zhDebugInfo()
{
    auto f = zhSans (12.0f);
    auto w1 = f.getStringWidth (juce::String::fromUTF8 ("\xe6\x8c\xaf\xe8\x8d\xa1\xe5\x99\xa8"));
    auto w2 = f.getStringWidth ("ABC");
    auto face = cjkFace();
    return juce::String (face != nullptr ? "face=ok" : "face=null")
           + " wCN=" + juce::String (w1) + " wABC=" + juce::String (w2);
}

juce::Font micro (float height)
{
    return juce::Font (juce::FontOptions ("Consolas", height, juce::Font::plain));
}

static juce::Typeface::Ptr cjkFace()
{
    static juce::Typeface::Ptr face = []
    {
        juce::MemoryBlock data;
        if (juce::File ("C:/Windows/Fonts/simhei.ttf").loadFileAsData (data))
            return juce::Typeface::createSystemTypefaceFor (data.getData(), data.getSize());
        return juce::Typeface::Ptr();
    }();
    return face;
}

juce::Font zhSans (float height, bool bold)
{
    if (auto face = cjkFace())
    {
        juce::ignoreUnused (bold);
        return juce::Font (juce::FontOptions (face).withHeight (height));
    }
    return juce::Font (juce::FontOptions ("Segoe UI", height, juce::Font::plain));
}

juce::Font zhMicro (float height)
{
    if (auto face = cjkFace())
        return juce::Font (juce::FontOptions (face).withHeight (height));
    return juce::Font (juce::FontOptions ("Consolas", height, juce::Font::plain));
}

float normToValue (const ParamSpec& spec, float t)
{
    t = juce::jlimit (0.0f, 1.0f, t);

    if (spec.steps > 1)
    {
        const float raw = t * (float) (spec.steps - 1);
        return spec.min + std::round (raw) * (spec.max - spec.min) / (float) (spec.steps - 1);
    }

    if (spec.skew > 0.0f && spec.min > 0.0f)
        return spec.min * std::pow (spec.max / spec.min, t);

    return spec.min + (spec.max - spec.min) * t;
}

float valueToNorm (const ParamSpec& spec, float value)
{
    if (spec.steps > 1)
    {
        const float denom = spec.max - spec.min;
        if (denom == 0.0f) return 0.0f;
        return juce::jlimit (0.0f, 1.0f, (value - spec.min) / denom);
    }

    if (spec.skew > 0.0f && spec.min > 0.0f && value > 0.0f)
        return juce::jlimit (0.0f, 1.0f,
                            (float) (std::log ((double) value / spec.min)
                                     / std::log ((double) spec.max / spec.min)));

    if (spec.max == spec.min) return 0.0f;
    return juce::jlimit (0.0f, 1.0f, (value - spec.min) / (spec.max - spec.min));
}

juce::String formatValue (const ParamSpec& spec, float value)
{
    const juce::String unit { spec.unit };

    if (spec.steps == 2)
        return value > 0.5f ? "ON" : "OFF";

    if (spec.steps > 2)
    {
        if (unit == "st") return juce::String ((int) std::round (value)) + "st";
        if (unit == "bit") return juce::String ((int) std::round (value)) + "b";
        return juce::String ((int) std::round (value));
    }

    if (unit == "Hz")
    {
        if (value >= 1000.0f)
            return juce::String (value / 1000.0f, 2) + "k";
        return juce::String (value, value < 10.0f ? 2 : 1);
    }

    if (unit == "s")
    {
        if (value < 1.0f)
            return juce::String (value * 1000.0f, 0) + "ms";
        return juce::String (value, 2) + "s";
    }

    if (unit == "st") return juce::String (value, 1) + "st";
    if (unit == "ct") return juce::String (value, 0) + "ct";
    if (unit == "x")  return juce::String (value, 2) + "x";

    return juce::String (value, std::abs (value) < 10.0f ? 2 : 1);
}

void drawKnob (juce::Graphics& g,
               juce::Point<float> centre,
               float radius,
               float normValue,
               float normDefault,
               juce::Colour accentColour,
               bool bipolar,
               int steps)
{
    const float startAngle = juce::degreesToRadians (135.0f);
    const float sweep      = juce::degreesToRadians (270.0f);
    const float innerR     = radius - 7.0f;

    // body
    g.setColour (col::panelDeep);
    g.fillEllipse (juce::Rectangle<float> (centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f));

    g.setColour (col::line);
    g.drawEllipse (juce::Rectangle<float> (centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f), 1.0f);

    // track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f,
                         startAngle, startAngle + sweep, true);
    g.setColour (col::line);
    g.strokePath (track, juce::PathStrokeType (2.0f));

    // value arc
    const float angle = startAngle + sweep * juce::jlimit (0.0f, 1.0f, normValue);
    if (normValue > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f,
                           startAngle, angle, true);
        g.setColour (accentColour);
        g.strokePath (arc, juce::PathStrokeType (2.2f));
    }

    // ticks for stepped parameters
    if (steps > 2)
    {
        const int ticks = std::min (steps, 12);
        g.setColour (col::lineBright.withAlpha (0.5f));
        for (int i = 0; i < ticks; ++i)
        {
            const float a = startAngle + sweep * (float) i / (float) (ticks - 1);
            const juce::Point<float> p0 (centre.x + std::cos (a) * innerR,
                                         centre.y + std::sin (a) * innerR);
            const juce::Point<float> p1 (centre.x + std::cos (a) * (innerR - 2.5f),
                                         centre.y + std::sin (a) * (innerR - 2.5f));
            g.drawLine ({ p0, p1 }, 1.0f);
        }
    }

    // pointer
    g.setColour (accentColour.withAlpha (0.95f));
    const juce::Point<float> tip (centre.x + std::cos (angle) * (innerR - 1.5f),
                                  centre.y + std::sin (angle) * (innerR - 1.5f));
    const juce::Point<float> base (centre.x + std::cos (angle) * 3.0f,
                                   centre.y + std::sin (angle) * 3.0f);
    g.drawLine ({ base, tip }, 1.6f);

    // bipolar centre mark / default mark
    if (bipolar)
    {
        const float a0 = startAngle + sweep * (normDefault > 0.0f ? normDefault : 0.5f);
        g.setColour (col::textFaint);
        g.drawLine (centre.x + std::cos (a0) * (innerR - 4.0f),
                    centre.y + std::sin (a0) * (innerR - 4.0f),
                    centre.x + std::cos (a0) * (innerR - 1.0f),
                    centre.y + std::sin (a0) * (innerR - 1.0f), 1.0f);
    }
}

} // namespace loom::theme

