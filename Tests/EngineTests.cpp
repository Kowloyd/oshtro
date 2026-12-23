// =============================================================================
//  OSHTRO — EngineTests.cpp
//  Integration tests of the complete engine (voices, layers, MIDI, modulation).
// =============================================================================
#include "Presets/PresetManager.h"
#include "TestUtilities.h"

#include <cmath>
#include <memory>

using namespace oshtro;
using namespace oshtro::test;

namespace
{
/** Pure sine patch, no drift, filter wide open — for pitch measurements. */
Patch sinePatch()
{
    Patch p;
    for (const char* l : { "u_", "l_" })
    {
        const std::string s (l);
        p.set (s + "saw", 0).set (s + "sine", 1).set (s + "drift", 0).set (s + "aeg_attack", 0.001f).set (s + "aeg_sustain", 1);
    }
    p.set ("l_on", 0).set ("detune", 0).set ("fx_mode", 0);
    return p;
}

Patch sawPatch()
{
    Patch p;
    p.set ("l_on", 0).set ("u_drift", 0).set ("u_aeg_attack", 0.001f).set ("u_aeg_sustain", 1).set ("u_lpf_cutoff", 20000)
     .set ("u_key_track", 0).set ("u_feg_amount", 0).set ("u_vel_brilliance", 0).set ("detune", 0);
    return p;
}

int countSounding (const SynthEngine& e)
{
    int n = 0;
    for (int i = 0; i < SynthEngine::kPoolSize; ++i) n += (e.getVoice (i).isActive() && ! e.getVoice (i).isStealing()) ? 1 : 0;
    return n;
}

void runFor (SynthEngine& e, int samples)
{
    std::vector<float> l (512), r (512);
    while (samples > 0)
    {
        const int n = std::min (512, samples);
        e.process (l.data(), r.data(), n, nullptr, 0);
        samples -= n;
    }
}
} // namespace

TEST_CASE ("Engine", "Initialisation at all sample rates and block sizes")
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int block : { 1, 32, 256, 2048 })
        {
            Patch p;
            const auto silent = render (p, {}, 0.05, sr, block);
            const auto sound = render (p, noteScript (60, 0.8f, 0.1), 0.2, sr, block);
            const bool ok = peak (silent.left) == 0.0 && rms (sound.left) > 1.0e-3 && allFinite (sound.left) && allFinite (sound.right);
            if (! ok || block == 256)
                CHECK (ok, "%6.0f Hz / block %4d: silence peak %.1e, note RMS %.4f, finite", sr, block, peak (silent.left), rms (sound.left));
        }
}

TEST_CASE ("Engine", "Output is bit-identical for any host block size (sample-accurate events)")
{
    Patch p;
    p.set ("lfo_pitch", 0.3f).set ("ring_mix", 0.4f).set ("fx_mode", 1);
    std::vector<Perf> perf { { 0.013, MidiEvent::noteOn (0, 60, 0.7f) }, { 0.051, MidiEvent::noteOn (0, 64, 0.9f) },
                             { 0.2, MidiEvent::pitchBend (0, 0.4f) }, { 0.31, MidiEvent::noteOff (0, 60) },
                             { 0.33, MidiEvent::pressure (0, 0.6f) }, { 0.4, MidiEvent::noteOff (0, 64) } };
    const auto ref = render (p, perf, 0.6, 48000.0, 64);
    for (int block : { 1, 7, 333, 4096 })
    {
        const auto x = render (p, perf, 0.6, 48000.0, block);
        CHECK (rmsDifference (ref.left, x.left) == 0.0 && rmsDifference (ref.right, x.right) == 0.0,
               "block %4d vs block 64: RMS difference %.3g", block, rmsDifference (ref.left, x.left));
    }
}

TEST_CASE ("Engine", "Both layers are independent signal paths")
{
    Patch both;
    both.set ("u_saw", 1).set ("u_lpf_cutoff", 900).set ("l_saw", 0).set ("l_square", 1).set ("l_feet", 2).set ("l_lpf_cutoff", 3000)
        .set ("fx_mode", 0).set ("ring_mix", 0);
    Patch upperOnly = both;  upperOnly.set ("l_on", 0);
    Patch lowerOnly = both;  lowerOnly.set ("u_on", 0);

    const auto u = render (upperOnly, noteScript (57, 0.8f, 0.3), 0.5);
    const auto l = render (lowerOnly, noteScript (57, 0.8f, 0.3), 0.5);
    const auto b = render (both, noteScript (57, 0.8f, 0.3), 0.5);

    Patch upperOnlyLowerChanged = upperOnly;
    upperOnlyLowerChanged.set ("l_lpf_cutoff", 200).set ("l_noise", 1).set ("l_aeg_attack", 2.0f).set ("l_tune", 5);
    const auto u2 = render (upperOnlyLowerChanged, noteScript (57, 0.8f, 0.3), 0.5);
    Patch lowerOnlyUpperChanged = lowerOnly;
    lowerOnlyUpperChanged.set ("u_lpf_cutoff", 15000).set ("u_sub", 1).set ("u_peg_amount", 12);
    const auto l2 = render (lowerOnlyUpperChanged, noteScript (57, 0.8f, 0.3), 0.5);

    std::vector<float> sum (u.left.size());
    for (size_t i = 0; i < sum.size(); ++i) sum[i] = u.left[i] + l.left[i];

    CHECK (rms (u.left) > 0.01 && rms (l.left) > 0.01, "upper alone RMS %.4f, lower alone RMS %.4f", rms (u.left), rms (l.left));
    CHECK (rmsDifference (u.left, u2.left) == 0.0, "changing 4 LOWER parameters does not touch the upper layer (diff %.2e)",
           rmsDifference (u.left, u2.left));
    CHECK (rmsDifference (l.left, l2.left) == 0.0, "changing 3 UPPER parameters does not touch the lower layer (diff %.2e)",
           rmsDifference (l.left, l2.left));
    CHECK (rmsDifference (b.left, sum) / rms (b.left) < 1.0e-5, "both layers = upper + lower (relative error %.2e)",
           rmsDifference (b.left, sum) / rms (b.left));
    const double fu = estimateFrequency (u.mono(), 48000.0, 100, 400, 4800, 16384);
    const double fl = estimateFrequency (l.mono(), 48000.0, 300, 600, 4800, 16384);
    CHECK (std::abs (fu - 220.0) < 1.0 && std::abs (fl - 440.0) < 2.0, "A3: upper 8' = %.1f Hz, lower 4' = %.1f Hz", fu, fl);
}

TEST_CASE ("Engine", "Signal flow: VCO -> HPF -> LPF -> VCA, sine bypasses the filters (CS-80)")
{
    Patch closed = sawPatch();
    closed.set ("u_lpf_cutoff", 20).set ("u_key_track", 0);
    Patch open = sawPatch();
    Patch sineClosed = closed;  sineClosed.set ("u_saw", 0).set ("u_sine", 1);
    Patch hpClosed = sawPatch();  hpClosed.set ("u_hpf_cutoff", 10000);

    const double rOpen = rms (render (open, noteScript (60, 1, -1), 0.3).left, 4800);
    const double rClosed = rms (render (closed, noteScript (60, 1, -1), 0.3).left, 4800);
    const double rHp = rms (render (hpClosed, noteScript (48, 1, -1), 0.3).left, 4800);
    const double rSine = rms (render (sineClosed, noteScript (60, 1, -1), 0.3).left, 4800);
    CHECK (20.0 * std::log10 (rClosed / rOpen) < -30.0, "saw through LPF closed (20 Hz): %.1f dB vs open", 20.0 * std::log10 (rClosed / rOpen));
    CHECK (20.0 * std::log10 (rHp / rOpen) < -12.0, "saw C3 through HPF at 10 kHz: %.1f dB vs open", 20.0 * std::log10 (rHp / rOpen));
    CHECK (rSine > 0.05, "sine with LPF closed still sounds (RMS %.3f): bypasses the VCF", rSine);
}

TEST_CASE ("Engine", "Pitch accuracy at every sample rate; feet, tune, fine, bend")
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto x = render (sinePatch(), noteScript (69, 1, -1), 0.6, sr);
        const double f = estimateFrequency (x.mono(), sr, 300, 600, static_cast<size_t> (0.1 * sr), static_cast<size_t> (0.45 * sr));
        CHECK (std::abs (f - 440.0) < 0.3, "A4 @ %.0f Hz sample rate = %.3f Hz", sr, f);
    }
    struct C { const char* what; Patch p; std::vector<Perf> perf; double expected; };
    Patch feet = sinePatch(); feet.set ("u_feet", 2);
    Patch tune = sinePatch(); tune.set ("u_tune", 7);
    Patch fine = sinePatch(); fine.set ("u_fine", 50);
    Patch bend = sinePatch(); bend.set ("bend_range", 2);
    std::vector<Perf> bendPerf = noteScript (69, 1, -1);
    bendPerf.push_back ({ 0.0, MidiEvent::pitchBend (0, 1.0f) });
    const C cases[] = { { "feet 4'", feet, noteScript (69, 1, -1), 880.0 }, { "tune +7 st", tune, noteScript (69, 1, -1), 659.255 },
                        { "fine +50 ct", fine, noteScript (69, 1, -1), 452.893 }, { "bend +2 st", bend, bendPerf, 493.883 } };
    for (const auto& c : cases)
    {
        const auto x = render (c.p, c.perf, 0.6);
        const double f = estimateFrequency (x.mono(), 48000.0, 300, 1200, 9600, 16384);
        CHECK (std::abs (f - c.expected) < 0.5, "%-11s -> %.2f Hz (expected %.2f)", c.what, f, c.expected);
    }
}

TEST_CASE ("Polyphony", "Voice allocation: poly limit, stealing, mono, unison, sustain pedal")
{
    auto engine = std::make_unique<SynthEngine>();
    Patch p;
    p.set ("voices", 8).set ("u_aeg_release", 2.0f);
    engine->setParameters (p.values.data());
    engine->prepare (48000.0, 512);

    for (int n = 0; n < 8; ++n) engine->noteOn (48 + n * 3, 0.8f);
    runFor (*engine, 480);
    CHECK (countSounding (*engine) == 8, "8 keys held -> %d sounding voices", countSounding (*engine));
    for (int n = 0; n < 4; ++n) engine->noteOn (80 + n, 0.8f);
    runFor (*engine, 960);
    CHECK (countSounding (*engine) == 8, "12 keys held, polyphony 8 -> %d sounding voices (4 stolen click-free)", countSounding (*engine));
    engine->allSoundOff();

    p.set ("voices", 16);
    engine->setParameters (p.values.data());
    for (int n = 0; n < 16; ++n) engine->noteOn (40 + n, 0.8f);
    runFor (*engine, 480);
    CHECK (countSounding (*engine) == 16, "polyphony 16 -> %d voices", countSounding (*engine));
    engine->allSoundOff();

    p.set ("voice_mode", 1);
    engine->setParameters (p.values.data());
    engine->noteOn (60, 1); engine->noteOn (64, 1); engine->noteOn (67, 1);
    runFor (*engine, 960);
    CHECK (countSounding (*engine) == 1, "mono mode, 3 keys -> %d voice", countSounding (*engine));
    engine->allSoundOff();

    p.set ("voice_mode", 2).set ("voices", 4);
    engine->setParameters (p.values.data());
    engine->noteOn (48, 1);
    runFor (*engine, 960);
    CHECK (countSounding (*engine) == 4, "unison mode, 4 voices -> %d voices on one key", countSounding (*engine));
    engine->allSoundOff();

    p.set ("voice_mode", 0).set ("voices", 8);
    engine->setParameters (p.values.data());
    std::vector<MidiEvent> ev { MidiEvent::controller (0, 64, 1.0f), MidiEvent::noteOn (0, 60, 1.0f), MidiEvent::noteOff (100, 60) };
    std::vector<float> l (512), r (512);
    engine->process (l.data(), r.data(), 512, ev.data(), static_cast<int> (ev.size()));
    runFor (*engine, 4800);
    const bool heldBySustain = engine->getVoice (0).isActive() || countSounding (*engine) == 1;
    const bool gateStillUp = countSounding (*engine) == 1;
    MidiEvent up = MidiEvent::controller (0, 64, 0.0f);
    engine->process (l.data(), r.data(), 512, &up, 1);
    runFor (*engine, 48000 * 3);
    CHECK (heldBySustain && gateStillUp && countSounding (*engine) == 0,
           "sustain pedal holds a released key (%s) and releases it on pedal-up (voices after: %d)",
           gateStillUp ? "held" : "NOT held", countSounding (*engine));
}

TEST_CASE ("MIDI", "Sample-accurate note start, velocity, aftertouch, mod wheel")
{
    Patch p = sawPatch();
    std::vector<Perf> perf { { 300.0 / 48000.0, MidiEvent::noteOn (0, 60, 1) } };
    const auto x = render (p, perf, 0.05, 48000.0, 512);
    size_t first = 0;
    while (first < x.size() && x.left[first] == 0.0f) ++first;
    // the 2x half-band decimator adds a fixed group delay of 11.5 host samples (0.24 ms @ 48 kHz)
    CHECK (first >= 300 && first <= 312, "note-on at sample 300 -> first non-zero output sample %zu (incl. decimator latency)", first);
    Patch eco = sawPatch(); eco.set ("quality", 0);
    const auto xe = render (eco, perf, 0.05, 48000.0, 512);
    size_t firstEco = 0;
    while (firstEco < xe.size() && xe.left[firstEco] == 0.0f) ++firstEco;
    CHECK (firstEco == 300, "ECO 1x (no decimator): first non-zero output sample %zu (exact)", firstEco);

    Patch vel = sawPatch(); vel.set ("u_vel_level", 1.0f);
    const double loud = rms (render (vel, noteScript (60, 1.0f, -1), 0.3).left, 4800);
    const double soft = rms (render (vel, noteScript (60, 0.3f, -1), 0.3).left, 4800);
    CHECK (20.0 * std::log10 (soft / loud) < -12.0, "velocity 0.3 vs 1.0 with Initial Level 100 %%: %.1f dB", 20.0 * std::log10 (soft / loud));

    Patch at = sawPatch(); at.set ("u_lpf_cutoff", 400).set ("u_at_brilliance", 1.0f);
    auto pressed = noteScript (60, 1, -1);
    pressed.push_back ({ 0.0, MidiEvent::pressure (0, 1.0f) });
    const double cDry = spectralCentroid (render (at, noteScript (60, 1, -1), 0.4).mono(), 48000, 9600, 8192);
    const double cAt = spectralCentroid (render (at, pressed, 0.4).mono(), 48000, 9600, 8192);
    CHECK (cAt > cDry * 1.5, "channel aftertouch -> After Brilliance: centroid %.0f Hz -> %.0f Hz", cDry, cAt);

    auto polyPressed = noteScript (60, 1, -1);
    polyPressed.push_back ({ 0.0, MidiEvent::polyPressure (0, 60, 1.0f) });
    const double cPoly = spectralCentroid (render (at, polyPressed, 0.4).mono(), 48000, 9600, 8192);
    CHECK (cPoly > cDry * 1.5, "polyphonic aftertouch (MPE-ready path): centroid %.0f Hz", cPoly);

    Patch mw = sinePatch(); mw.set ("mw_vibrato", 1.0f).set ("lfo_rate", 6.0f);
    auto wheel = noteScript (69, 1, -1);
    wheel.push_back ({ 0.0, MidiEvent::controller (0, 1, 1.0f) });
    auto spread = [] (const Stereo& s)
    {
        double mn = 1e9, mx = 0;
        for (size_t b = 4800; b + 4096 < s.size(); b += 1200)
        {
            const double f = estimateFrequency (s.mono(), 48000, 300, 600, b, 4096);
            mn = std::min (mn, f); mx = std::max (mx, f);
        }
        return mx - mn;
    };
    const double still = spread (render (mw, noteScript (69, 1, -1), 1.0));
    const double vib = spread (render (mw, wheel, 1.0));
    CHECK (vib > 15.0 && still < 2.0, "mod wheel vibrato: pitch swing %.1f Hz (wheel down: %.1f Hz)", vib, still);
}

TEST_CASE ("MIDI", "MPE: per-note pitch bend, pressure and timbre on member channels")
{
    Patch p = sinePatch();
    p.set ("bend_range", 2).set ("mpe", 1);
    // two notes on member channels 2 and 3; only channel 3 is bent (+0.25 x 48 st = +12 st)
    const std::vector<Perf> perf { { 0.0, MidiEvent::noteOn (0, 57, 1.0f, 2) }, { 0.0, MidiEvent::noteOn (0, 64, 1.0f, 3) },
                                   { 0.05, MidiEvent::pitchBend (0, 0.25f, 3) } };
    const auto x = render (p, perf, 0.8).mono();
    const double low = toneMagnitude (x, 220.0, 48000.0, 9600, 16384);              // A3 on ch 2, unbent
    const double bent = toneMagnitude (x, 659.255, 48000.0, 9600, 16384);           // E4 + 12 st = E5
    const double unbentE4 = toneMagnitude (x, 329.628, 48000.0, 9600, 16384);
    CHECK (low > 0.05 && bent > 0.05 && unbentE4 < low * 0.05,
           "ch 2 note stays at 220 Hz (%.3f), ch 3 note bent to E5 659 Hz (%.3f), E4 residue %.4f", low, bent, unbentE4);

    // MPE off: the same bend is global and uses the 2-semitone bend range
    Patch off = p; off.set ("mpe", 0);
    const auto y = render (off, perf, 0.8).mono();
    const double lowShifted = toneMagnitude (y, 220.0 * std::pow (2.0, 0.5 / 12.0), 48000.0, 9600, 16384);
    CHECK (lowShifted > 0.05, "MPE off: channel-3 bend moves every note by +0.5 st (A3 -> %.1f Hz, level %.3f)",
           220.0 * std::pow (2.0, 0.5 / 12.0), lowShifted);

    // per-note timbre (CC74) brightens only its own note
    Patch saw = sawPatch(); saw.set ("mpe", 1).set ("u_lpf_cutoff", 500);
    const std::vector<Perf> dark { { 0.0, MidiEvent::noteOn (0, 48, 1.0f, 2) } };
    std::vector<Perf> bright = dark;
    bright.push_back ({ 0.0, MidiEvent::controller (0, 74, 1.0f, 2) });
    const double cDark = spectralCentroid (render (saw, dark, 0.4).mono(), 48000, 9600, 8192);
    const double cBright = spectralCentroid (render (saw, bright, 0.4).mono(), 48000, 9600, 8192);
    CHECK (cBright > cDark * 1.25, "member-channel CC74: centroid %.0f Hz -> %.0f Hz", cDark, cBright);

    // note-off only releases the note on its own channel
    auto engine = std::make_unique<SynthEngine>();
    engine->setParameters (p.values.data());
    engine->prepare (48000.0, 256);
    std::vector<MidiEvent> ev { MidiEvent::noteOn (0, 60, 1.0f, 2), MidiEvent::noteOn (0, 60, 1.0f, 3), MidiEvent::noteOff (10, 60, 2) };
    std::vector<float> l (256), r (256);
    engine->process (l.data(), r.data(), 256, ev.data(), static_cast<int> (ev.size()));
    int held = 0;
    for (int i = 0; i < SynthEngine::kPoolSize; ++i) held += (engine->getVoice (i).isActive() && engine->getVoice (i).gate) ? 1 : 0;
    CHECK (held == 1, "same note on channels 2 and 3, note-off on ch 2: %d voice still held", held);
}

TEST_CASE ("Performance", "Glide (portamento + glissando) and mono legato")
{
    Patch p = sinePatch();
    p.set ("voice_mode", 1).set ("glide_time", 0.4f);
    std::vector<Perf> perf { { 0.0, MidiEvent::noteOn (0, 57, 1) }, { 0.3, MidiEvent::noteOn (0, 69, 1) } };
    const auto x = render (p, perf, 1.2);
    const double fStart = estimateFrequency (x.mono(), 48000, 150, 600, 4800, 8192);
    const double fMid = estimateFrequency (x.mono(), 48000, 150, 600, static_cast<size_t> (0.33 * 48000), 4096);
    const double fEnd = estimateFrequency (x.mono(), 48000, 150, 600, static_cast<size_t> (0.95 * 48000), 8192);
    CHECK (std::abs (fStart - 220) < 1 && fMid > 225 && fMid < 435 && std::abs (fEnd - 440) < 1,
           "portamento A3 -> A4: %.1f Hz, then %.1f Hz while gliding, arrives at %.1f Hz", fStart, fMid, fEnd);

    p.set ("glide_mode", 1);
    const auto g = render (p, perf, 1.2);
    // glissando: pitch must always sit on a semitone
    int offGrid = 0, frames = 0;
    for (size_t b = static_cast<size_t> (0.32 * 48000); b < static_cast<size_t> (0.7 * 48000); b += 2400, ++frames)
    {
        const double f = estimateFrequency (g.mono(), 48000, 150, 600, b, 2048);
        const double semis = 12.0 * std::log2 (f / 440.0);
        if (std::abs (semis - std::round (semis)) > 0.2) ++offGrid;
    }
    CHECK (offGrid <= 1, "glissando: %d of %d analysis frames between semitones", offGrid, frames);
}

TEST_CASE ("Modulation", "LFO -> pitch, filter, amplitude; LFO delay")
{
    Patch base = sawPatch();
    base.set ("u_lpf_cutoff", 1200).set ("lfo_rate", 4.0f).set ("lfo_depth", 1.0f);
    auto levelSwing = [] (const std::vector<float>& x)
    {
        double mn = 1e9, mx = 0;
        for (size_t b = 9600; b + 1200 < x.size(); b += 600) { const double r = rms (x, b, b + 1200); mn = std::min (mn, r); mx = std::max (mx, r); }
        return mx / mn;
    };
    Patch amp = base; amp.set ("lfo_amp", 1.0f);
    const double swingAmp = levelSwing (render (amp, noteScript (60, 1, -1), 1.0).mono());
    const double swingNone = levelSwing (render (base, noteScript (60, 1, -1), 1.0).mono());
    CHECK (swingAmp > 3.0 && swingNone < 1.1, "LFO -> amplitude: level swing %.2f : 1 (off: %.2f : 1)", swingAmp, swingNone);

    Patch filt = base; filt.set ("lfo_filter", 0.8f);
    const auto xf = render (filt, noteScript (60, 1, -1), 1.0).mono();
    double cmin = 1e9, cmax = 0;
    for (size_t b = 9600; b + 4096 < xf.size(); b += 1200) { const double c = spectralCentroid (xf, 48000, b, 4096); cmin = std::min (cmin, c); cmax = std::max (cmax, c); }
    CHECK (cmax / cmin > 2.0, "LFO -> filter: spectral centroid %.0f .. %.0f Hz", cmin, cmax);

    Patch delayed = sinePatch(); delayed.set ("lfo_pitch", 0.5f).set ("lfo_rate", 6.0f).set ("lfo_delay", 1.0f);
    const auto xd = render (delayed, noteScript (69, 1, -1), 2.0).mono();
    auto swing = [&] (size_t from, size_t to)
    {
        double mn = 1e9, mx = 0;
        for (size_t b = from; b + 2048 < to; b += 800) { const double f = estimateFrequency (xd, 48000, 200, 900, b, 2048); mn = std::min (mn, f); mx = std::max (mx, f); }
        return mx - mn;
    };
    const double early = swing (2400, 12000), late = swing (72000, 96000);
    CHECK (late > 30.0 && early < late * 0.3, "LFO delay 1 s: vibrato swing %.1f Hz in first 250 ms, %.1f Hz after 1.5 s", early, late);
}

TEST_CASE ("Quality", "Oversampling reduces aliasing of the voice (oscillators + saturating filters)")
{
    auto inharmonic = [] (int quality)
    {
        Patch p = sawPatch();
        p.set ("quality", static_cast<float> (quality)).set ("u_lpf_res", 0.0f).set ("u_lpf_cutoff", 20000);
        const auto x = render (p, noteScript (100, 1, -1), 0.8).mono();     // E7 = 2637 Hz
        return inharmonicDb (x, 2637.02, 48000.0, 18000.0, 9600, 32768);   // audible band
    };
    const double a1 = inharmonic (0), a2 = inharmonic (1), a4 = inharmonic (2);
    CHECK (a2 < a1 - 6.0 && a4 < a2 - 3.0, "inharmonic (alias) energy: ECO 1x %.1f dB, HQ 2x %.1f dB, ULTRA 4x %.1f dB", a1, a2, a4);
}

TEST_CASE ("Engine", "Click-free parameter jumps and voice stealing")
{
    Patch p = sawPatch();
    p.set ("u_lpf_cutoff", 300);
    const auto steady = render (p, noteScript (48, 1, -1), 0.5).mono();
    const double steadyStep = maxStep (steady, 9600);

    // jump cutoff 300 Hz -> 12 kHz and volume 20 % -> 100 % between blocks
    auto engine = std::make_unique<SynthEngine>();
    Patch q = p; q.set ("u_volume", 0.2f);
    engine->setParameters (q.values.data());
    engine->prepare (48000.0, 256);
    engine->noteOn (48, 1.0f);
    std::vector<float> l (48000), r (48000);
    engine->process (l.data(), r.data(), 24000, nullptr, 0);
    q.set ("u_lpf_cutoff", 12000).set ("u_volume", 1.0f);
    engine->setParameters (q.values.data());
    engine->process (l.data() + 24000, r.data() + 24000, 24000, nullptr, 0);
    const double jumpStep = maxStep (l, 23990, 24100);
    const double after = maxStep (l, 30000);
    CHECK (jumpStep <= after * 1.05, "largest step around the jump %.4f <= settled bright signal %.4f (smoothed, no click)", jumpStep, after);

    // mono-voice stealing: fast repeated notes with polyphony 1
    Patch s = sawPatch(); s.set ("voices", 1).set ("u_lpf_cutoff", 300).set ("u_aeg_release", 1.0f);
    std::vector<Perf> perf;
    for (int i = 0; i < 10; ++i) perf.push_back ({ 0.05 * i, MidiEvent::noteOn (0, 40 + (i % 3) * 7, 1.0f) });
    const auto st = render (s, perf, 0.6).mono();
    CHECK (maxStep (st) < steadyStep * 2.0, "10 stolen notes in 0.5 s: max step %.4f (steady note %.4f)", maxStep (st), steadyStep);
}

TEST_CASE ("Engine", "Stereo: layer pan and unison spread")
{
    Patch p = sawPatch(); p.set ("u_pan", -1.0f);
    const auto x = render (p, noteScript (60, 1, -1), 0.3);
    CHECK (rms (x.right, 4800) < rms (x.left, 4800) * 1.0e-3, "pan hard left: L %.4f, R %.2e", rms (x.left, 4800), rms (x.right, 4800));

    Patch u = sawPatch(); u.set ("voice_mode", 2).set ("voices", 6);
    const auto y = render (u, noteScript (48, 1, -1), 0.5);
    const double width = rmsDifference (y.left, y.right) / rms (y.left);
    CHECK (width > 0.2, "unison x6: L/R difference %.2f (stereo spread)", width);
}

TEST_CASE ("Engine", "Factory presets render musically (WAV demo written)")
{
    const auto& bank = PresetManager::factoryPresets();
    Stereo demo;
    for (const auto& preset : bank)
    {
        Patch p;
        p.values = preset.values;
        std::vector<Perf> perf;
        const bool mono = p.get ("voice_mode") > 0.5f;
        const int chord[] = { 48, 55, 60, 64 };
        if (mono)
        {
            const int line[] = { 48, 55, 60, 63, 60, 55 };
            for (int i = 0; i < 6; ++i) { perf.push_back ({ 0.25 * i, MidiEvent::noteOn (0, line[i], 0.85f) }); perf.push_back ({ 0.25 * i + 0.22, MidiEvent::noteOff (0, line[i]) }); }
        }
        else
            for (int n : chord) { perf.push_back ({ 0.0, MidiEvent::noteOn (0, n, 0.85f) }); perf.push_back ({ 1.4, MidiEvent::noteOff (0, n) }); }
        perf.push_back ({ 0.6, MidiEvent::pressure (0, 0.5f) });
        const auto x = render (p, perf, 2.4);
        const double pk = peak (x.left);
        CHECK (rms (x.left) > 0.005 && pk < 1.0 && allFinite (x.left), "%-15s [%-7s] RMS %.3f, peak %.3f (no clipping)",
               preset.name.c_str(), preset.category.c_str(), rms (x.left), pk);
        demo.left.insert (demo.left.end(), x.left.begin(), x.left.end());
        demo.right.insert (demo.right.end(), x.right.begin(), x.right.end());
    }
    const std::string path = outputDirectory() + "/factory_presets_demo.wav";
    CHECK (writeWav (path, demo, 48000), "wrote %s (%.1f s)", path.c_str(), static_cast<double> (demo.size()) / 48000.0);
}
