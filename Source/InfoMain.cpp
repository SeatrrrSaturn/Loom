#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include "Engine.h"
#include "Patch.h"

int main()
{
    using namespace loom;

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
