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

PatchSpec makeAllModulesPatch (float* outWidth, float* outHeight)
{
    PatchSpec spec;
    const auto& mods = Registry::modules();

    constexpr int cols = 8;
    constexpr float gapX = 26.0f, gapY = 34.0f, margin = 24.0f;

    struct Box { float w = 0.0f, h = 0.0f; };
    std::vector<Box> boxes (mods.size());

    for (size_t m = 0; m < mods.size(); ++m)
    {
        const auto& d = mods[m];
        const int params = (int) d.params.size();
        const int pcols = params > 6 ? 4 : 3;
        const int prows = params == 0 ? 0 : (params + pcols - 1) / pcols;
        const int maxJacks = juce::jmax ((int) d.ins.size(), (int) d.outs.size());

        float w = juce::jmax (148.0f, 24.0f + (float) maxJacks * 26.0f);
        w = juce::jmax (w, 20.0f + (float) pcols * 46.0f);

        const float jackH  = maxJacks > 0 ? 40.0f : 6.0f;
        const float paramH = prows == 0 ? 8.0f : (float) prows * 50.0f + 6.0f;

        boxes[m] = { w, 26.0f + jackH + paramH + jackH };
    }

    float colX[cols] = {};
    float cx = margin;
    for (int c = 0; c < cols; ++c)
    {
        colX[c] = cx;
        float maxW = 0.0f;
        for (size_t m = (size_t) c; m < boxes.size(); m += (size_t) cols)
            maxW = juce::jmax (maxW, boxes[m].w);
        cx += maxW + gapX;
    }

    std::vector<float> rowY;
    float ry = margin;
    for (size_t start = 0; start < boxes.size(); start += (size_t) cols)
    {
        rowY.push_back (ry);
        float maxH = 0.0f;
        for (size_t m = start; m < boxes.size() && m < start + (size_t) cols; ++m)
            maxH = juce::jmax (maxH, boxes[m].h);
        ry += maxH + gapY;
    }

    struct JackSpot { int moduleId = 0, port = 0; float cx = 0.0f, cy = 0.0f; };
    std::vector<JackSpot> ins, outs;

    for (size_t m = 0; m < mods.size(); ++m)
    {
        const auto& d = mods[m];
        PatchModule pm;
        pm.id = spec.nextFreeId();
        pm.type = d.id;
        for (int i = 0; i < (int) d.params.size() && i < kMaxParams; ++i)
            pm.params[(size_t) i] = d.params[(size_t) i].def;

        const int col = (int) m % cols;
        const int row = (int) m / cols;
        const float w = boxes[m].w;
        const float h = boxes[m].h;
        const float x = colX[col];
        const float y = rowY[(size_t) row];

        pm.x = x;
        pm.y = y;
        spec.modules.push_back (pm);

        for (int i = 0; i < (int) d.ins.size(); ++i)
        {
            const float slot = (w - 16.0f) / (float) d.ins.size();
            ins.push_back ({ pm.id, i, x + 8.0f + slot * ((float) i + 0.5f), y + 42.0f });
        }
        for (int i = 0; i < (int) d.outs.size(); ++i)
        {
            const float slot = (w - 16.0f) / (float) d.outs.size();
            outs.push_back ({ pm.id, i, x + 8.0f + slot * ((float) i + 0.5f), y + h - 24.0f });
        }
    }

    std::vector<bool> used (outs.size(), false);

    for (const auto& in : ins)
    {
        int best = -1;
        float bestDist = 1.0e12f;

        for (size_t k = 0; k < outs.size(); ++k)
        {
            if (used[k] || outs[k].moduleId == in.moduleId) continue;
            const float dx = outs[k].cx - in.cx, dy = outs[k].cy - in.cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 < bestDist) { bestDist = d2; best = (int) k; }
        }

        if (best < 0)
            continue;

        used[(size_t) best] = true;
        spec.cables.push_back ({ outs[(size_t) best].moduleId, outs[(size_t) best].port, in.moduleId, in.port });
    }

    // every jack gets a cable: reuse the nearest input for the leftover outputs
    for (size_t k = 0; k < outs.size(); ++k)
    {
        if (used[k] || ins.empty()) continue;

        int best = 0;
        float bestDist = 1.0e12f;
        for (size_t i = 0; i < ins.size(); ++i)
        {
            if (ins[i].moduleId == outs[k].moduleId) continue;
            const float dx = ins[i].cx - outs[k].cx, dy = ins[i].cy - outs[k].cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 < bestDist) { bestDist = d2; best = (int) i; }
        }

        spec.cables.push_back ({ outs[k].moduleId, outs[k].port, ins[(size_t) best].moduleId, ins[(size_t) best].port });
    }

    // the scope should show something: feed it from an oscillator
    int vcoId = 0;
    for (const auto& pm : spec.modules)
        if (pm.type == "vco" && vcoId == 0)
            vcoId = pm.id;

    if (vcoId != 0)
        for (const auto& pm : spec.modules)
            if (pm.type == "scope")
                for (auto& c : spec.cables)
                    if (c.dstId == pm.id)
                    {
                        c.srcId = vcoId;
                        c.srcPort = 0;
                    }

    if (outWidth  != nullptr) *outWidth  = cx - gapX + margin;
    if (outHeight != nullptr) *outHeight = ry - gapY + margin;

    return spec;
}

PatchSpec makeRandomPatch (int seed)
{
    juce::Random rng (seed);

    PatchSpec p;

    auto addModule = [&] (const char* type, int col, int row, float biasMin, float biasMax) -> int
    {
        const auto* d = Registry::find (type);
        if (d == nullptr)
            return 0;

        PatchModule m;
        m.id = p.nextFreeId();
        m.type = type;
        m.x = 30.0f + (float) col * 240.0f;
        m.y = 30.0f + (float) row * 250.0f;

        for (size_t i = 0; i < d->params.size() && i < kMaxParams; ++i)
        {
            const ParamSpec& s = d->params[i];
            const float t = biasMin + (biasMax - biasMin) * rng.nextFloat();

            if (s.steps > 1)
                m.params[i] = s.min + std::round (t * (float) (s.steps - 1)) * (s.max - s.min) / (float) (s.steps - 1);
            else if (s.skew > 0.0f && s.min > 0.0f)
                m.params[i] = s.min * std::pow (s.max / s.min, t);
            else
                m.params[i] = s.min + (s.max - s.min) * t;
        }

        p.modules.push_back (m);
        return m.id;
    };

    const char* oscTypes[] { "vco", "wt", "fmop" };
    const char* filterTypes[] { "svf", "ladder" };

    const auto osc    = addModule (oscTypes[rng.nextInt (3)], 0, 0, 0.3f, 0.8f);
    const auto filter = addModule (filterTypes[rng.nextInt (2)], 1, 0, 0.25f, 0.8f);
    const auto vca    = addModule ("vca", 2, 0, 0.5f, 0.95f);
    const auto out    = addModule ("out", 3, 0, 0.7f, 0.95f);
    const auto env    = addModule ("env", 0, 1, 0.3f, 0.8f);
    const auto lfo    = addModule ("lfo", 1, 1, 0.15f, 0.6f);
    const auto clock  = addModule ("clock", 2, 1, 0.3f, 0.9f);

    if (osc == 0 || filter == 0 || vca == 0 || out == 0)
        return makeInitPatch();

    // osc out 0 exists on every oscillator type (Sine / WT Out / FM Out)
    p.cables.push_back ({ osc, 0, filter, 0 });
    p.cables.push_back ({ filter, 0, vca, 0 });
    p.cables.push_back ({ vca, 0, out, 0 });
    p.cables.push_back ({ vca, 0, out, 1 });

    if (env != 0) p.cables.push_back ({ env, 0, vca, 1 });
    if (lfo != 0) p.cables.push_back ({ lfo, 0, filter, 1 });

    // the envelope needs a gate, otherwise the VCA stays shut and nothing sounds
    if (env != 0 && clock != 0)
    {
        p.cables.push_back ({ clock, 0, env, 0 });
        p.cables.push_back ({ clock, 0, env, 1 });
    }

    // keep the voice audible: the clock must run at a usable rate, the envelope
    // must open, and neither the VCA nor the output may sit near zero
    auto setParam = [&] (const char* type, int id, const char* name, float v)
    {
        if (id == 0) return;
        const auto* d = Registry::find (type);
        if (d == nullptr) return;

        for (auto& mod : p.modules)
        {
            if (mod.id != id || mod.type != juce::String (type)) continue;
            for (size_t i = 0; i < d->params.size() && i < kMaxParams; ++i)
                if (juce::String (d->params[i].name).equalsIgnoreCase (name))
                    mod.params[i] = juce::jlimit (d->params[i].min, d->params[i].max, v);
        }
    };

    setParam ("clock", clock, "Run", 1.0f);
    setParam ("clock", clock, "Rate", 2.0f + 9.0f * rng.nextFloat());
    setParam ("clock", clock, "Width", 0.2f + 0.25f * rng.nextFloat());

    setParam ("env", env, "Attack", 0.002f + 0.03f * rng.nextFloat());
    setParam ("env", env, "Decay", 0.08f + 0.45f * rng.nextFloat());
    setParam ("env", env, "Sustain", 0.15f + 0.6f * rng.nextFloat());
    setParam ("env", env, "Release", 0.1f + 0.5f * rng.nextFloat());

    setParam ("vca", vca, "Level", 0.7f + 0.2f * rng.nextFloat());
    setParam ("out", out, "Master", 0.4f + 0.2f * rng.nextFloat());

    // a sane filter setting: audible cutoff, modest resonance (no self-osc spikes)
    const juce::String ftype (filterTypes[0]);
    juce::ignoreUnused (ftype);
    for (auto& mod : p.modules)
    {
        if (mod.id != filter) continue;
        if (mod.type == "svf" || mod.type == "ladder")
        {
            const auto* d = Registry::find (mod.type.toRawUTF8());
            if (d == nullptr) continue;
            const float cutoff = 150.0f * std::pow (20.0f, rng.nextFloat());
            const float res    = 0.05f + 0.2f * rng.nextFloat();
            for (size_t i = 0; i < d->params.size() && i < kMaxParams; ++i)
            {
                const juce::String pname (d->params[i].name);
                if (pname == "Cutoff") mod.params[i] = cutoff;
                else if (pname == "Res") mod.params[i] = res;
            }
        }
    }

    return p;
}

juce::StringArray presetNames()
{
    juce::StringArray names;
    names.add ("Init / Seq Voice");
    names.add ("Acid Line");
    names.add ("Drone Fold");
    names.add ("Chaos Ring");
    names.add (juce::String::fromUTF8 ("\xe5\x85\xa8\xe6\xa8\xa1\xe5\x9d\x97") + " / All 32");
    return names;
}

PatchSpec makePreset (int index)
{
    switch (index)
    {
        case 1:  return makeAcidPatch();
        case 2:  return makeDronePatch();
        case 3:  return makeChaosPatch();
        case 4:  return makeAllModulesPatch();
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

// ---------------------------------------------------------------------------
// User presets on disk
// ---------------------------------------------------------------------------
juce::File userPresetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Loom Modular")
                   .getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::StringArray userPresetNames()
{
    juce::StringArray names;
    for (auto& f : userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.loompatch"))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

bool saveUserPreset (const juce::String& name, const PatchSpec& spec)
{
    const auto clean = name.trim().replaceCharacters ("/\\:*?\"<>|", "_________");
    if (clean.isEmpty())
        return false;

    auto file = userPresetFolder().getChildFile (clean + ".loompatch");
    return file.replaceWithText (patchToXml (spec));
}

bool loadUserPreset (const juce::String& name, PatchSpec& out)
{
    auto file = userPresetFolder().getChildFile (name + ".loompatch");
    if (! file.existsAsFile())
        return false;

    out = patchFromXml (file.loadFileAsString());
    return ! out.modules.empty();
}

} // namespace loom
