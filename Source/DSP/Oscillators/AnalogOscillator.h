// =============================================================================
//  OSHTRO — AnalogOscillator.h
//
//  Band-limited "VCO + wave shape converter" of one layer voice, modelled on
//  the CS-80 channel: one master phase produces sawtooth, square, variable
//  pulse (PW/PWM), triangle and sine, plus a sub-octave square and white noise.
//
//  * Sawtooth / square / pulse / sub : PolyBLEP corrected discontinuities.
//  * Triangle                        : leaky integration of the band-limited
//                                      square (= integrated BLEP, i.e. BLAMP).
//  * Analog character                : per-voice static detune + slow random
//                                      pitch drift (AnalogDrift) + tiny
//                                      waveform asymmetry, all scaled by
//                                      the layer "Drift" parameter.
// =============================================================================
#pragma once

#include "../Utilities/DspMath.h"

namespace oshtro::dsp
{

/** Slow random pitch wander, returns an offset in cents. Runs at control rate. */
class AnalogDrift
{
public:
    void prepare (float controlRate, uint32_t seed) noexcept
    {
        rng.seed (seed);
        // ~0.3 Hz random walk (one-pole low-passed noise)
        coeff = std::exp (-kTwoPi * 0.3f / controlRate);
        staticOffset = rng.nextBipolar();        // fixed per-voice calibration error
        state = 0.0f;
    }

    /** amount 0..1 -> up to ±3 cents static + ±7 cents wander. */
    float next (float amount) noexcept
    {
        state = rng.nextBipolar() * (1.0f - coeff) * 24.0f + state * coeff;
        state = std::clamp (state, -1.0f, 1.0f);
        return amount * (staticOffset * 3.0f + state * 7.0f);
    }

private:
    Random rng;
    float coeff = 0.999f, state = 0.0f, staticOffset = 0.0f;
};

struct OscMix
{
    float saw = 1.0f, square = 0.0f, pulse = 0.0f, tri = 0.0f, sine = 0.0f, sub = 0.0f, noise = 0.0f;
};

class AnalogOscillator
{
public:
    void reset (float startPhase, uint32_t noiseSeed) noexcept
    {
        phase = startPhase - std::floor (startPhase);
        subPhase = phase * 0.5f;
        triState = 1.0f - 4.0f * std::abs (phase - 0.5f);   // start the integrator on the right trajectory
        noise.seed (noiseSeed);
        lastPw = 0.5f;
    }

    /**
     * Render one oversampled sample.
     * @param dt         phase increment (frequency / oversampled rate), < 0.5
     * @param pw         pulse width 0.02..0.98 (already includes PWM)
     * @param mix        wave levels
     * @param filtered   receives everything that goes through the HPF/LPF
     * @param sineOut    receives the sine (bypasses the filters, like the CS-80)
     */
    inline void process (float dt, float pw, const OscMix& mix, float& filtered, float& sineOut) noexcept
    {
        dt = std::clamp (dt, 1.0e-7f, 0.45f);
        pw = std::clamp (pw, 0.02f, 0.98f);

        float out = 0.0f;

        // ---- sawtooth (falling edge at wrap)
        if (mix.saw > 0.0f)
        {
            const float saw = 2.0f * phase - 1.0f - polyBlep (phase, dt);
            out += mix.saw * saw;
        }

        // ---- square (fixed 50 %) — also feeds the triangle integrator
        const bool needSquare = mix.square > 0.0f || mix.tri > 0.0f;
        if (needSquare)
        {
            float sq = phase < 0.5f ? 1.0f : -1.0f;
            sq += polyBlep (phase, dt);
            float p2 = phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
            sq -= polyBlep (p2, dt);
            out += mix.square * sq;

            if (mix.tri > 0.0f)
            {
                // leaky integrator: slope ±4 per period -> range ±1
                triState = triState * 0.9995f + 4.0f * dt * sq;
                out += mix.tri * std::clamp (triState, -1.2f, 1.2f);
            }
        }

        // ---- variable pulse
        if (mix.pulse > 0.0f)
        {
            float pu = phase < pw ? 1.0f : -1.0f;
            pu += polyBlep (phase, dt);
            float p2 = phase - pw + 1.0f; if (p2 >= 1.0f) p2 -= 1.0f;
            pu -= polyBlep (p2, dt);
            // remove the PW-dependent DC so PWM does not thump
            pu -= (2.0f * pw - 1.0f);
            out += mix.pulse * pu;
        }

        // ---- sub oscillator: square one octave down
        if (mix.sub > 0.0f)
        {
            const float sdt = dt * 0.5f;
            float s = subPhase < 0.5f ? 1.0f : -1.0f;
            s += polyBlep (subPhase, sdt);
            float p2 = subPhase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
            s -= polyBlep (p2, sdt);
            out += mix.sub * s;
        }

        // ---- white noise
        if (mix.noise > 0.0f)
            out += mix.noise * noise.nextBipolar();

        filtered = out;
        sineOut = mix.sine > 0.0f ? mix.sine * fastSin01 (phase) : 0.0f;

        // ---- advance
        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;
        subPhase += dt * 0.5f;
        if (subPhase >= 1.0f) subPhase -= 1.0f;
    }

    float getPhase() const noexcept { return phase; }

    /** 2-sample polynomial BLEP residual. t = phase position of the discontinuity. */
    static inline float polyBlep (float t, float dt) noexcept
    {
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

private:
    float phase = 0.0f, subPhase = 0.0f, triState = 0.0f, lastPw = 0.5f;
    Random noise;
};

} // namespace oshtro::dsp
