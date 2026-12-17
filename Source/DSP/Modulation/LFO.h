// =============================================================================
//  OSHTRO — LFO.h
//  Global modulation oscillator (the CS-80 "Sub Oscillator") and a simple
//  sine oscillator used for per-layer PWM.
// =============================================================================
#pragma once

#include "../Utilities/DspMath.h"

namespace oshtro::dsp
{

class LFO
{
public:
    enum class Wave { Sine = 0, Triangle, SawUp, SawDown, Square, SampleHold };

    void prepare (float newSampleRate) noexcept { sampleRate = newSampleRate; reset(); }
    void reset() noexcept { phase = 0.0f; held = 0.0f; smoothedOut = 0.0f; rng.seed (0x1234567u); }
    void resetPhase() noexcept { phase = 0.0f; held = rng.nextBipolar(); }

    void setRate (float hz) noexcept { inc = std::max (0.0f, hz) / sampleRate; }
    void setWave (Wave w) noexcept { wave = w; }

    /** Advance one sample, returns bipolar -1..1. */
    inline float next() noexcept
    {
        float out = 0.0f;
        switch (wave)
        {
            case Wave::Sine:       out = fastSin01 (phase); break;
            case Wave::Triangle:   out = 1.0f - 4.0f * std::abs (phase - 0.5f); break;
            case Wave::SawUp:      out = 2.0f * phase - 1.0f; break;
            case Wave::SawDown:    out = 1.0f - 2.0f * phase; break;
            case Wave::Square:     out = phase < 0.5f ? 1.0f : -1.0f; break;
            case Wave::SampleHold: out = held; break;
        }
        phase += inc;
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            held = rng.nextBipolar();
        }
        // de-click discontinuous waves (~1.5 ms slew), keeps modulation click-free
        smoothedOut += (out - smoothedOut) * slew();
        return smoothedOut;
    }

    float getPhase() const noexcept { return phase; }

private:
    float slew() const noexcept { return wave == Wave::Sine || wave == Wave::Triangle ? 1.0f : 0.015f * (48000.0f / sampleRate); }

    float sampleRate = 48000.0f, phase = 0.0f, inc = 0.0f, held = 0.0f, smoothedOut = 0.0f;
    Wave wave = Wave::Sine;
    Random rng;
};

/** Free-running sine used for pulse-width modulation (one per layer, CS-80 "PWM speed"). */
class SineLFO
{
public:
    void prepare (float newSampleRate, float startPhase = 0.0f) noexcept { sampleRate = newSampleRate; phase = startPhase; }
    void setRate (float hz) noexcept { inc = hz / sampleRate; }
    inline float next() noexcept
    {
        const float out = fastSin01 (phase);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return out;
    }
private:
    float sampleRate = 48000.0f, phase = 0.0f, inc = 0.0f;
};

} // namespace oshtro::dsp
