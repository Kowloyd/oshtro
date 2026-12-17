// =============================================================================
//  OSHTRO — RingModulator.h
//
//  CS-80 style ring modulator acting on the two layer busses.
//
//   carrier  c(t) = (1 - amount) + amount * sin(2 pi f t)
//              amount = 0  -> no modulation, 0.5 -> AM, 1 -> true ring mod
//   envelope e(t): rises over ATTACK after the first key of a phrase,
//              then falls over DECAY (DECAY at maximum = HOLD).
//   balance  -1 = upper layer only, 0 = both, +1 = lower layer only
//   mix      dry/wet
// =============================================================================
#pragma once

#include "../Utilities/DspMath.h"

namespace oshtro::dsp
{

class RingModulator
{
public:
    struct Settings
    {
        float amount = 1.0f, frequency = 30.0f, balance = 0.0f, mix = 0.0f;
        float attack = 0.0f, decay = 10.0f;
        bool decayHolds = true;
    };

    void prepare (float newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        reset();
        mixSmooth.prepare (sampleRate, 0.02f);
        amountSmooth.prepare (sampleRate, 0.02f);
    }

    void reset() noexcept { phase = 0.0f; env = 1.0f; envStage = EnvStage::Hold; mixSmooth.reset (0.0f); amountSmooth.reset (0.0f); }

    void setSettings (const Settings& s) noexcept
    {
        settings = s;
        mixSmooth.setTarget (s.mix);
        amountSmooth.setTarget (s.amount);
    }

    /** Called when the first key of a phrase is pressed (no other keys held). */
    void trigger() noexcept
    {
        if (settings.attack > 0.0005f) { env = 0.0f; envStage = EnvStage::Attack; }
        else { env = 1.0f; envStage = settings.decayHolds ? EnvStage::Hold : EnvStage::Decay; }
    }

    /** Process both layer busses in place (stereo each). */
    void process (float* upL, float* upR, float* loL, float* loR, int numSamples) noexcept
    {
        const float inc = settings.frequency / sampleRate;
        const float wU = clamp01 (1.0f - settings.balance);
        const float wL = clamp01 (1.0f + settings.balance);
        const float attackStep = settings.attack > 0.0005f ? 1.0f / (settings.attack * sampleRate) : 1.0f;
        const float decayStep  = 1.0f / (std::max (0.01f, settings.decay) * sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            // ---- envelope
            switch (envStage)
            {
                case EnvStage::Attack:
                    env += attackStep;
                    if (env >= 1.0f) { env = 1.0f; envStage = settings.decayHolds ? EnvStage::Hold : EnvStage::Decay; }
                    break;
                case EnvStage::Decay:
                    env -= decayStep;
                    if (env <= 0.0f) { env = 0.0f; envStage = EnvStage::Done; }
                    break;
                case EnvStage::Hold:
                    if (! settings.decayHolds) envStage = EnvStage::Decay;
                    break;
                case EnvStage::Done: break;
            }

            const float mix = mixSmooth.next();
            const float amount = amountSmooth.next() * env;
            const float carrier = (1.0f - amount) + amount * fastSin01 (phase);
            phase += inc;
            if (phase >= 1.0f) phase -= 1.0f;

            const float mU = mix * wU, mL = mix * wL;
            const float gU = 1.0f - mU + mU * carrier;
            const float gL = 1.0f - mL + mL * carrier;
            upL[i] *= gU; upR[i] *= gU;
            loL[i] *= gL; loR[i] *= gL;
        }
    }

    float getEnvelope() const noexcept { return env; }

private:
    enum class EnvStage { Attack, Hold, Decay, Done };

    Settings settings;
    float sampleRate = 48000.0f, phase = 0.0f, env = 1.0f;
    EnvStage envStage = EnvStage::Hold;
    OnePoleSmoother mixSmooth, amountSmooth;
};

} // namespace oshtro::dsp
