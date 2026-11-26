#include "Patch.h"

namespace loom
{

const PatchModule* PatchSpec::findModule (int id) const
{
    for (auto& m : modules)
        if (m.id == id)
            return &m;
    return nullptr;
}

PatchModule* PatchSpec::findModule (int id)
{
    for (auto& m : modules)
        if (m.id == id)
            return &m;
    return nullptr;
}

int PatchSpec::nextFreeId() const
{
    int id = 1;
    for (auto& m : modules)
        id = juce::jmax (id, m.id + 1);
    return id;
}

namespace
{
PatchModule makeModule (const juce::String& type, int id, float x, float y)
{
    PatchModule m;
    m.id = id;
    m.type = type;
    m.x = x;
    m.y = y;
    m.params.fill (0.0f);

    if (auto* desc = Registry::find (type))
        for (size_t i = 0; i < desc->params.size(); ++i)
            m.params[i] = desc->params[i].def;

    return m;
}

PatchCable cable (int srcId, int srcPort, int dstId, int dstPort)
{
    PatchCable c;
    c.srcId = srcId; c.srcPort = srcPort;
    c.dstId = dstId; c.dstPort = dstPort;
    return c;
}

PatchSpec makeTemplate()
{
    PatchSpec p;
    p.modules.reserve (16);
    p.cables.reserve (32);
    return p;
}
} // namespace

// ---------------------------------------------------------------------------
// INIT : sequencer driven analogue voice
// ---------------------------------------------------------------------------
PatchSpec makeInitPatch()
{
    PatchSpec p = makeTemplate();

    p.modules.push_back (makeModule ("clock", 1, 40.0f, 40.0f));
    p.modules.push_back (makeModule ("seq8",  2, 230.0f, 40.0f));
    p.modules.push_back (makeModule ("vco",   3, 455.0f, 40.0f));
    p.modules.push_back (makeModule ("lfo",   4, 40.0f, 420.0f));
    p.modules.push_back (makeModule ("env",   5, 230.0f, 420.0f));
    p.modules.push_back (makeModule ("svf",   6, 455.0f, 400.0f));
    p.modules.push_back (makeModule ("vca",   7, 690.0f, 460.0f));
    p.modules.push_back (makeModule ("out",   8, 880.0f, 520.0f));

    p.cables.push_back (cable (1, 0, 2, 0));   // clock -> seq clock
    p.cables.push_back (cable (2, 0, 3, 0));   // seq cv -> vco pitch
    p.cables.push_back (cable (2, 1, 5, 0));   // seq gate -> env gate
    p.cables.push_back (cable (4, 0, 3, 1));   // lfo -> vco fm
    p.cables.push_back (cable (3, 2, 6, 0));   // vco saw -> svf in
    p.cables.push_back (cable (6, 0, 7, 0));   // svf lp -> vca in
    p.cables.push_back (cable (5, 0, 7, 1));   // env -> vca cv
    p.cables.push_back (cable (7, 0, 8, 0));   // vca -> out L
    p.cables.push_back (cable (7, 0, 8, 1));   // vca -> out R

    return p;
}

// ---------------------------------------------------------------------------
// ACID : resonant filter sweep with delay
// ---------------------------------------------------------------------------
PatchSpec makeAcidPatch()
{
    PatchSpec p = makeTemplate();

    p.modules.push_back (makeModule ("clock",   1, 40.0f, 40.0f));
    p.modules.push_back (makeModule ("seq8",    2, 220.0f, 40.0f));
    p.modules.push_back (makeModule ("vco",     3, 440.0f, 40.0f));
    p.modules.push_back (makeModule ("ladder",  4, 640.0f, 40.0f));
    p.modules.push_back (makeModule ("env",     5, 440.0f, 420.0f));
    p.modules.push_back (makeModule ("delay",   6, 860.0f, 40.0f));
    p.modules.push_back (makeModule ("out",     7, 1060.0f, 300.0f));

    // high resonance, low cutoff
    p.findModule (4)->params[0] = 320.0f;
    p.findModule (4)->params[1] = 0.82f;
    p.findModule (5)->params[0] = 0.004f;
    p.findModule (5)->params[1] = 0.18f;
    p.findModule (5)->params[2] = 0.0f;
    p.findModule (5)->params[3] = 0.3f;

    p.cables.push_back (cable (1, 0, 2, 0));
    p.cables.push_back (cable (2, 0, 3, 0));
    p.cables.push_back (cable (2, 1, 5, 0));
    p.cables.push_back (cable (3, 2, 4, 0));
    p.cables.push_back (cable (5, 0, 4, 1));
    p.cables.push_back (cable (4, 0, 6, 0));
    p.cables.push_back (cable (6, 0, 7, 0));
    p.cables.push_back (cable (6, 0, 7, 1));

    return p;
}

// ---------------------------------------------------------------------------
// DRONE : wavetable through a wavefolder into reverb
// ---------------------------------------------------------------------------
PatchSpec makeDronePatch()
{
    PatchSpec p = makeTemplate();

    p.modules.push_back (makeModule ("wt",     1, 60.0f, 40.0f));
    p.modules.push_back (makeModule ("lfo",    2, 60.0f, 380.0f));
    p.modules.push_back (makeModule ("fold",   3, 300.0f, 90.0f));
    p.modules.push_back (makeModule ("svf",    4, 500.0f, 60.0f));
    p.modules.push_back (makeModule ("reverb", 5, 720.0f, 60.0f));
    p.modules.push_back (makeModule ("out",    6, 950.0f, 300.0f));

    p.findModule (1)->params[0] = -5.0f;
    p.findModule (2)->params[0] = 0.09f;
    p.findModule (3)->params[0] = 0.45f;
    p.findModule (5)->params[1] = 0.8f;
    p.findModule (5)->params[3] = 0.85f;

    p.cables.push_back (cable (1, 0, 3, 0));
    p.cables.push_back (cable (2, 0, 3, 1));
    p.cables.push_back (cable (2, 1, 4, 1));
    p.cables.push_back (cable (3, 0, 4, 0));
    p.cables.push_back (cable (4, 2, 5, 0));
    p.cables.push_back (cable (5, 0, 6, 0));
    p.cables.push_back (cable (5, 1, 6, 1));

    return p;
}

// ---------------------------------------------------------------------------
// CHAOS : sample & hold ring modulation
// ---------------------------------------------------------------------------
PatchSpec makeChaosPatch()
{
    PatchSpec p = makeTemplate();

    p.modules.push_back (makeModule ("clock",   1, 40.0f, 40.0f));
    p.modules.push_back (makeModule ("random",  2, 210.0f, 40.0f));
    p.modules.push_back (makeModule ("sh",      3, 380.0f, 40.0f));
    p.modules.push_back (makeModule ("vco",     4, 530.0f, 40.0f));
    p.modules.push_back (makeModule ("noise",   5, 530.0f, 380.0f));
    p.modules.push_back (makeModule ("ring",    6, 720.0f, 120.0f));
    p.modules.push_back (makeModule ("svf",     7, 900.0f, 60.0f));
    p.modules.push_back (makeModule ("scope",   8, 1100.0f, 300.0f));
    p.modules.push_back (makeModule ("out",     9, 1180.0f, 460.0f));

    p.findModule (2)->params[0] = 3.0f;

    p.cables.push_back (cable (1, 0, 3, 1));
    p.cables.push_back (cable (2, 1, 3, 0));
    p.cables.push_back (cable (3, 0, 4, 0));
    p.cables.push_back (cable (5, 0, 6, 0));
    p.cables.push_back (cable (4, 2, 6, 1));
    p.cables.push_back (cable (6, 0, 7, 0));
    p.cables.push_back (cable (2, 0, 7, 1));
    p.cables.push_back (cable (7, 0, 8, 0));
    p.cables.push_back (cable (8, 0, 9, 0));
    p.cables.push_back (cable (8, 0, 9, 1));

    return p;
}

juce::StringArray presetNames()
{
    juce::StringArray names;
    names.add ("Init / Seq Voice");
    names.add ("Acid Line");
    names.add ("Drone Fold");
    names.add ("Chaos Ring");
    return names;
}

PatchSpec makePreset (int index)
{
    switch (index)
    {
        case 1:  return makeAcidPatch();
        case 2:  return makeDronePatch();
        case 3:  return makeChaosPatch();
        default: return makeInitPatch();
    }
}

// ---------------------------------------------------------------------------
// Serialisation
// ---------------------------------------------------------------------------
juce::String patchToXml (const PatchSpec& patch)
{
    juce::XmlElement xml ("LoomPatch");
    xml.setAttribute ("version", 1);

    for (auto& m : patch.modules)
    {
        auto* e = xml.createNewChildElement ("Module");
        e->setAttribute ("id", m.id);
        e->setAttribute ("type", m.type);
        e->setAttribute ("x", m.x);
        e->setAttribute ("y", m.y);

        const auto* desc = Registry::find (m.type);
        const int count = desc != nullptr ? (int) desc->params.size() : 0;
        for (int i = 0; i < count; ++i)
            e->setAttribute ("p" + juce::String (i), m.params[(size_t) i]);
    }

    for (auto& c : patch.cables)
    {
        auto* e = xml.createNewChildElement ("Cable");
        e->setAttribute ("s", c.srcId);
        e->setAttribute ("sp", c.srcPort);
        e->setAttribute ("d", c.dstId);
        e->setAttribute ("dp", c.dstPort);
    }

    return xml.toString (juce::XmlElement::TextFormat().singleLine());
}

PatchSpec patchFromXml (const juce::String& text)
{
    PatchSpec patch;
    if (text.isEmpty())
        return makeInitPatch();

    auto xml = juce::parseXML (text);
    if (xml == nullptr || ! xml->hasTagName ("LoomPatch"))
        return makeInitPatch();

    for (auto* e : xml->getChildWithTagNameIterator ("Module"))
    {
        PatchModule m;
        m.id = e->getIntAttribute ("id");
        m.type = e->getStringAttribute ("type");
        m.x = (float) e->getDoubleAttribute ("x");
        m.y = (float) e->getDoubleAttribute ("y");
        m.params.fill (0.0f);

        if (const auto* desc = Registry::find (m.type))
            for (size_t i = 0; i < desc->params.size(); ++i)
                m.params[i] = (float) e->getDoubleAttribute ("p" + juce::String ((int) i),
                                                             desc->params[i].def);

        if (Registry::find (m.type) == nullptr)
            continue;

        patch.modules.push_back (m);
    }

    for (auto* e : xml->getChildWithTagNameIterator ("Cable"))
    {
        PatchCable c;
        c.srcId = e->getIntAttribute ("s");
        c.srcPort = e->getIntAttribute ("sp");
        c.dstId = e->getIntAttribute ("d");
        c.dstPort = e->getIntAttribute ("dp");
        patch.cables.push_back (c);
    }

    if (patch.modules.empty())
        patch.cables.clear();

    return patch;
}

} // namespace loom
