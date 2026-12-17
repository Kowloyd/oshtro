// =============================================================================
//  OSHTRO — ChorusTremolo.h
//
//  Stereo output effect after the layer mixer (CS-80 [15] Tremolo/Chorus).
//   CHORUS  : two BBD-flavoured modulated delay lines (quadrature LFOs,
//             darkened by a one-pole low-pass like a bucket-brigade chip).
//   TREMOLO : stereo amplitude modulation in anti-phase (rotating feel).
//  Delay memory is allocated in prepare(), never in process().
// =============================================================================
#pragma once

#include "../Utilities/DspMath.h"
#include <vector>

namespace oshtro::dsp
{

class ChorusTremolo
{
public:
    enum class Mode { Off = 0, Chorus = 1, Tremolo = 2 };

    void prepare (float newSampleRate)
    {
        sampleRate = newSampleRate;
        const int size = static_cast<int> (std::ceil (sampleRate * 0.05f)) + 4;   // 50 ms max
        lineL.assign ((size_t) size, 0.0f);
        lineR.assign ((size_t) size, 0.0f);
        writePos = 0;
        wetSmooth.prepare (sampleRate, 0.03f);
        depthSmooth.prepare (sampleRate, 0.03f);
        reset();
    }

    void reset() noexcept
    {
        std::fill (lineL.begin(), lineL.end(), 0.0f);
        std::fill (lineR.begin(), lineR.end(), 0.0f);
        phase = 0.0f; lpL = lpR = 0.0f;
        wetSmooth.reset (mode == Mode::Off ? 0.0f : 1.0f);
    }

    void setParameters (Mode m, float rateHz, float depth01) noexcept
    {
        mode = m;
        inc = rateHz / sampleRate;
        depthSmooth.setTarget (clamp01 (depth01));
        wetSmooth.setTarget (m == Mode::Off ? 0.0f : 1.0f);
    }

    void process (float* left, float* right, int numSamples) noexcept
    {
        if (lineL.empty()) return;
        const int size = static_cast<int> (lineL.size());
        const float lpCoeff = 1.0f - std::exp (-kTwoPi * 9000.0f / sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            const float wet = wetSmooth.next();
            const float depth = depthSmooth.next();
            const float inL = left[i], inR = right[i];

            lineL[(size_t) writePos] = inL;
            lineR[(size_t) writePos] = inR;

            const float lfoA = fastSin01 (phase);
            float p2 = phase + 0.25f; if (p2 >= 1.0f) p2 -= 1.0f;
            const float lfoB = fastSin01 (p2);
            phase += inc; if (phase >= 1.0f) phase -= 1.0f;

            float outL = inL, outR = inR;

            if (wet > 1.0e-4f)
            {
                if (mode == Mode::Tremolo || (mode == Mode::Off && lastActive == Mode::Tremolo))
                {
                    const float d = 0.5f * depth;
                    const float gL = 1.0f - d + d * lfoA;
                    const float gR = 1.0f - d - d * lfoA;
                    outL = inL + wet * (inL * gL - inL);
                    outR = inR + wet * (inR * gR - inR);
                    lastActive = Mode::Tremolo;
                }
                else
                {
                    const float base = 0.007f * sampleRate, swing = (0.0005f + 0.0045f * depth) * sampleRate;
                    const float dL = base + swing * lfoA;
                    const float dR = base + swing * lfoB;
                    float wL = readInterpolated (lineL, size, dL);
                    float wR = readInterpolated (lineR, size, dR);
                    lpL += (wL - lpL) * lpCoeff;  wL = lpL;
                    lpR += (wR - lpR) * lpCoeff;  wR = lpR;
                    // equal-ish loudness dry/wet, cross-fed for width
                    outL = inL + wet * (0.7f * (wL * 0.85f + wR * 0.15f) - 0.15f * inL);
                    outR = inR + wet * (0.7f * (wR * 0.85f + wL * 0.15f) - 0.15f * inR);
                    lastActive = Mode::Chorus;
                }
            }

            left[i] = outL;
            right[i] = outR;
            if (++writePos >= size) writePos = 0;
        }
    }

private:
    inline float readInterpolated (const std::vector<float>& line, int size, float delaySamples) const noexcept
    {
        float rp = static_cast<float> (writePos) - delaySamples;
        while (rp < 0.0f) rp += static_cast<float> (size);
        const int i0 = static_cast<int> (rp);
        const float frac = rp - static_cast<float> (i0);
        const int i1 = (i0 + 1) % size;
        return line[(size_t) i0] + frac * (line[(size_t) i1] - line[(size_t) i0]);
    }

    std::vector<float> lineL, lineR;
    int writePos = 0;
    float sampleRate = 48000.0f, phase = 0.0f, inc = 0.0f, lpL = 0.0f, lpR = 0.0f;
    Mode mode = Mode::Off, lastActive = Mode::Off;
    OnePoleSmoother wetSmooth, depthSmooth;
};

} // namespace oshtro::dsp
