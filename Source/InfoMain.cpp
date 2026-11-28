#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

#include "Engine.h"
#include "Patch.h"
#include "PluginEditor.h"
#include "ui/Lang.h"
#include "PluginProcessor.h"

namespace
{

struct JackRef
{
    int moduleId = 0;
    int port = 0;
    float cx = 0.0f, cy = 0.0f;
};

// One instance of every registered module, packed on a grid, with every input
// patched and every output used at least once (nearest-neighbour wiring).
loom::PatchSpec makeFullPatch (float& outW, float& outH)
{
    using namespace loom;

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

    // column x offsets sized by the widest card that lands in that column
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

    // row y offsets sized by the tallest card in each row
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

    std::vector<JackRef> ins, outs;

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

    outW = cx - gapX + margin;
    outH = ry - gapY + margin;

    std::vector<bool> used (outs.size(), false);

    for (const auto& in : ins)
    {
        int best = 0;
        float bestDist = 1.0e12f;

        for (size_t k = 0; k < outs.size(); ++k)
        {
            if (used[k] || outs[k].moduleId == in.moduleId) continue;
            const float dx = outs[k].cx - in.cx, dy = outs[k].cy - in.cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 < bestDist) { bestDist = d2; best = (int) k; }
        }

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

    // make sure the scope actually shows a waveform: feed it from an oscillator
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

    return spec;
}

bool writeShot (const juce::File& out)
{
    juce::ScopedJuceInitialiser_GUI gui;

    loom::LoomAudioProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());

    if (ed == nullptr)
        return false;

    float needW = 0.0f, needH = 0.0f;
    const auto spec = makeFullPatch (needW, needH);

    // run the engine for a moment so the oscilloscope buffers hold real audio
    proc.commitPatch (spec);
    proc.prepareToPlay (48000.0, 512);
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 96; ++i)
        {
            buffer.clear();
            proc.processBlock (buffer, midi);
        }
    }

    ed->setSize ((int) std::ceil (needW), (int) std::ceil (needH));

    if (auto* le = dynamic_cast<loom::LoomEditor*> (ed.get()))
        le->loadPatchForShot (spec);

    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.7f);

    out.deleteFile();
    juce::FileOutputStream os (out);
    if (! os.openedOk())
        return false;

    juce::PNGImageFormat png;
    return png.writeImageToStream (img, os);
}

} // namespace

int main (int argc, char** argv)
{
    using namespace loom;

    if (argc >= 2 && juce::String (argv[1]) == "--fonttest")
    {
        juce::Image img (juce::Image::ARGB, 760, 620, true);
        {
            juce::Graphics g (img);
            g.fillAll (juce::Colour (0xff101317));
            const juce::String text = juce::String::fromUTF8 ("\xe6\x8c\xaf\xe8\x8d\xa1\xe5\x99\xa8  Modular 123");

            juce::MemoryBlock d;
            juce::File ("C:/Windows/Fonts/simhei.ttf").loadFileAsData (d);
            auto fileface = juce::Typeface::createSystemTypefaceFor (d.getData(), d.getSize());

            struct Row { juce::String label; juce::Font font; };
            std::vector<Row> rows {
                { "file:simhei", juce::Font (juce::FontOptions (fileface).withHeight (22.0f)) },
                { "name:SimHei", juce::Font (juce::FontOptions ("SimHei", 22.0f, juce::Font::plain)) },
                { "name:Microsoft YaHei UI", juce::Font (juce::FontOptions ("Microsoft YaHei UI", 22.0f, juce::Font::plain)) },
                { "name:DengXian", juce::Font (juce::FontOptions ("DengXian", 22.0f, juce::Font::plain)) },
                { "theme::zhSans 22", theme::zhSans (22.0f) },
                { "theme::zhSans 13", theme::zhSans (13.0f) },
                { "theme::zhSans 11.5", theme::zhSans (11.5f) }
            };

            int y = 10;
            for (auto& r : rows)
            {
                g.setColour (juce::Colours::grey);
                g.setFont (juce::Font (juce::FontOptions (14.0f)));
                g.drawText (r.label + "  w=" + juce::String (r.font.getStringWidth (text)),
                            juce::Rectangle<int> (12, y, 740, 20), juce::Justification::bottomLeft, false);
                std::cout << "row=" << r.label
                          << " h=" << r.font.getHeight()
                          << " w=" << r.font.getStringWidth (text)
                          << " face=" << (r.font.getTypefacePtr() != nullptr ? r.font.getTypefacePtr()->getName() : juce::String ("null"))
                          << " ptr=" << (r.font.getTypefacePtr() != nullptr ? "ok" : "null") << "\n";
                g.setColour (juce::Colours::white);
                g.setFont (r.font);
                g.drawText (text, juce::Rectangle<int> (12, y + 22, 740, 36), juce::Justification::centredLeft, false);
                y += 80;
            }
        }
        juce::File out (argc >= 3 ? juce::String (argv[2]) : juce::String ("D:/work/Loom/docs/_fonttest.png"));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat png;
        png.writeImageToStream (img, os);
        std::cout << "fonttest ok\n";
        return 0;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--text")
    {
        auto s = zh::cardTitle ("vco", "VCO");
        auto lit = juce::String ("振荡器");
        std::cout << "lit=" << juce::String::toHexString (lit.toRawUTF8(), lit.getNumBytesAsUTF8()) << "\n";
        for (auto& n : juce::Font::findAllTypefaceNames()) if (n.containsIgnoreCase("hei") || n.containsIgnoreCase("deng") || n.containsIgnoreCase("song") || n.containsIgnoreCase("yahei")) std::cout << "font: " << n << "\n";
        std::cout << "fontdbg=" << theme::zhDebugInfo() << "\n";
        std::cout << "len=" << s.length() << " text=" << s.toRawUTF8() << "\n";
        std::cout << "escaped=" << juce::String::toHexString (s.toRawUTF8(), s.getNumBytesAsUTF8()) << "\n";
        return 0;
    }

    if (argc >= 2 && juce::String (argv[1]) == "--layout")
    {
        float ww = 0.0f, hh = 0.0f;
        const auto sp = makeFullPatch (ww, hh);
        for (const auto& m : sp.modules)
            std::cout << "id=" << m.id << " type=" << m.type << " x=" << m.x << " y=" << m.y << "\n";
        std::cout << "canvas " << ww << "x" << hh << "\n";
        return 0;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--shot")
    {
        const bool ok = writeShot (juce::File (juce::String (argv[2])));
        std::cout << "shot " << (ok ? "ok" : "failed") << " -> " << argv[2] << "\n";
        return ok ? 0 : 1;
    }

    const auto& mods = Registry::modules();
    int jacks = 0, params = 0, inputs = 0, outputs = 0;

    std::cout << "LOOM module inventory\n";
    std::cout << "=====================\n";
    std::cout << "modules : " << mods.size() << "\n";

    for (const auto& m : mods)
    {
        const int ins  = (int) m.ins.size();
        const int outs = (int) m.outs.size();
        jacks  += ins + outs;
        inputs += ins;
        outputs += outs;
        params += (int) m.params.size();

        std::cout << "  " << m.id << "\t" << m.name << "\t[" << m.category << "]"
                  << "\tin:" << ins << " out:" << outs << " params:" << m.params.size() << "\n";
    }

    std::cout << "=====================\n";
    std::cout << "jacks   : " << jacks << "  (in " << inputs << " / out " << outputs << ")\n";
    std::cout << "params  : " << params << "\n";
    std::cout << "categories: " << Registry::categories().joinIntoString (", ") << "\n\n";

    float fw = 0.0f, fh = 0.0f;
    const auto full = makeFullPatch (fw, fh);
    std::cout << "full patch: " << full.modules.size() << " modules, "
              << full.cables.size() << " cables\n\n";

    // ---------------------------------------------------------------------
    // Offline render test: the init patch must produce a stable signal.
    // ---------------------------------------------------------------------
    for (int preset = 0; preset < 4; ++preset)
    {
        LoomEngine engine;
        engine.prepare (48000.0);
        engine.setPatch (makePreset (preset));

        constexpr int kBlock = 512;
        constexpr int kSeconds = 2;
        std::vector<float> left ((size_t) kBlock), right ((size_t) kBlock);
        juce::MidiBuffer midi;

        double sumSq = 0.0, peak = 0.0;
        int nan = 0, finite = 0;

        for (int b = 0; b < kSeconds * 48000 / kBlock; ++b)
        {
            engine.process (left.data(), right.data(), kBlock, midi);
            for (int i = 0; i < kBlock; ++i)
            {
                const float v = left[(size_t) i];
                if (! std::isfinite (v)) { ++nan; continue; }
                ++finite;
                sumSq += (double) v * v;
                peak = std::max (peak, (double) std::abs (v));
            }
        }

        const double rms = finite > 0 ? std::sqrt (sumSq / finite) : 0.0;
        std::cout << "render[" << presetNames()[preset] << "] peak=" << peak
                  << " rms=" << rms << " nan=" << nan << "\n";
    }

    return 0;
}
