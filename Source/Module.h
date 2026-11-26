#pragma once

#include <atomic>
#include <cmath>
#include "Patch.h"

namespace loom
{

// ---------------------------------------------------------------------------
// Per-sample context handed to every module.
// ---------------------------------------------------------------------------
struct ProcessContext
{
    float* outL = nullptr;
    float* outR = nullptr;
    int    index = 0;             // sample index inside the current block
    double sampleRate = 48000.0;

    float midiPitch = 0.0f;       // volts per octave, C3 = 0
    float midiGate = 0.0f;
    float midiVelocity = 0.0f;
    float midiTrig = 0.0f;

    const bool* inputsConnected = nullptr;  // one flag per input jack
    std::atomic<float>* level = nullptr;    // this instance's meter slot
};

// ---------------------------------------------------------------------------
// Base class. Every module runs at sample rate, reads `p[]` (smoothed params)
// and `in[]`, writes `out[]`.
// ---------------------------------------------------------------------------
class Module
{
public:
    virtual ~Module() = default;

    virtual void prepare (double newSampleRate) { sr = newSampleRate; }
    virtual void reset() {}
    virtual void process (const float* in, float* out, ProcessContext& ctx) = 0;

    float p[kMaxParams] {};
    double sr = 48000.0;
};

// ---------------------------------------------------------------------------
// Small DSP helpers shared by the module implementations.
// ---------------------------------------------------------------------------
namespace dsp
{
inline float clamp (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clamp01 (float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline bool  risingEdge (float now, float& last) { bool e = now > 0.5f && last <= 0.5f; last = now; return e; }

inline float polyBlep (float t, float dt)
{
    if (dt <= 0.0f) return 0.0f;
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

inline float tanhSat (float x) { return std::tanh (x); }
}

} // namespace loom
