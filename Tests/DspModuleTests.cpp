// =============================================================================
//  OSHTRO — DspModuleTests.cpp
//  Unit tests of the individual DSP building blocks.
// =============================================================================
#include "DSP/Envelopes/Envelope.h"
#include "DSP/Filters/AnalogSVF.h"
#include "DSP/Modulation/ChorusTremolo.h"
#include "DSP/Modulation/LFO.h"
#include "DSP/Modulation/RingModulator.h"
#include "DSP/Oscillators/AnalogOscillator.h"
#include "DSP/Utilities/Decimator.h"
#include "TestUtilities.h"

#include <cmath>

using namespace oshtro;
using namespace oshtro::dsp;
using namespace oshtro::test;

namespace
{
constexpr double kTau = 6.283185307179586;

std::vector<float> sine (double freq, double sr, size_t n, double amp = 1.0)
{
    std::vector<float> v (n);
    for (size_t i = 0; i < n; ++i) v[i] = static_cast<float> (amp * std::sin (kTau * freq * static_cast<double> (i) / sr));
    return v;
}

std::vector<float> renderOsc (OscMix mix, double freq, double sr, size_t n, float pw = 0.5f)
{
    AnalogOscillator osc;
    osc.reset (0.0f, 1234u);
    std::vector<float> out (n);
    const float dt = static_cast<float> (freq / sr);
    for (size_t i = 0; i < n; ++i)
    {
        float f, s;
        osc.process (dt, pw, mix, f, s);
        out[i] = f + s;
    }
    return out;
}

/** Fraction of energy that is NOT at a harmonic of f0 (i.e. aliasing), DFT based. */
double aliasRatio (const std::vector<float>& x, double f0, double sr)
{
    double harmonic = 0.0, total = 0.0;
    const double nyquist = sr * 0.5;
    for (double f = 20.0; f < nyquist; f += 10.0)
    {
        const double m = toneMagnitude (x, f, sr, 0, 32768);
        const double e = m * m;
        total += e;
        const double k = std::round (f / f0);
        if (k >= 1.0 && std::abs (f - k * f0) < 30.0) harmonic += e;
    }
    return (total - harmonic) / total;
}
} // namespace

TEST_CASE ("Oscillators", "Every waveform produces the correct fundamental")
{
    const double sr = 96000.0, f0 = 220.0;
    struct W { const char* name; OscMix mix; };
    OscMix saw;    saw.saw = 1;
    OscMix sq;     sq.saw = 0; sq.square = 1;
    OscMix pulse;  pulse.saw = 0; pulse.pulse = 1;
    OscMix tri;    tri.saw = 0; tri.tri = 1;
    OscMix sn;     sn.saw = 0; sn.sine = 1;
    OscMix sub;    sub.saw = 0; sub.sub = 1;
    const W waves[] = { { "sawtooth", saw }, { "square", sq }, { "pulse 25%", pulse }, { "triangle", tri }, { "sine", sn },
                        { "sub (-1 oct)", sub } };
    for (const auto& w : waves)
    {
        const auto x = renderOsc (w.mix, f0, sr, 1 << 16, 0.25f);
        const double expected = std::string (w.name).find ("sub") != std::string::npos ? f0 * 0.5 : f0;
        const double f = estimateFrequency (x, sr, 50.0, 2000.0, 4096, 1 << 15);
        const double level = rms (x, 4096);
        CHECK (std::abs (f - expected) < 0.5 && level > 0.2 && level < 1.2 && allFinite (x),
               "%-13s fundamental %.2f Hz (expected %.1f), RMS %.3f", w.name, f, expected, level);
    }

    OscMix noise; noise.saw = 0; noise.noise = 1;
    const auto nx = renderOsc (noise, f0, sr, 1 << 15);
    const double hi = energyAbove (nx, 10000.0, sr);
    CHECK (rms (nx) > 0.4 && hi > 0.6, "noise: RMS %.3f, %.0f %% of energy above 10 kHz (white)", rms (nx), hi * 100.0);
}

TEST_CASE ("Oscillators", "Band-limited sawtooth: PolyBLEP aliasing vs naive sawtooth")
{
    const double sr = 48000.0, f0 = 3127.0;
    OscMix mix; mix.saw = 1;
    const auto blep = renderOsc (mix, f0, sr, 40000);
    std::vector<float> naive (40000);
    double ph = 0.0;
    for (auto& v : naive) { v = static_cast<float> (2.0 * ph - 1.0); ph += f0 / sr; if (ph >= 1.0) ph -= 1.0; }
    const double aBlep = aliasRatio (blep, f0, sr), aNaive = aliasRatio (naive, f0, sr);
    const double improvementDb = 10.0 * std::log10 (aNaive / aBlep);
    CHECK (improvementDb > 10.0, "alias energy: naive %.2f %%, PolyBLEP %.3f %% -> %.1f dB less aliasing",
           aNaive * 100.0, aBlep * 100.0, improvementDb);
}

TEST_CASE ("Oscillators", "Pulse width modulation keeps DC near zero")
{
    OscMix mix; mix.saw = 0; mix.pulse = 1;
    for (float pw : { 0.1f, 0.5f, 0.9f })
    {
        const auto x = renderOsc (mix, 200.0, 96000.0, 96000, pw);
        double mean = 0.0;
        for (float v : x) mean += v;
        mean /= static_cast<double> (x.size());
        CHECK (std::abs (mean) < 0.01, "pulse width %.0f %% -> DC offset %.4f", pw * 100.0f, mean);
    }
}

TEST_CASE ("Oversampling", "Half-band decimator: pass band flat, image band rejected")
{
    const double inRate = 96000.0;
    auto through = [&] (double freq)
    {
        Decimator d;
        d.setFactor (2);
        const auto x = sine (freq, inRate, 1 << 16);
        std::vector<float> y (x.size() / 2);
        for (size_t i = 0; i < y.size(); ++i) y[i] = d.process (&x[2 * i]);
        return toneMagnitude (y, freq, 48000.0, 2048, 16384);
    };
    const double pass = 20.0 * std::log10 (through (10000.0));
    // a 36 kHz tone at 96 kHz would alias to 12 kHz at 48 kHz:
    Decimator d; d.setFactor (2);
    const auto x = sine (36000.0, inRate, 1 << 16);
    std::vector<float> y (x.size() / 2);
    for (size_t i = 0; i < y.size(); ++i) y[i] = d.process (&x[2 * i]);
    const double image = 20.0 * std::log10 (toneMagnitude (y, 12000.0, 48000.0, 2048, 16384) + 1e-12);
    CHECK (std::abs (pass) < 0.1, "10 kHz pass-band gain %.3f dB", pass);
    CHECK (image < -70.0, "36 kHz (would alias to 12 kHz) rejected to %.1f dB", image);

    Decimator d4; d4.setFactor (4);
    const auto x4 = sine (150000.0, 192000.0, 1 << 17);   // aliases to 6 kHz at 48 kHz
    std::vector<float> y4 (x4.size() / 4);
    for (size_t i = 0; i < y4.size(); ++i) y4[i] = d4.process (&x4[4 * i]);
    const double image4 = 20.0 * std::log10 (toneMagnitude (y4, 6000.0, 48000.0, 2048, 16384) + 1e-12);
    CHECK (image4 < -70.0, "4x chain: 150 kHz component rejected to %.1f dB", image4);
}

TEST_CASE ("Filters", "12 dB/oct LPF and HPF responses, resonance peak")
{
    const float sr = 96000.0f;
    auto gainAt = [&] (AnalogSVF::Mode mode, float cutoff, float res, double freq)
    {
        AnalogSVF f;
        const float g = AnalogSVF::computeG (cutoff, sr), k = AnalogSVF::computeK (res);
        const auto x = sine (freq, sr, 1 << 15, 0.1);
        std::vector<float> y (x.size());
        for (size_t i = 0; i < x.size(); ++i) y[i] = f.process (x[i], g, k, mode) * 10.0f;
        return 20.0 * std::log10 (toneMagnitude (y, freq, sr, 8192, 16384));
    };
    const double lpPass = gainAt (AnalogSVF::Mode::LowPass, 1000.0f, 0.0f, 125.0);
    const double lpStop = gainAt (AnalogSVF::Mode::LowPass, 1000.0f, 0.0f, 8000.0);
    const double hpPass = gainAt (AnalogSVF::Mode::HighPass, 1000.0f, 0.0f, 8000.0);
    const double hpStop = gainAt (AnalogSVF::Mode::HighPass, 1000.0f, 0.0f, 125.0);
    const double peakRes = gainAt (AnalogSVF::Mode::LowPass, 1000.0f, 0.85f, 1000.0);
    CHECK (std::abs (lpPass) < 1.0, "LPF @1 kHz: 125 Hz passes at %.2f dB", lpPass);
    CHECK (lpStop < -30.0 && lpStop > -42.0, "LPF @1 kHz: 8 kHz (3 octaves) at %.1f dB (~ -36 dB for 12 dB/oct)", lpStop);
    CHECK (std::abs (hpPass) < 1.0, "HPF @1 kHz: 8 kHz passes at %.2f dB", hpPass);
    CHECK (hpStop < -30.0 && hpStop > -42.0, "HPF @1 kHz: 125 Hz at %.1f dB", hpStop);
    CHECK (peakRes > 12.0, "LPF resonance 0.85: gain at cutoff %.1f dB", peakRes);
}

TEST_CASE ("Filters", "Stability: maximum resonance, hot input, audio-rate cutoff modulation")
{
    const float sr = 48000.0f;
    AnalogSVF f;
    Random rng;
    double maxOut = 0.0;
    bool finite = true;
    for (int i = 0; i < 48000 * 4; ++i)
    {
        const float cutoff = 200.0f * std::exp2 (5.0f * (0.5f + 0.5f * std::sin (static_cast<float> (i) * 0.01f)));
        const float x = 4.0f * rng.nextBipolar();
        const float y = f.process (x, AnalogSVF::computeG (cutoff, sr), AnalogSVF::computeK (1.0f), AnalogSVF::Mode::LowPass);
        finite = finite && std::isfinite (y);
        maxOut = std::max (maxOut, static_cast<double> (std::abs (y)));
    }
    CHECK (finite && maxOut < 8.0, "4 s of +12 dB noise, res = 100 %%, cutoff swept at 76 Hz: finite, peak %.2f", maxOut);

    // self-oscillation decays to silence without input (no denormal hang)
    AnalogSVF f2;
    for (int i = 0; i < 100; ++i) f2.process (1.0f, AnalogSVF::computeG (1000.0f, sr), AnalogSVF::computeK (0.5f), AnalogSVF::Mode::LowPass);
    float last = 1.0f;
    for (int i = 0; i < 48000 * 2; ++i) last = f2.process (0.0f, AnalogSVF::computeG (1000.0f, sr), AnalogSVF::computeK (0.5f), AnalogSVF::Mode::LowPass);
    CHECK (last == 0.0f, "ring-down after 2 s of silence: %.3g (denormals flushed to exact zero)", static_cast<double> (last));
}

TEST_CASE ("Envelopes", "AEG timing is exact and sample-rate independent")
{
    for (float sr : { 44100.0f, 96000.0f })
    {
        Envelope e;
        e.prepare (sr, false);
        EnvelopeSettings s; s.attack = 0.1f; s.decay = 0.2f; s.sustain = 0.5f; s.release = 0.3f;
        e.setSettings (s);
        e.noteOn();
        int attackEnd = -1, decayEnd = -1;
        for (int i = 0; i < static_cast<int> (sr); ++i)
        {
            e.next();
            if (attackEnd < 0 && e.getStage() == Envelope::Stage::Decay) attackEnd = i + 1;
            if (decayEnd < 0 && e.getStage() == Envelope::Stage::Sustain) decayEnd = i + 1;
        }
        const double sustain = e.getValue();
        e.noteOff();
        int releaseEnd = -1;
        for (int i = 0; i < static_cast<int> (sr); ++i) { e.next(); if (! e.isActive()) { releaseEnd = i + 1; break; } }
        CHECK (std::abs (attackEnd / sr - 0.1) < 0.001 && std::abs ((decayEnd - attackEnd) / sr - 0.2) < 0.001
               && std::abs (releaseEnd / sr - 0.3) < 0.001 && std::abs (sustain - 0.5) < 1e-4,
               "@%.0f Hz: attack %.4f s, decay %.4f s, sustain %.3f, release %.4f s (set 0.1/0.2/0.5/0.3)",
               sr, attackEnd / sr, (decayEnd - attackEnd) / sr, sustain, releaseEnd / sr);
    }
}

TEST_CASE ("Envelopes", "FEG follows the CS-80 path IL -> AL -> S -> IL")
{
    Envelope e;
    e.prepare (1000.0f, true);
    EnvelopeSettings s;
    s.initialLevel = -0.5f; s.attackLevel = 1.0f; s.attack = 0.1f; s.decay = 0.1f; s.sustain = 0.2f;
    s.release = 0.1f; s.releaseLevel = -0.5f;
    e.setSettings (s);
    e.noteOn();
    const float atStart = e.getValue();
    float peakV = -10.0f;
    for (int i = 0; i < 100; ++i) peakV = std::max (peakV, e.next());
    for (int i = 0; i < 300; ++i) e.next();
    const float held = e.getValue();
    e.noteOff();
    for (int i = 0; i < 200; ++i) e.next();
    const float end = e.getValue();
    CHECK (atStart == -0.5f && std::abs (peakV - 1.0f) < 1e-4f && std::abs (held - 0.2f) < 1e-3f && std::abs (end + 0.5f) < 1e-4f,
           "start %.3f (IL), peak %.3f (AL), sustain %.3f (S), after release %.3f (IL)", atStart, peakV, held, end);

    // retrigger from the current value (AEG) is click free
    Envelope a;
    a.prepare (48000.0f, false);
    EnvelopeSettings as; as.attack = 0.01f; as.sustain = 1.0f; as.release = 0.5f;
    a.setSettings (as);
    a.noteOn();
    for (int i = 0; i < 4800; ++i) a.next();
    a.noteOff();
    for (int i = 0; i < 2400; ++i) a.next();
    const float before = a.getValue();
    a.noteOn();
    const float after = a.next();
    CHECK (std::abs (after - before) < 0.01f, "AEG retrigger during release: %.4f -> %.4f (no jump)", before, after);
}

TEST_CASE ("LFO", "Rate, range and waveforms")
{
    const float sr = 6000.0f;
    const char* names[] = { "sine", "triangle", "saw up", "saw down", "square", "sample&hold" };
    for (int w = 0; w < 6; ++w)
    {
        LFO lfo;
        lfo.prepare (sr);
        lfo.setWave (static_cast<LFO::Wave> (w));
        lfo.setRate (5.0f);
        float mn = 10, mx = -10;
        int changes = 0;
        float prev = lfo.next();
        std::vector<float> v (6000 * 4);
        for (auto& s : v) { s = lfo.next(); mn = std::min (mn, s); mx = std::max (mx, s); if (std::abs (s - prev) > 0.3f) ++changes; prev = s; }
        const double f = w < 4 ? estimateFrequency (v, sr, 1.0, 20.0) : 5.0;
        CHECK (mn >= -1.001f && mx <= 1.001f && (w == 5 || (mx - mn) > 1.9f) && std::abs (f - 5.0) < 0.1,
               "%-11s range [%.3f, %.3f], rate %.3f Hz (set 5 Hz)", names[w], mn, mx, f);
    }
}

TEST_CASE ("Ring Modulator", "Sidebands, carrier suppression, balance")
{
    const float sr = 48000.0f;
    const size_t n = 1 << 15;
    RingModulator ring;
    ring.prepare (sr);
    RingModulator::Settings s; s.amount = 1.0f; s.frequency = 200.0f; s.mix = 1.0f; s.balance = -1.0f;
    ring.setSettings (s);
    ring.trigger();
    auto up = sine (1000.0, sr, n, 0.5), upR = up;
    auto lo = sine (1000.0, sr, n, 0.5), loR = lo;
    ring.process (up.data(), upR.data(), lo.data(), loR.data(), static_cast<int> (n));
    const double side = toneMagnitude (up, 800.0, sr, 8192, 16384) + toneMagnitude (up, 1200.0, sr, 8192, 16384);
    const double carrier = toneMagnitude (up, 1000.0, sr, 8192, 16384);
    const double untouched = toneMagnitude (lo, 1000.0, sr, 8192, 16384);
    CHECK (side > 0.4 && 20.0 * std::log10 (carrier / side) < -40.0,
           "upper bus: sidebands 800+1200 Hz = %.3f, 1 kHz carrier %.1f dB below sidebands", side,
           20.0 * std::log10 (carrier / side));
    CHECK (std::abs (untouched - 0.5) < 0.01, "balance -1: lower bus untouched (1 kHz = %.3f)", untouched);
}

TEST_CASE ("Chorus/Tremolo", "Chorus widens, tremolo modulates, off is transparent")
{
    const float sr = 48000.0f;
    const size_t n = 48000;
    auto run = [&] (ChorusTremolo::Mode m)
    {
        ChorusTremolo fx;
        fx.prepare (sr);
        fx.setParameters (m, 1.0f, 0.8f);
        fx.reset();
        Stereo s;
        Random r;
        s.left.resize (n); for (auto& v : s.left) v = 0.3f * r.nextBipolar();
        s.right = s.left;
        fx.process (s.left.data(), s.right.data(), static_cast<int> (n));
        return s;
    };
    const auto off = run (ChorusTremolo::Mode::Off);
    const auto ch = run (ChorusTremolo::Mode::Chorus);
    const auto tr = run (ChorusTremolo::Mode::Tremolo);
    const double lrOff = rmsDifference (off.left, off.right);
    const double lrChorus = rmsDifference (ch.left, ch.right) / rms (ch.left);
    double trMin = 1e9, trMax = 0;
    for (size_t b = 0; b + 2400 <= n; b += 2400) { const double r = rms (tr.left, b, b + 2400); trMin = std::min (trMin, r); trMax = std::max (trMax, r); }
    CHECK (lrOff == 0.0, "off: L/R identical (difference %.2e)", lrOff);
    CHECK (lrChorus > 0.1, "chorus: L/R decorrelation %.2f (relative difference)", lrChorus);
    CHECK (trMax / trMin > 1.8, "tremolo: level swing %.2f : 1", trMax / trMin);
}
