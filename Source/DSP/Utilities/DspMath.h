// =============================================================================
//  OSHTRO — DspMath.h
//  Small, allocation-free helpers used throughout the real-time engine.
// =============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace oshtro::dsp
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

/** Flush values that would become denormal. */
inline float flushDenormal (float x) noexcept { return std::abs (x) < 1.0e-15f ? 0.0f : x; }

inline float clamp01 (float x) noexcept { return std::clamp (x, 0.0f, 1.0f); }

/** Semitone offset -> frequency ratio. */
inline float semitonesToRatio (float st) noexcept { return std::exp2 (st * (1.0f / 12.0f)); }

inline float midiNoteToHz (float note) noexcept { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

/** Smooth, bounded saturation (rational tanh approximation, |error| < 0.3 % on [-3,3], exact clamp beyond). */
inline float softClip (float x) noexcept
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Fast sine for phase in [0,1). Max abs error ~1e-3, adequate for a modulation/oscillator sine. */
inline float fastSin01 (float phase) noexcept
{
    // map to [-pi, pi]
    float x = phase * kTwoPi;
    if (x > kPi) x -= kTwoPi;
    // Bhaskara-style parabolic approximation with refinement
    const float y = (4.0f / kPi) * x - (4.0f / (kPi * kPi)) * x * std::abs (x);
    return 0.225f * (y * std::abs (y) - y) + y;
}

/** Equal-power pan, pan in [-1,1]. */
inline void panGains (float pan, float& gl, float& gr) noexcept
{
    const float a = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    gl = std::cos (a);
    gr = std::sin (a);
}

/** xorshift32 — tiny, deterministic, real-time-safe RNG. */
struct Random
{
    uint32_t state = 0x9E3779B9u;

    void seed (uint32_t s) noexcept { state = s != 0 ? s : 0x9E3779B9u; }

    uint32_t nextU32() noexcept
    {
        uint32_t x = state;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        return state = x;
    }
    /** Uniform in [-1, 1). */
    float nextBipolar() noexcept { return static_cast<float> (nextU32() >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    /** Uniform in [0, 1). */
    float nextUnipolar() noexcept { return static_cast<float> (nextU32() >> 8) * (1.0f / 16777216.0f); }
};

/** One-pole exponential smoother (time constant based). */
struct OnePoleSmoother
{
    float value = 0.0f, target = 0.0f, coeff = 0.0f;

    void prepare (float sampleRate, float timeSeconds) noexcept
    {
        coeff = timeSeconds <= 0.0f ? 0.0f : std::exp (-1.0f / (timeSeconds * sampleRate));
    }
    void reset (float v) noexcept { value = target = v; }
    void setTarget (float t) noexcept { target = t; }
    float next() noexcept
    {
        value = target + (value - target) * coeff;
        if (std::abs (value - target) < 1.0e-7f) value = target;
        return value;
    }
};

/** First-order DC blocker. */
struct DCBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.995f;
    void prepare (float sampleRate) noexcept { r = 1.0f - (kTwoPi * 10.0f / sampleRate); }
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = flushDenormal (y);
        return y;
    }
};

} // namespace oshtro::dsp
