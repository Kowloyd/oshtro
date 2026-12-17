// =============================================================================
//  OSHTRO — Decimator.h
//  Half-band FIR decimators for the per-voice oversampled signal path.
//
//  Oscillators and the non-linear filters run at 1x, 2x or 4x the host rate
//  (Quality parameter). Every voice owns its own decimator chain, so the
//  saturating filters never alias back into the audio band.
//  No allocation: coefficients and delay lines are fixed-size arrays.
// =============================================================================
#pragma once

#include "DspMath.h"
#include <array>

namespace oshtro::dsp
{
/** Shared, immutable half-band coefficients (windowed-sinc, Blackman-Harris, 47 taps). */
struct HalfBandKernel
{
    static constexpr int kTaps = 47;            // odd, (kTaps-1)/2 = 23 = odd -> true half-band
    static constexpr int kCentre = kTaps / 2;
    std::array<float, kTaps> h {};

    HalfBandKernel() noexcept
    {
        double sum = 0.0;
        for (int i = 0; i < kTaps; ++i)
        {
            const int k = i - kCentre;
            double v;
            if (k == 0) v = 0.5;
            else if ((k & 1) == 0) v = 0.0;
            else v = std::sin (0.5 * 3.14159265358979323846 * k) / (3.14159265358979323846 * k);
            const double n = static_cast<double> (i) / (kTaps - 1);
            const double w = 0.35875 - 0.48829 * std::cos (2.0 * 3.14159265358979323846 * n)
                           + 0.14128 * std::cos (4.0 * 3.14159265358979323846 * n)
                           - 0.01168 * std::cos (6.0 * 3.14159265358979323846 * n);
            h[(size_t) i] = static_cast<float> (v * w);
            sum += v * w;
        }
        for (auto& c : h) c = static_cast<float> (c / sum);   // unity DC gain
    }

    static const HalfBandKernel& get() noexcept
    {
        static const HalfBandKernel kernel;
        return kernel;
    }
};

/** 2:1 decimator. Feed two input samples, get one output sample. */
class Decimator2x
{
public:
    void reset() noexcept { buffer.fill (0.0f); pos = 0; }

    float process (float x0, float x1) noexcept
    {
        push (x0);
        push (x1);
        const auto& k = HalfBandKernel::get().h;
        // buffer[pos .. pos+kTaps-1] holds the newest kTaps samples, oldest first.
        const float* s = buffer.data() + pos;
        float acc = k[HalfBandKernel::kCentre] * s[HalfBandKernel::kCentre];
        // kCentre is odd, so the non-zero taps (odd distance from the centre) sit at even indices
        for (int i = 0; i < HalfBandKernel::kTaps; i += 2)
            acc += k[(size_t) i] * s[i];
        return flushDenormal (acc);
    }

private:
    void push (float x) noexcept
    {
        // Double-written ring buffer => contiguous read window without wrap handling.
        pos = (pos == 0 ? HalfBandKernel::kTaps : pos) - 1;
        buffer[(size_t) pos] = x;
        buffer[(size_t) pos + HalfBandKernel::kTaps] = x;
    }

    std::array<float, HalfBandKernel::kTaps * 2> buffer {};
    int pos = 0;
};

/** Variable-factor decimator (1x, 2x, 4x) built from cascaded half-band stages. */
class Decimator
{
public:
    static constexpr int kMaxFactor = 4;

    void setFactor (int newFactor) noexcept
    {
        factor = newFactor >= 4 ? 4 : (newFactor >= 2 ? 2 : 1);
        reset();
    }
    int getFactor() const noexcept { return factor; }

    void reset() noexcept { stage1.reset(); stage2.reset(); }

    /** in: `factor` consecutive oversampled samples. */
    float process (const float* in) noexcept
    {
        if (factor == 1) return in[0];
        if (factor == 2) return stage2.process (in[0], in[1]);
        const float a = stage1.process (in[0], in[1]);
        const float b = stage1.process (in[2], in[3]);
        return stage2.process (a, b);
    }

private:
    int factor = 1;
    Decimator2x stage1, stage2;   // 4x -> 2x, 2x -> 1x
};

} // namespace oshtro::dsp
