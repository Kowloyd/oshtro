// =============================================================================
//  OSHTRO — AnalogSVF.h
//
//  12 dB/oct zero-delay-feedback state-variable filter (topology-preserving
//  transform, Zavalishin) with analog-style saturation, used twice per layer
//  voice exactly like the CS-80 channel: HPF (with RES_H) -> LPF (with RES_L).
//
//  * TPT integration => cutoff and resonance can be modulated at audio rate
//    without zipper noise or instability.
//  * The band-pass state is soft-limited, which bounds self-oscillation at
//    maximum resonance and gives the warm "rounded" overdrive of the
//    original OTA-style filters. A tiny input drive stage adds level-
//    dependent colouration.
//  * Coefficients are computed by the caller at control rate and linearly
//    interpolated per sample (see setCoefficients / interpolation in voice).
// =============================================================================
#pragma once

#include "../Utilities/DspMath.h"

namespace oshtro::dsp
{

class AnalogSVF
{
public:
    enum class Mode { LowPass, HighPass };

    void reset() noexcept { s1 = s2 = 0.0f; }

    /** Pre-warped integrator gain g = tan(pi * fc / fs). fc is clamped for stability. */
    static float computeG (float cutoffHz, float sampleRate) noexcept
    {
        const float fc = std::clamp (cutoffHz, 8.0f, sampleRate * 0.45f);
        return std::tan (kPi * fc / sampleRate);
    }

    /** resonance 0..1 -> damping k (1.7 = no resonance, Q~0.6; 0.5 -> Q~1.5; 0.85 -> Q~7; 1.0 -> self-oscillation). */
    static float computeK (float resonance01) noexcept
    {
        const float r = clamp01 (resonance01);
        // perceptually even sweep, last few percent approach self-oscillation
        return 1.7f * std::pow (1.0f - r, 1.3f);
    }

    inline float process (float x, float g, float k, Mode mode) noexcept
    {
        // gentle input drive (the CS-80 filter is famously "creamy" when pushed)
        x = softClip (x * 0.7f) * (1.0f / 0.7f);

        const float h = 1.0f / (1.0f + g * (g + k));
        const float hp = (x - (k + g) * s1 - s2) * h;
        const float v1 = g * hp;
        float bp = v1 + s1;
        s1 = flushDenormal (bp + v1);
        // bound the resonant loop: saturation acts on the stored band-pass energy
        s1 = 3.0f * softClip (s1 * (1.0f / 3.0f));
        const float v2 = g * bp;
        const float lp = v2 + s2;
        s2 = flushDenormal (lp + v2);

        return mode == Mode::LowPass ? lp : hp;
    }

private:
    float s1 = 0.0f, s2 = 0.0f;
};

} // namespace oshtro::dsp
