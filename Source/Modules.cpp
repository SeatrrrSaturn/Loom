#include "Module.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace loom
{
namespace
{

// ---------------------------------------------------------------------------
// Deterministic, allocation-free noise source.
// ---------------------------------------------------------------------------
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float unit()   { return (float) (next() & 0x00FFFFFFu) / 16777216.0f; }
    inline float bipolar(){ return unit() * 2.0f - 1.0f; }
};

// ===========================================================================
//  MIDI IN
// ===========================================================================
class MidiInModule : public Module
{
public:
    void process (const float*, float* out, ProcessContext& c) override
    {
        out[0] = c.midiGate;
        out[1] = c.midiPitch;
        out[2] = c.midiVelocity;
        out[3] = c.midiTrig;
    }
};

// ===========================================================================
//  CLOCK
// ===========================================================================
class ClockModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        if (p[2] < 0.5f)
        {
            out[0] = out[1] = out[2] = out[3] = 0.0f;
            return;
        }

        if (dsp::risingEdge (in[0], lastSync))
            phase = 0.0f;

        float rate = p[0] * std::pow (2.0f, dsp::clamp (in[1], -2.0f, 2.0f) * 4.0f);
        rate = dsp::clamp (rate, 0.01f, 400.0f);

        phase += rate / (float) sr;
        while (phase >= 1.0f)
        {
            phase -= 1.0f;
            beat++;
        }

        const bool high = phase < p[1];
        const int  b = (int) beat;

        out[0] = high ? 1.0f : 0.0f;
        out[1] = (high && (b % 2) == 0) ? 1.0f : 0.0f;
        out[2] = (high && (b % 4) == 0) ? 1.0f : 0.0f;
        out[3] = (high && (b % 8) == 0) ? 1.0f : 0.0f;
    }

private:
    float phase = 0.0f, lastSync = 0.0f;
    double beat = 0.0;
};

// ===========================================================================
//  SEQ-8 : eight step analogue sequencer
// ===========================================================================
class Seq8Module : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        if (dsp::risingEdge (in[1], lastReset))
        {
            step = 0;
            gateTime = 0.0f;
        }

        if (dsp::risingEdge (in[0], lastClock))
        {
            step = (step + 1) % 8;
            eocPulse = 1.0f;
            gap = gapCounter / (float) sr;
            gapCounter = 0.0f;
            gateTime = dsp::clamp (gap * p[9], 0.0005f, 2.0f);
        }

        gapCounter += 1.0f;
        gateTime = std::max (0.0f, gateTime - 1.0f / (float) sr);
        eocPulse = std::max (0.0f, eocPulse - 1.0f / (float) sr);

        const float target = p[step] / 12.0f + in[2];
        const float glide = dsp::clamp01 (p[8]);
        const float coef = glide < 0.01f ? 1.0f : 0.0004f + (1.0f - glide) * 0.002f;
        cv += (target - cv) * coef;

        out[0] = cv;
        out[1] = gateTime > 0.0f ? 1.0f : 0.0f;
        out[2] = eocPulse > 0.0f ? 1.0f : 0.0f;
    }

private:
    int   step = 0;
    float cv = 0.0f, gateTime = 0.0f, eocPulse = 0.0f;
    float lastClock = 0.0f, lastReset = 0.0f;
    float gapCounter = 1.0f, gap = 0.2f;
};

// ===========================================================================
//  TRIG SEQ : eight lanes of gates
// ===========================================================================
class TrigSeqModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        for (int i = 0; i < 8; ++i)
            out[i] = 0.0f;

        if (dsp::risingEdge (in[1], lastReset))
        {
            step = 0;
            gateTime = 0.0f;
        }

        if (dsp::risingEdge (in[0], lastClock))
        {
            step = (step + 1) % 8;
            gateTime = p[8];
        }

        gateTime = std::max (0.0f, gateTime - 1.0f / (float) sr);

        if (gateTime > 0.0f && p[step] > 0.5f)
            out[step] = 1.0f;
    }

private:
    int   step = 0;
    float gateTime = 0.0f, lastClock = 0.0f, lastReset = 0.0f;
};

// ===========================================================================
//  LFO
// ===========================================================================
class LfoModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        if (dsp::risingEdge (in[1], lastReset))
            phase = 0.0f;

        float rate = p[0] * std::pow (2.0f, dsp::clamp (in[0], -2.0f, 2.0f) * 4.0f);
        rate = dsp::clamp (rate, 0.001f, 60.0f);
        phase += rate / (float) sr;

        if (phase >= 1.0f)
        {
            phase -= 1.0f;
            held = rng.bipolar();
        }

        float t = phase + p[1];
        t -= std::floor (t);

        out[0] = std::sin (t * juce::MathConstants<float>::twoPi);
        out[1] = 1.0f - 4.0f * std::abs (t - 0.5f);
        out[2] = t < 0.5f ? 1.0f : -1.0f;
        out[3] = held;
    }

private:
    float phase = 0.0f, held = 0.0f, lastReset = 0.0f;
    Rng rng;
};

// ===========================================================================
//  ENVELOPE
// ===========================================================================
class EnvelopeModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        const bool gate = in[0] > 0.5f;
        const bool trig = dsp::risingEdge (in[1], lastTrig);
        const float scale = std::pow (2.0f, dsp::clamp (in[2], -2.0f, 2.0f) * 4.0f);

        const float A = std::max (0.0005f, p[0] * scale);
        const float D = std::max (0.0005f, p[1] * scale);
        const float S = dsp::clamp01 (p[2]);
        const float R = std::max (0.0005f, p[3] * scale);

        if (trig)
        {
            stage = 1;
            env = 0.0f;
        }

        if (gate && stage == 0)
            stage = 1;
        if (! gate && (stage == 1 || stage == 2 || stage == 3))
            stage = 4;

        switch (stage)
        {
            case 1:
                env += 1.0f / (A * (float) sr);
                if (env >= 1.0f) { env = 1.0f; stage = 2; }
                break;
            case 2:
            {
                const float coef = 1.0f - std::exp (-1.0f / (D * (float) sr * 0.25f));
                env += (S - env) * coef;
                if (std::abs (env - S) < 0.0005f) { env = S; stage = 3; }
                break;
            }
            case 3:
                env = S;
                break;
            case 4:
            {
                const float coef = 1.0f - std::exp (-1.0f / (R * (float) sr * 0.25f));
                env += (0.0f - env) * coef;
                if (env < 0.0005f) { env = 0.0f; stage = 0; }
                break;
            }
            default:
                env = 0.0f;
                break;
        }

        out[0] = env;
        out[1] = 1.0f - env;
    }

private:
    float env = 0.0f, lastTrig = 0.0f;
    int   stage = 0;
};

// ===========================================================================
//  VCO
// ===========================================================================
class VcoModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        if (dsp::risingEdge (in[2], lastSync))
            phase = 0.0f;

        const float semis = p[0] + p[1] / 100.0f;
        const float fmOct = dsp::clamp (in[1], -8.0f, 8.0f) * p[3];
        float freq = 261.6256f * std::pow (2.0f, semis / 12.0f + in[0] + fmOct);
        freq = dsp::clamp (freq, 0.2f, (float) sr * 0.47f);

        const float dt = freq / (float) sr;
        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;

        const float pw = dsp::clamp (p[2], 0.02f, 0.98f);

        out[0] = std::sin (phase * juce::MathConstants<float>::twoPi);
        out[1] = 1.0f - 4.0f * std::abs (phase - 0.5f);
        out[2] = 2.0f * phase - 1.0f - dsp::polyBlep (phase, dt);
        out[3] = (phase < pw ? 1.0f : -1.0f)
                 + dsp::polyBlep (phase, dt)
                 - dsp::polyBlep (std::fmod (phase + (1.0f - pw), 1.0f), dt);
    }

private:
    float phase = 0.0f, lastSync = 0.0f;
};

// ===========================================================================
//  WT OSC : procedural wavetable oscillator
// ===========================================================================
class WtOscModule : public Module
{
public:
    void prepare (double newSampleRate) override
    {
        Module::prepare (newSampleRate);
        if (! tables.empty())
            return;

        constexpr int kTables = 8, kSize = 1024;
        tables.assign ((size_t) kTables * kSize, 0.0f);
        Rng rng;

        for (int t = 0; t < kTables; ++t)
        {
            float* tab = tables.data() + (size_t) t * kSize;
            for (int n = 1; n <= 28; ++n)
            {
                float amp = 0.0f;
                switch (t)
                {
                    case 0: amp = n == 1 ? 1.0f : 0.0f; break;
                    case 1: amp = (n == 1 ? 1.0f : (n == 2 ? 0.55f : 0.0f)); break;
                    case 2: amp = (n % 2 == 1) ? 1.0f / (float) n : 0.0f; break;
                    case 3: amp = 1.0f / (float) n; break;
                    case 4: amp = std::exp (-0.5f * std::pow ((float) (n - 5) / 2.2f, 2.0f)); break;
                    case 5: amp = (n % 2 == 0) ? 1.0f / (float) n : 0.0f; break;
                    case 6: amp = std::exp (-(float) n / 3.0f); break;
                    default: amp = rng.unit() / std::pow ((float) n, 0.9f); break;
                }

                const float phase = rng.unit();
                for (int i = 0; i < kSize; ++i)
                    tab[i] += amp * std::sin (juce::MathConstants<float>::twoPi
                                              * ((float) i / kSize * n + phase));
            }

            float peak = 0.0f;
            for (int i = 0; i < kSize; ++i)
                peak = std::max (peak, std::abs (tab[i]));
            if (peak > 0.0f)
                for (int i = 0; i < kSize; ++i)
                    tab[i] /= peak;
        }
    }

    void process (const float* in, float* out, ProcessContext& c) override
    {
        const float fm = dsp::clamp (in[1], -4.0f, 4.0f) * p[2];
        float freq = 261.6256f * std::pow (2.0f, p[0] / 12.0f + in[0] + fm);
        freq = dsp::clamp (freq, 1.0f, (float) sr * 0.45f);

        const float dt = freq / (float) sr;
        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;

        const float shape = dsp::clamp01 (p[1] + in[2]);
        const float pos = shape * 7.0f;
        const int   a = (int) pos;
        const int   b = std::min (a + 1, 7);
        const float mix = pos - (float) a;
        const float frac = phase * 1024.0f;
        const int   i0 = (int) frac;
        const int   i1 = (i0 + 1) & 1023;
        const float f = frac - (float) i0;

        auto read = [this] (int table, int i0, int i1, float f)
        {
            const float* t = tables.data() + (size_t) table * 1024;
            return t[i0] + (t[i1] - t[i0]) * f;
        };

        const float va = read (a, i0, i1, f);
        const float vb = read (b, i0, i1, f);

        out[0] = va + (vb - va) * mix;
        out[1] = (std::fmod (phase * 2.0f, 1.0f) < 0.5f) ? 0.9f : -0.9f;
    }

private:
    static constexpr int kTableSize = 1024;
    std::vector<float> tables;
    float phase = 0.0f;
};

// ===========================================================================
//  FM OP
// ===========================================================================
class FmOpModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        float freq = 261.6256f * std::pow (2.0f, p[0] / 12.0f + in[0] + in[2] * p[2]);
        freq = dsp::clamp (freq, 0.5f, (float) sr * 0.45f);

        phase += freq / (float) sr;
        if (phase >= 1.0f) phase -= 1.0f;

        const float mod = in[1] * p[1] * 0.25f;
        const float a = phase + mod;

        out[0] = std::sin (a * juce::MathConstants<float>::twoPi);
        out[1] = std::cos (a * juce::MathConstants<float>::twoPi);
    }

private:
    float phase = 0.0f;
};

// ===========================================================================
//  NOISE
// ===========================================================================
class NoiseModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        const float white = rng.bipolar();

        pinkState += (white - pinkState) * 0.04f;
        pink2 += (pinkState - pink2) * 0.04f;

        float rate = dsp::clamp (p[0] * std::pow (2.0f, dsp::clamp (in[0], -2.0f, 2.0f) * 3.0f),
                                 5.0f, (float) sr * 0.45f);
        phase += rate / (float) sr;
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            held = rng.bipolar();
        }

        out[0] = white;
        out[1] = (pinkState * 2.2f + pink2 * 1.6f + white * 0.25f) * 0.5f;
        out[2] = held;
    }

private:
    Rng rng;
    float pinkState = 0.0f, pink2 = 0.0f, held = 0.0f, phase = 0.0f;
};

// ===========================================================================
//  RANDOM
// ===========================================================================
class RandomModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        const bool reTrig = dsp::risingEdge (in[1], lastTrig);
        float rate = p[0] * std::pow (2.0f, dsp::clamp (in[0], -2.0f, 2.0f) * 4.0f);
        rate = dsp::clamp (rate, 0.001f, 60.0f);

        phase += rate / (float) sr;
        if (phase >= 1.0f || reTrig)
        {
            phase -= std::floor (phase);
            target = rng.bipolar();
        }

        smooth += (target - smooth) * (0.0008f + 0.03f * p[1]);
        out[0] = smooth;
        out[1] = target;
    }

private:
    Rng rng;
    float phase = 0.0f, target = 0.0f, smooth = 0.0f, lastTrig = 0.0f;
};

// ===========================================================================
//  SAMPLE & HOLD
// ===========================================================================
class SampleHoldModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        if (dsp::risingEdge (in[1], lastTrig))
            held = in[0];

        const float slew = dsp::clamp01 (p[0]);
        const float coef = slew < 0.001f ? 1.0f : 0.0005f + (1.0f - slew) * 0.06f;
        smoothed += (held - smoothed) * coef;
        out[0] = smoothed;
    }

private:
    float held = 0.0f, smoothed = 0.0f, lastTrig = 0.0f;
};

// ===========================================================================
//  QUANTIZER
// ===========================================================================
class QuantizerModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float grids = std::max (1.0f, std::round (p[0]));
        const float q = std::round (in[0] * grids) / grids;

        if (std::abs (q - lastQ) > 0.0001f)
        {
            lastQ = q;
            pulse = 1.0f;
        }
        else
        {
            pulse = std::max (0.0f, pulse - 1.0f / (float) sr * 400.0f);
        }

        out[0] = q;
        out[1] = pulse > 0.0f ? 1.0f : 0.0f;
    }

private:
    float lastQ = 0.0f, pulse = 0.0f;
};

// ===========================================================================
//  SLEW LIMITER
// ===========================================================================
class SlewModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float t = std::abs (in[0] - value);
        const float time = (in[0] > value) ? p[0] : p[1];
        const float maxStep = 1.0f / (std::max (0.0005f, time) * (float) sr);
        value += dsp::clamp (in[0] - value, -maxStep, maxStep);
        juce::ignoreUnused (t);
        out[0] = value;
    }

private:
    float value = 0.0f;
};

// ===========================================================================
//  ATTENUVERTER
// ===========================================================================
class AttenModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        out[0] = in[0] * p[0];
    }
};

// ===========================================================================
//  OFFSET / ADDER
// ===========================================================================
class OffsetModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        out[0] = in[0] * p[0] + in[1] * p[1] + in[2] * p[2];
    }
};

// ===========================================================================
//  COMPARATOR
// ===========================================================================
class ComparatorModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float threshold = p[0] + in[1];
        const float hyst = std::max (0.0001f, p[1]);
        const float a = in[0];

        if (state > 0.5f)
        {
            if (a < threshold - hyst) state = 0.0f;
        }
        else
        {
            if (a > threshold + hyst) state = 1.0f;
        }

        out[0] = state;
        out[1] = 1.0f - state;
    }

private:
    float state = 0.0f;
};

// ===========================================================================
//  LOGIC
// ===========================================================================
class LogicModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const bool a = in[0] > 0.5f, b = in[1] > 0.5f;
        out[0] = (a && b) ? 1.0f : 0.0f;
        out[1] = (a || b) ? 1.0f : 0.0f;
        out[2] = (a != b) ? 1.0f : 0.0f;
        out[3] = a ? 0.0f : 1.0f;
    }
};

// ===========================================================================
//  MULTIPLE
// ===========================================================================
class MultModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        out[0] = out[1] = out[2] = out[3] = in[0];
    }
};

// ===========================================================================
//  MIXER
// ===========================================================================
class MixerModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        float sum = 0.0f;
        for (int i = 0; i < 4; ++i)
            sum += in[i] * p[i];
        out[0] = sum;
    }
};

// ===========================================================================
//  VCA
// ===========================================================================
class VcaModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        float cv = dsp::clamp (in[1], 0.0f, 1.0f);
        if (p[1] > 0.01f)
            cv = std::pow (cv, 1.0f + p[1] * 3.0f);
        out[0] = in[0] * cv * p[0];
    }
};

// ===========================================================================
//  STATE VARIABLE FILTER
// ===========================================================================
class SvfModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float fc = dsp::clamp (p[0] * std::pow (2.0f, dsp::clamp (in[1], -4.0f, 4.0f) * 2.0f),
                                     8.0f, (float) sr * 0.45f);
        const float res = dsp::clamp01 (p[1] + in[2] * 0.5f);
        const float q = 0.5f + res * res * 24.0f;
        const float k = 1.0f / q;

        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float v0 = in[0];
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        out[0] = v2;
        out[1] = v1;
        out[2] = v0 - k * v1 - v2;
        out[3] = out[2] + v2;
    }

private:
    float ic1 = 0.0f, ic2 = 0.0f;
};

// ===========================================================================
//  LADDER FILTER
// ===========================================================================
class LadderModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float fc = dsp::clamp (p[0] * std::pow (2.0f, dsp::clamp (in[1], -4.0f, 4.0f) * 2.0f),
                                     10.0f, (float) sr * 0.42f);
        const float res = dsp::clamp01 (p[1] + in[2] * 0.5f);
        const float g = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);

        float fb = res * 3.6f;
        const float x = dsp::tanhSat ((in[0] * (1.0f + p[2] * 2.0f) - fb * y4) * 1.2f) * 0.8f;

        y1 += g * (x - y1);
        y2 += g * (y1 - y2);
        y3 += g * (y2 - y3);
        y4 += g * (y3 - y4);

        out[0] = y4;
        out[1] = in[0] - y4;
    }

private:
    float y1 = 0.0f, y2 = 0.0f, y3 = 0.0f, y4 = 0.0f;
};

// ===========================================================================
//  WAVE FOLDER
// ===========================================================================
class WaveFolderModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        float x = in[0] * (0.2f + p[0] * 8.0f) + p[1] + in[1] * 2.0f;
        x = dsp::clamp (x, -8.0f, 8.0f);

        for (int i = 0; i < 4; ++i)
        {
            if (x > 1.0f)  x = 2.0f - x;
            if (x < -1.0f) x = -2.0f - x;
        }

        out[0] = x;
    }
};

// ===========================================================================
//  DECIMATOR
// ===========================================================================
class DecimatorModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        float rate = dsp::clamp (p[0] * std::pow (2.0f, dsp::clamp (in[1], -4.0f, 4.0f) * 3.0f),
                                20.0f, (float) sr);
        phase += rate / (float) sr;

        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            const float bits = std::max (1.0f, std::round (p[1]));
            const float levels = std::pow (2.0f, bits - 1.0f);
            held = std::round (dsp::clamp (in[0], -1.0f, 1.0f) * levels) / levels;
        }

        out[0] = held;
    }

private:
    float phase = 0.0f, held = 0.0f;
};

// ===========================================================================
//  RING MODULATOR
// ===========================================================================
class RingModModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float depth = dsp::clamp01 (p[0]);
        out[0] = in[0] * (1.0f - depth + depth * in[1]);
    }
};

// ===========================================================================
//  DELAY
// ===========================================================================
class DelayModule : public Module
{
public:
    void prepare (double newSampleRate) override
    {
        Module::prepare (newSampleRate);
        const int n = (int) (newSampleRate * 2.2) + 4;
        buffer.assign ((size_t) n, 0.0f);
        writePos = 0;
    }

    void process (const float* in, float* out, ProcessContext&) override
    {
        if (buffer.empty())
            return;

        const float time = dsp::clamp (p[0] + dsp::clamp (in[1], -0.5f, 0.5f) * 1.5f, 0.001f, 2.0f);
        const float fb = dsp::clamp01 (p[1] + in[2] * 0.5f);

        const int size = (int) buffer.size();
        const float readPosF = (float) writePos - time * (float) sr;
        auto readAt = [this, size] (float pos)
        {
            float p = std::fmod (pos, (float) size);
            if (p < 0.0f) p += (float) size;
            const int i0 = (int) p;
            const int i1 = (i0 + 1) % size;
            const float f = p - (float) i0;
            return buffer[(size_t) i0] + (buffer[(size_t) i1] - buffer[(size_t) i0]) * f;
        };

        const float wet = readAt (readPosF);
        buffer[(size_t) writePos] = in[0] + wet * fb;
        writePos = (writePos + 1) % size;

        out[0] = in[0] * (1.0f - p[2]) + wet * p[2];
        out[1] = readAt ((float) writePos - time * 0.5f * (float) sr) * p[2];
    }

    void reset() override
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

private:
    std::vector<float> buffer;
    int writePos = 0;
};

// ===========================================================================
//  REVERB : compact Schroeder network
// ===========================================================================
class ReverbModule : public Module
{
public:
    void prepare (double newSampleRate) override
    {
        Module::prepare (newSampleRate);
        const double scale = newSampleRate / 44100.0;
        const int lens[6] = { 1116, 1188, 1277, 1356, 1426, 1491 };
        const int ap[2]  = { 556, 441 };

        lines.assign (6, {});
        for (int i = 0; i < 6; ++i)
        {
            lines[(size_t) i].buffer.assign ((size_t) (lens[i] * scale) + 2, 0.0f);
            lines[(size_t) i].pos = 0;
        }
        allpass.assign (2, {});
        for (int i = 0; i < 2; ++i)
        {
            allpass[(size_t) i].buffer.assign ((size_t) (ap[i] * scale) + 2, 0.0f);
            allpass[(size_t) i].pos = 0;
        }
    }

    void process (const float* in, float* out, ProcessContext&) override
    {
        if (lines.empty())
            return;

        const float decay = dsp::clamp01 (p[1] + in[1] * 0.4f) * 0.92f;
        const float damp = dsp::clamp01 (p[2]);
        const float input = in[0] * 0.35f;
        const float size = dsp::clamp (p[0], 0.3f, 2.0f);

        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < 6; ++i)
        {
            Line& l = lines[(size_t) i];
            const int len = (int) l.buffer.size();
            const int extra = (int) ((2.0f - size) * 0.5f * (float) len);
            const int rd = (l.pos + len - extra) % len;
            const float y = l.buffer[(size_t) rd];
            l.store = y * (1.0f - damp * 0.8f) + l.store * damp * 0.8f;
            l.buffer[(size_t) l.pos] = input + l.store * decay;
            l.pos = (l.pos + 1) % len;

            if (i < 3) sumL += y;
            else       sumR += y;
        }

        for (int i = 0; i < 2; ++i)
        {
            Line& a = allpass[(size_t) i];
            const float y = a.buffer[(size_t) a.pos];
            const float x = (i == 0 ? sumL : sumR) + y * 0.5f;
            a.buffer[(size_t) a.pos] = x;
            a.pos = (a.pos + 1) % (int) a.buffer.size();
            if (i == 0) sumL = y - x * 0.5f;
            else        sumR = y - x * 0.5f;
        }

        out[0] = in[0] * (1.0f - p[3]) + sumL * p[3];
        out[1] = in[0] * (1.0f - p[3]) + sumR * p[3];
    }

private:
    struct Line
    {
        std::vector<float> buffer;
        int pos = 0;
        float store = 0.0f;
    };

    std::vector<Line> lines, allpass;
};

// ===========================================================================
//  DRIVE
// ===========================================================================
class DriveModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float drive = 1.0f + p[0] * 14.0f + dsp::clamp (in[1], 0.0f, 4.0f) * 6.0f;
        float x = dsp::tanhSat (in[0] * drive);
        tone += (x - tone) * (0.02f + p[1] * 0.6f);
        out[0] = tone / std::max (0.5f, std::sqrt (drive) * 0.65f);
    }

private:
    float tone = 0.0f;
};

// ===========================================================================
//  CROSSFADER
// ===========================================================================
class XFadeModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext&) override
    {
        const float x = dsp::clamp01 (p[0] + in[2]);
        out[0] = in[0] * (1.0f - x) + in[1] * x;
    }
};

// ===========================================================================
//  SCOPE (thru + meter)
// ===========================================================================
class ScopeModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        out[0] = in[0];
        if (c.level != nullptr && std::isfinite (in[0]))
        {
            const float abs = std::abs (in[0]);
            float expected = c.level->load (std::memory_order_relaxed);
            if (abs > expected)
                c.level->store (abs, std::memory_order_relaxed);
        }
    }
};

// ===========================================================================
//  OUTPUT
// ===========================================================================
class OutputModule : public Module
{
public:
    void process (const float* in, float* out, ProcessContext& c) override
    {
        juce::ignoreUnused (out);
        const float gain = p[0];
        const float left = in[0] * gain;
        const float right = (c.inputsConnected != nullptr && c.inputsConnected[1] ? in[1] : in[0]) * gain;
        c.outL[c.index] += left;
        c.outR[c.index] += right;
    }
};

// ---------------------------------------------------------------------------
//  Factories
// ---------------------------------------------------------------------------
template <typename T>
std::unique_ptr<Module> make() { return std::make_unique<T>(); }

#define INS(...) { __VA_ARGS__ }
#define OUTS(...) { __VA_ARGS__ }
#define PRM(n, mn, mx, df, st, sk, un) { n, mn, mx, df, st, sk, un }

std::vector<ModuleDesc> buildRegistry()
{
    std::vector<ModuleDesc> r;
    r.reserve (32);

    r.push_back ({ "midi", "MIDI IN", "Sources",
        INS(),
        OUTS ({ "Gate", PortKind::gate, 0.0f }, { "Pitch", PortKind::cv, 0.0f },
              { "Vel", PortKind::cv, 0.0f }, { "Trig", PortKind::trigger, 0.0f }),
        {},
        &make<MidiInModule> });

    r.push_back ({ "noise", "NOISE", "Sources",
        INS ({ "Rate", PortKind::cv, 0.0f }),
        OUTS ({ "White", PortKind::audio, 0.0f }, { "Pink", PortKind::audio, 0.0f },
              { "Metal", PortKind::audio, 0.0f }),
        { PRM ("Rate", 20.0f, 20000.0f, 2000.0f, 0, 3.0f, "Hz") },
        &make<NoiseModule> });

    r.push_back ({ "random", "RANDOM", "Sources",
        INS ({ "Rate", PortKind::cv, 0.0f }, { "Trig", PortKind::trigger, 0.0f }),
        OUTS ({ "Smooth", PortKind::cv, 0.0f }, { "Step", PortKind::cv, 0.0f }),
        { PRM ("Rate", 0.01f, 20.0f, 0.7f, 0, 3.0f, "Hz"), PRM ("Smooth", 0.0f, 1.0f, 0.35f, 0, 0.0f, "") },
        &make<RandomModule> });

    r.push_back ({ "vco", "VCO", "Oscillators",
        INS ({ "Pitch", PortKind::cv, 0.0f }, { "FM", PortKind::cv, 0.0f },
             { "Sync", PortKind::trigger, 0.0f }),
        OUTS ({ "Sine", PortKind::audio, 0.0f }, { "Tri", PortKind::audio, 0.0f },
              { "Saw", PortKind::audio, 0.0f }, { "Sqr", PortKind::audio, 0.0f }),
        { PRM ("Tune", -24.0f, 24.0f, 0.0f, 49, 0.0f, "st"),
          PRM ("Fine", -50.0f, 50.0f, 0.0f, 0, 0.0f, "ct"),
          PRM ("Width", 0.02f, 0.98f, 0.5f, 0, 0.0f, ""),
          PRM ("FM", 0.0f, 2.0f, 0.4f, 0, 0.0f, "oct") },
        &make<VcoModule> });

    r.push_back ({ "wt", "WT OSC", "Oscillators",
        INS ({ "Pitch", PortKind::cv, 0.0f }, { "FM", PortKind::cv, 0.0f },
             { "Morph", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }, { "Sub", PortKind::audio, 0.0f }),
        { PRM ("Tune", -24.0f, 24.0f, 0.0f, 49, 0.0f, "st"),
          PRM ("Shape", 0.0f, 1.0f, 0.25f, 0, 0.0f, ""),
          PRM ("FM", 0.0f, 1.0f, 0.2f, 0, 0.0f, "oct") },
        &make<WtOscModule> });

    r.push_back ({ "fmop", "FM OP", "Oscillators",
        INS ({ "Pitch", PortKind::cv, 0.0f }, { "FM", PortKind::cv, 0.0f },
             { "Ratio", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }, { "Quad", PortKind::audio, 0.0f }),
        { PRM ("Tune", -24.0f, 24.0f, 0.0f, 49, 0.0f, "st"),
          PRM ("Depth", 0.0f, 4.0f, 1.0f, 0, 0.0f, ""),
          PRM ("Ratio", 0.0f, 4.0f, 1.0f, 0, 0.0f, "oct") },
        &make<FmOpModule> });

    r.push_back ({ "lfo", "LFO", "Modulation",
        INS ({ "Rate", PortKind::cv, 0.0f }, { "Reset", PortKind::trigger, 0.0f }),
        OUTS ({ "Sine", PortKind::cv, 0.0f }, { "Tri", PortKind::cv, 0.0f },
              { "Sqr", PortKind::cv, 0.0f }, { "S&H", PortKind::cv, 0.0f }),
        { PRM ("Rate", 0.01f, 20.0f, 0.5f, 0, 3.0f, "Hz"),
          PRM ("Phase", 0.0f, 1.0f, 0.0f, 0, 0.0f, "") },
        &make<LfoModule> });

    r.push_back ({ "env", "ENVELOPE", "Modulation",
        INS ({ "Gate", PortKind::gate, 0.0f }, { "Trig", PortKind::trigger, 0.0f },
             { "Time", PortKind::cv, 0.0f }),
        OUTS ({ "Env", PortKind::cv, 0.0f }, { "Inv", PortKind::cv, 0.0f }),
        { PRM ("Attack", 0.001f, 2.0f, 0.01f, 0, 3.0f, "s"),
          PRM ("Decay", 0.001f, 2.0f, 0.25f, 0, 3.0f, "s"),
          PRM ("Sustain", 0.0f, 1.0f, 0.5f, 0, 0.0f, ""),
          PRM ("Release", 0.001f, 3.0f, 0.4f, 0, 3.0f, "s") },
        &make<EnvelopeModule> });

    r.push_back ({ "clock", "CLOCK", "Sequencing",
        INS ({ "Sync", PortKind::trigger, 0.0f }, { "Rate", PortKind::cv, 0.0f }),
        OUTS ({ "Clk", PortKind::gate, 0.0f }, { "/2", PortKind::gate, 0.0f },
              { "/4", PortKind::gate, 0.0f }, { "/8", PortKind::gate, 0.0f }),
        { PRM ("Rate", 0.02f, 40.0f, 2.0f, 0, 3.0f, "Hz"),
          PRM ("Width", 0.01f, 0.5f, 0.25f, 0, 0.0f, ""),
          PRM ("Run", 0.0f, 1.0f, 1.0f, 2, 0.0f, "") },
        &make<ClockModule> });

    r.push_back ({ "seq8", "SEQ-8", "Sequencing",
        INS ({ "Clock", PortKind::trigger, 0.0f }, { "Reset", PortKind::trigger, 0.0f },
             { "Transpose", PortKind::cv, 0.0f }),
        OUTS ({ "CV", PortKind::cv, 0.0f }, { "Gate", PortKind::gate, 0.0f },
              { "EOC", PortKind::trigger, 0.0f }),
        { PRM ("S1", -12.0f, 12.0f, 0.0f, 25, 0.0f, "st"),
          PRM ("S2", -12.0f, 12.0f, 3.0f, 25, 0.0f, "st"),
          PRM ("S3", -12.0f, 12.0f, 7.0f, 25, 0.0f, "st"),
          PRM ("S4", -12.0f, 12.0f, 5.0f, 25, 0.0f, "st"),
          PRM ("S5", -12.0f, 12.0f, 0.0f, 25, 0.0f, "st"),
          PRM ("S6", -12.0f, 12.0f, 9.0f, 25, 0.0f, "st"),
          PRM ("S7", -12.0f, 12.0f, 2.0f, 25, 0.0f, "st"),
          PRM ("S8", -12.0f, 12.0f, 6.0f, 25, 0.0f, "st"),
          PRM ("Glide", 0.0f, 1.0f, 0.0f, 0, 0.0f, ""),
          PRM ("Gate", 0.01f, 0.95f, 0.5f, 0, 0.0f, "") },
        &make<Seq8Module> });

    r.push_back ({ "trigseq", "TRIG SEQ", "Sequencing",
        INS ({ "Clock", PortKind::trigger, 0.0f }, { "Reset", PortKind::trigger, 0.0f }),
        OUTS ({ "1", PortKind::gate, 0.0f }, { "2", PortKind::gate, 0.0f },
              { "3", PortKind::gate, 0.0f }, { "4", PortKind::gate, 0.0f },
              { "5", PortKind::gate, 0.0f }, { "6", PortKind::gate, 0.0f },
              { "7", PortKind::gate, 0.0f }, { "8", PortKind::gate, 0.0f }),
        { PRM ("L1", 0.0f, 1.0f, 1.0f, 2, 0.0f, ""),
          PRM ("L2", 0.0f, 1.0f, 1.0f, 2, 0.0f, ""),
          PRM ("L3", 0.0f, 1.0f, 1.0f, 2, 0.0f, ""),
          PRM ("L4", 0.0f, 1.0f, 0.0f, 2, 0.0f, ""),
          PRM ("L5", 0.0f, 1.0f, 1.0f, 2, 0.0f, ""),
          PRM ("L6", 0.0f, 1.0f, 0.0f, 2, 0.0f, ""),
          PRM ("L7", 0.0f, 1.0f, 1.0f, 2, 0.0f, ""),
          PRM ("L8", 0.0f, 1.0f, 0.0f, 2, 0.0f, ""),
          PRM ("Gate", 0.001f, 1.0f, 0.15f, 0, 0.0f, "s") },
        &make<TrigSeqModule> });

    r.push_back ({ "sh", "S&H", "Sources",
        INS ({ "In", PortKind::cv, 0.0f }, { "Trig", PortKind::trigger, 0.0f }),
        OUTS ({ "Out", PortKind::cv, 0.0f }),
        { PRM ("Slew", 0.0f, 1.0f, 0.0f, 0, 0.0f, "") },
        &make<SampleHoldModule> });

    r.push_back ({ "quant", "QUANTIZER", "Modulation",
        INS ({ "CV", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::cv, 0.0f }, { "Trig", PortKind::trigger, 0.0f }),
        { PRM ("Grid", 1.0f, 24.0f, 12.0f, 24, 0.0f, "/oct") },
        &make<QuantizerModule> });

    r.push_back ({ "slew", "SLEW", "Modulation",
        INS ({ "CV", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::cv, 0.0f }),
        { PRM ("Rise", 0.001f, 2.0f, 0.05f, 0, 3.0f, "s"),
          PRM ("Fall", 0.001f, 2.0f, 0.05f, 0, 3.0f, "s") },
        &make<SlewModule> });

    r.push_back ({ "atten", "ATTEN", "Modulation",
        INS ({ "CV", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::cv, 0.0f }),
        { PRM ("Amount", -1.0f, 1.0f, 1.0f, 0, 0.0f, "") },
        &make<AttenModule> });

    r.push_back ({ "offset", "OFFSET", "Modulation",
        INS ({ "A", PortKind::cv, 0.0f }, { "B", PortKind::cv, 0.0f }, { "C", PortKind::cv, 0.0f }),
        OUTS ({ "Sum", PortKind::cv, 0.0f }),
        { PRM ("A", -1.0f, 1.0f, 1.0f, 0, 0.0f, ""),
          PRM ("B", -1.0f, 1.0f, 1.0f, 0, 0.0f, ""),
          PRM ("C", -1.0f, 1.0f, 1.0f, 0, 0.0f, "") },
        &make<OffsetModule> });

    r.push_back ({ "comp", "COMPARATOR", "Modulation",
        INS ({ "A", PortKind::cv, 0.0f }, { "B", PortKind::cv, 0.0f }),
        OUTS ({ "Gate", PortKind::gate, 0.0f }, { "Inv", PortKind::gate, 0.0f }),
        { PRM ("Thresh", -1.0f, 1.0f, 0.0f, 0, 0.0f, ""),
          PRM ("Hyst", 0.0f, 0.2f, 0.02f, 0, 0.0f, "") },
        &make<ComparatorModule> });

    r.push_back ({ "logic", "LOGIC", "Utilities",
        INS ({ "A", PortKind::gate, 0.0f }, { "B", PortKind::gate, 0.0f }),
        OUTS ({ "AND", PortKind::gate, 0.0f }, { "OR", PortKind::gate, 0.0f },
              { "XOR", PortKind::gate, 0.0f }, { "NOT", PortKind::gate, 0.0f }),
        {},
        &make<LogicModule> });

    r.push_back ({ "mult", "MULT", "Utilities",
        INS ({ "In", PortKind::cv, 0.0f }),
        OUTS ({ "1", PortKind::cv, 0.0f }, { "2", PortKind::cv, 0.0f },
              { "3", PortKind::cv, 0.0f }, { "4", PortKind::cv, 0.0f }),
        {},
        &make<MultModule> });

    r.push_back ({ "mixer", "MIXER", "Utilities",
        INS ({ "1", PortKind::audio, 0.0f }, { "2", PortKind::audio, 0.0f },
             { "3", PortKind::audio, 0.0f }, { "4", PortKind::audio, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("G1", -1.0f, 1.0f, 0.5f, 0, 0.0f, ""),
          PRM ("G2", -1.0f, 1.0f, 0.5f, 0, 0.0f, ""),
          PRM ("G3", -1.0f, 1.0f, 0.5f, 0, 0.0f, ""),
          PRM ("G4", -1.0f, 1.0f, 0.5f, 0, 0.0f, "") },
        &make<MixerModule> });

    r.push_back ({ "vca", "VCA", "Utilities",
        INS ({ "In", PortKind::audio, 0.0f }, { "CV", PortKind::cv, 1.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("Level", 0.0f, 1.0f, 1.0f, 0, 0.0f, ""),
          PRM ("Shape", 0.0f, 1.0f, 0.0f, 0, 0.0f, "") },
        &make<VcaModule> });

    r.push_back ({ "svf", "SVF", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Cutoff", PortKind::cv, 0.0f },
             { "Res", PortKind::cv, 0.0f }),
        OUTS ({ "LP", PortKind::audio, 0.0f }, { "BP", PortKind::audio, 0.0f },
              { "HP", PortKind::audio, 0.0f }, { "Notch", PortKind::audio, 0.0f }),
        { PRM ("Cutoff", 20.0f, 18000.0f, 800.0f, 0, 3.0f, "Hz"),
          PRM ("Res", 0.0f, 1.0f, 0.25f, 0, 0.0f, "") },
        &make<SvfModule> });

    r.push_back ({ "ladder", "LADDER", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Cutoff", PortKind::cv, 0.0f },
             { "Res", PortKind::cv, 0.0f }),
        OUTS ({ "LP", PortKind::audio, 0.0f }, { "HP", PortKind::audio, 0.0f }),
        { PRM ("Cutoff", 20.0f, 18000.0f, 600.0f, 0, 3.0f, "Hz"),
          PRM ("Res", 0.0f, 1.0f, 0.2f, 0, 0.0f, ""),
          PRM ("Drive", 0.0f, 1.0f, 0.2f, 0, 0.0f, "") },
        &make<LadderModule> });

    r.push_back ({ "fold", "WAVEFOLDER", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Fold", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("Fold", 0.0f, 1.0f, 0.2f, 0, 0.0f, ""),
          PRM ("Bias", -0.5f, 0.5f, 0.0f, 0, 0.0f, "") },
        &make<WaveFolderModule> });

    r.push_back ({ "bits", "DECIMATOR", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Rate", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("Rate", 20.0f, 48000.0f, 8000.0f, 0, 3.0f, "Hz"),
          PRM ("Bits", 1.0f, 16.0f, 8.0f, 16, 0.0f, "bit") },
        &make<DecimatorModule> });

    r.push_back ({ "ring", "RING MOD", "Filters",
        INS ({ "A", PortKind::audio, 0.0f }, { "B", PortKind::audio, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("Depth", 0.0f, 1.0f, 1.0f, 0, 0.0f, "") },
        &make<RingModModule> });

    r.push_back ({ "delay", "DELAY", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Time", PortKind::cv, 0.0f },
             { "FB", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }, { "Tap", PortKind::audio, 0.0f }),
        { PRM ("Time", 0.001f, 2.0f, 0.2f, 0, 3.0f, "s"),
          PRM ("Feedback", 0.0f, 1.0f, 0.35f, 0, 0.0f, ""),
          PRM ("Mix", 0.0f, 1.0f, 0.5f, 0, 0.0f, "") },
        &make<DelayModule> });

    r.push_back ({ "reverb", "REVERB", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Decay", PortKind::cv, 0.0f }),
        OUTS ({ "L", PortKind::audio, 0.0f }, { "R", PortKind::audio, 0.0f }),
        { PRM ("Size", 0.3f, 2.0f, 1.0f, 0, 0.0f, "x"),
          PRM ("Decay", 0.0f, 1.0f, 0.6f, 0, 0.0f, ""),
          PRM ("Damp", 0.0f, 1.0f, 0.4f, 0, 0.0f, ""),
          PRM ("Mix", 0.0f, 1.0f, 0.5f, 0, 0.0f, "") },
        &make<ReverbModule> });

    r.push_back ({ "drive", "DRIVE", "Filters",
        INS ({ "In", PortKind::audio, 0.0f }, { "Drive", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("Drive", 0.0f, 1.0f, 0.3f, 0, 0.0f, ""),
          PRM ("Tone", 0.0f, 1.0f, 0.5f, 0, 0.0f, "") },
        &make<DriveModule> });

    r.push_back ({ "xfade", "XFADE", "Utilities",
        INS ({ "A", PortKind::audio, 0.0f }, { "B", PortKind::audio, 0.0f },
             { "XF", PortKind::cv, 0.0f }),
        OUTS ({ "Out", PortKind::audio, 0.0f }),
        { PRM ("Fade", 0.0f, 1.0f, 0.5f, 0, 0.0f, "") },
        &make<XFadeModule> });

    r.push_back ({ "scope", "SCOPE", "Utilities",
        INS ({ "In", PortKind::audio, 0.0f }),
        OUTS ({ "Thru", PortKind::audio, 0.0f }),
        {},
        &make<ScopeModule> });

    r.push_back ({ "out", "OUTPUT", "Output",
        INS ({ "L", PortKind::audio, 0.0f }, { "R", PortKind::audio, 0.0f }),
        OUTS(),
        { PRM ("Master", 0.0f, 1.0f, 0.8f, 0, 0.0f, "") },
        &make<OutputModule> });

    return r;
}

} // anonymous namespace

const std::vector<ModuleDesc>& Registry::modules()
{
    static const std::vector<ModuleDesc> table = buildRegistry();
    return table;
}

const ModuleDesc* Registry::find (const juce::String& id)
{
    for (auto& m : modules())
        if (id == m.id)
            return &m;
    return nullptr;
}

int Registry::totalJackCount()
{
    int n = 0;
    for (auto& m : modules())
        n += (int) (m.ins.size() + m.outs.size());
    return n;
}

juce::StringArray Registry::categories()
{
    juce::StringArray cats;
    for (auto& m : modules())
        if (! cats.contains (m.category))
            cats.add (m.category);
    return cats;
}

} // namespace loom
