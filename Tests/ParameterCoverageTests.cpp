// =============================================================================
//  OSHTRO — ParameterCoverageTests.cpp
//
//  Specification item 12: "is the change of EVERY parameter audible in the
//  audio output?" For each of the instrument's parameters the test renders a
//  rich probe performance twice — once with the probe value and once with the
//  parameter moved to another position — and measures the difference of the
//  two outputs. A parameter that is not wired to the DSP produces a
//  bit-identical output and fails.
// =============================================================================
#include "TestUtilities.h"

#include <cmath>

using namespace oshtro;
using namespace oshtro::test;

namespace
{
Patch probePatch()
{
    Patch p;
    for (const char* l : { "u_", "l_" })
    {
        const std::string s (l);
        p.set (s + "saw", 0.3f).set (s + "square", 0.25f).set (s + "pulse", 0.25f).set (s + "tri", 0.25f)
         .set (s + "sine", 0.25f).set (s + "sub", 0.25f).set (s + "noise", 0.1f)
         .set (s + "pwm_depth", 0.3f).set (s + "pw", 40.0f).set (s + "drift", 0.3f)
         .set (s + "hpf_cutoff", 120.0f).set (s + "hpf_res", 0.3f).set (s + "lpf_cutoff", 1800.0f).set (s + "lpf_res", 0.35f)
         .set (s + "feg_il", -0.2f).set (s + "feg_al", 0.6f).set (s + "feg_attack", 0.08f).set (s + "feg_decay", 0.3f)
         .set (s + "feg_sustain", 0.1f).set (s + "feg_release", 0.3f).set (s + "feg_amount", 0.5f)
         .set (s + "peg_amount", 2.0f).set (s + "peg_attack", 0.05f).set (s + "peg_decay", 0.2f).set (s + "peg_sustain", 0.3f)
         .set (s + "peg_release", 0.2f)
         .set (s + "aeg_attack", 0.02f).set (s + "aeg_decay", 0.3f).set (s + "aeg_sustain", 0.6f).set (s + "aeg_release", 0.3f)
         .set (s + "vel_brilliance", 0.5f).set (s + "vel_level", 0.5f).set (s + "at_brilliance", 0.5f).set (s + "at_level", 0.5f)
         .set (s + "volume", 0.6f);
    }
    p.set ("l_feet", 2).set ("lfo_depth", 0.8f).set ("lfo_pitch", 0.3f).set ("lfo_filter", 0.3f).set ("lfo_amp", 0.3f)
     .set ("lfo_rate", 5.0f).set ("lfo_delay", 0.1f)
     .set ("ring_mix", 0.4f).set ("ring_attack", 0.1f).set ("ring_decay", 1.0f).set ("ring_freq", 90.0f)
     .set ("fx_mode", 1).set ("fx_depth", 0.5f)
     .set ("glide_time", 0.05f).set ("at_vibrato", 0.5f).set ("mw_vibrato", 0.5f);
    return p;
}

std::vector<Perf> probeScript()
{
    return {
        { 0.07, MidiEvent::noteOn (0, 43, 0.6f) },     // low key  (keyboard control LOW)
        { 0.05, MidiEvent::pitchBend (0, 0.5f) },
        { 0.10, MidiEvent::pressure (0, 0.5f) },
        { 0.12, MidiEvent::controller (0, 1, 0.5f) },  // mod wheel
        { 0.18, MidiEvent::noteOn (0, 79, 0.6f) },     // high key (keyboard control HIGH), glides from 43
        { 0.60, MidiEvent::noteOff (0, 43) },
        { 0.62, MidiEvent::noteOff (0, 79) },
    };
}

/** A clearly different value for the parameter. */
float alternativeValue (const ParamDef& d, float current)
{
    if (d.kind != ParamKind::Continuous)
    {
        // choices / toggles: move to another step
        const float next = current + 1.0f <= d.maxValue ? current + 1.0f : d.minValue;
        return next;
    }
    const float n = d.toNormalised (current);
    return d.fromNormalised (n > 0.5f ? n - 0.4f : n + 0.4f);
}
} // namespace

TEST_CASE ("Coverage", "Every parameter is connected to the DSP and audibly changes the output")
{
    const auto& defs = parameterDefs();
    const Patch base = probePatch();
    const auto script = probeScript();
    const double seconds = 1.2;

    const auto ref = render (base, script, seconds);
    const double refLevel = rms (ref.left) + rms (ref.right);
    CHECK (refLevel > 0.01, "probe performance level %.4f", refLevel);

    int silentParams = 0;
    for (size_t i = 0; i < defs.size(); ++i)
    {
        const auto& d = defs[i];
        Patch a = base, b = base;

        // context needed for a few parameters to have an effect
        if (d.id == "unison_detune") { a.set ("voice_mode", 2); b.set ("voice_mode", 2); }

        const float from = a.values[i];
        float to = alternativeValue (d, from);
        if (d.id == "voices") to = 1.0f;   // 2 probe notes: polyphony 1 forces stealing
        b.values[i] = to;

        // MPE: a note on member channel 2 with a per-channel bend (MPE off: global bend, MPE on: per-note 48 st)
        const std::vector<Perf> mpeScript { { 0.0, MidiEvent::noteOn (0, 60, 0.8f, 2) }, { 0.1, MidiEvent::pitchBend (0, 0.25f, 2) } };
        const bool isMpe = d.id == "mpe";
        const auto ra = isMpe ? render (a, mpeScript, seconds) : (d.id == "unison_detune") ? render (a, script, seconds) : ref;
        const auto rb = render (b, isMpe ? mpeScript : script, seconds);
        const double diff = rmsDifference (ra.left, rb.left) + rmsDifference (ra.right, rb.right);
        const double rel = diff / refLevel;
        const double db = 20.0 * std::log10 (rel + 1e-12);
        const bool audible = rel > 1.0e-3;   // -60 dB
        if (! audible) ++silentParams;
        CHECK (audible, "%-16s %10s -> %-10s : output change %6.1f dB", d.id.c_str(), formatValue (d, from).c_str(),
               formatValue (d, to).c_str(), db);
    }
    CHECK (silentParams == 0, "%d of %d parameters have no audible effect", silentParams, (int) defs.size());
}
