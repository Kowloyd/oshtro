// =============================================================================
//  OSHTRO — FactoryPresets.cpp
//  Compiled-in factory bank. Each preset lists only the values that differ
//  from the parameter defaults ("u_" = Upper layer I, "l_" = Lower layer II).
// =============================================================================
#include "PresetManager.h"

#include <initializer_list>
#include <utility>

namespace oshtro
{
namespace
{
using Values = std::initializer_list<std::pair<const char*, float>>;

std::vector<std::string>& validationErrors()
{
    static std::vector<std::string> errors;
    return errors;
}

PresetData make (const char* name, const char* category, Values values)
{
    PresetData p;
    p.name = name;
    p.category = category;
    p.values = defaultParameterValues();
    const auto& defs = parameterDefs();
    for (const auto& [id, v] : values)
    {
        const int idx = findParameter (id);
        if (idx >= 0) p.values[(size_t) idx] = defs[(size_t) idx].snap (v);
        else validationErrors().push_back (std::string (name) + ": unknown parameter id '" + id + "'");
    }
    return p;
}

std::vector<PresetData> buildFactory()
{
    std::vector<PresetData> bank;

    bank.push_back (make ("Init", "Init", {
        { "l_on", 0.0f } }));

    bank.push_back (make ("Blade Brass", "Brass", {
        { "u_saw", 1.0f }, { "u_lpf_cutoff", 520.0f }, { "u_lpf_res", 0.22f }, { "u_key_track", 0.6f },
        { "u_feg_il", 0.0f }, { "u_feg_al", 1.0f }, { "u_feg_attack", 0.22f }, { "u_feg_decay", 1.4f },
        { "u_feg_sustain", 0.35f }, { "u_feg_release", 0.6f }, { "u_feg_amount", 0.48f },
        { "u_aeg_attack", 0.07f }, { "u_aeg_decay", 1.0f }, { "u_aeg_sustain", 0.85f }, { "u_aeg_release", 0.7f },
        { "u_vel_brilliance", 0.45f }, { "u_at_brilliance", 0.6f }, { "u_at_level", 0.25f },
        { "l_saw", 0.6f }, { "l_square", 0.55f }, { "l_lpf_cutoff", 700.0f }, { "l_lpf_res", 0.15f },
        { "l_feg_al", 0.8f }, { "l_feg_attack", 0.3f }, { "l_feg_decay", 1.8f }, { "l_feg_sustain", 0.25f },
        { "l_feg_amount", 0.4f }, { "l_aeg_attack", 0.1f }, { "l_aeg_sustain", 0.8f }, { "l_aeg_release", 0.8f },
        { "l_volume", 0.65f }, { "l_at_brilliance", 0.4f },
        { "detune", 9.0f }, { "lfo_rate", 5.6f }, { "lfo_pitch", 0.16f }, { "lfo_delay", 0.9f },
        { "at_vibrato", 0.45f }, { "kbd_brill_high", 0.2f }, { "kbd_level_low", 0.15f } }));

    bank.push_back (make ("Memory Strings", "Strings", {
        { "u_saw", 0.8f }, { "u_pulse", 0.5f }, { "u_pw", 35.0f }, { "u_pwm_rate", 0.7f }, { "u_pwm_depth", 0.55f },
        { "u_lpf_cutoff", 3200.0f }, { "u_hpf_cutoff", 180.0f }, { "u_aeg_attack", 0.55f }, { "u_aeg_sustain", 0.9f },
        { "u_aeg_release", 1.4f }, { "u_feg_amount", 0.15f }, { "u_feg_al", 0.6f }, { "u_feg_attack", 0.8f },
        { "l_saw", 0.9f }, { "l_feet", 0.0f }, { "l_lpf_cutoff", 1800.0f }, { "l_aeg_attack", 0.75f },
        { "l_aeg_release", 1.6f }, { "l_volume", 0.55f }, { "l_pan", -0.25f }, { "u_pan", 0.25f },
        { "detune", 11.0f }, { "fx_mode", 1.0f }, { "fx_rate", 0.45f }, { "fx_depth", 0.7f },
        { "lfo_rate", 5.0f }, { "lfo_pitch", 0.08f }, { "lfo_delay", 1.2f } }));

    bank.push_back (make ("Silk Pad", "Pads", {
        { "u_saw", 0.0f }, { "u_pulse", 0.9f }, { "u_pw", 50.0f }, { "u_pwm_rate", 0.35f }, { "u_pwm_depth", 0.8f },
        { "u_lpf_cutoff", 1500.0f }, { "u_lpf_res", 0.3f }, { "u_aeg_attack", 1.6f }, { "u_aeg_release", 3.0f },
        { "u_feg_il", -0.3f }, { "u_feg_al", 0.5f }, { "u_feg_attack", 2.5f }, { "u_feg_decay", 3.0f },
        { "l_saw", 0.0f }, { "l_tri", 0.9f }, { "l_feet", 2.0f }, { "l_aeg_attack", 2.2f }, { "l_aeg_release", 3.5f },
        { "l_volume", 0.5f }, { "fx_mode", 1.0f }, { "fx_rate", 0.3f }, { "fx_depth", 0.85f },
        { "detune", 7.0f } }));

    bank.push_back (make ("Gliding Lead", "Leads", {
        { "voice_mode", 1.0f }, { "glide_time", 0.16f },
        { "u_saw", 1.0f }, { "u_square", 0.45f }, { "u_lpf_cutoff", 1600.0f }, { "u_lpf_res", 0.45f },
        { "u_feg_al", 0.7f }, { "u_feg_attack", 0.02f }, { "u_feg_decay", 0.6f }, { "u_feg_amount", 0.5f },
        { "u_aeg_attack", 0.01f }, { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.25f },
        { "u_at_brilliance", 0.5f }, { "l_on", 0.0f },
        { "lfo_rate", 5.8f }, { "at_vibrato", 0.7f }, { "mw_vibrato", 0.6f } }));

    bank.push_back (make ("Unison Bass", "Bass", {
        { "voice_mode", 2.0f }, { "voices", 4.0f }, { "unison_detune", 14.0f },
        { "u_feet", 0.0f }, { "u_saw", 1.0f }, { "u_sub", 0.5f }, { "u_lpf_cutoff", 380.0f }, { "u_lpf_res", 0.3f },
        { "u_feg_al", 1.0f }, { "u_feg_attack", 0.001f }, { "u_feg_decay", 0.32f }, { "u_feg_amount", 0.62f },
        { "u_aeg_attack", 0.002f }, { "u_aeg_decay", 0.6f }, { "u_aeg_sustain", 0.7f }, { "u_aeg_release", 0.12f },
        { "u_key_track", 0.3f }, { "l_on", 0.0f } }));

    bank.push_back (make ("Ring Bells", "FX", {
        { "u_saw", 0.0f }, { "u_sine", 0.9f }, { "u_tri", 0.5f }, { "u_feet", 2.0f },
        { "u_aeg_attack", 0.001f }, { "u_aeg_decay", 2.6f }, { "u_aeg_sustain", 0.0f }, { "u_aeg_release", 2.2f },
        { "l_saw", 0.0f }, { "l_sine", 0.8f }, { "l_aeg_attack", 0.001f }, { "l_aeg_decay", 3.5f },
        { "l_aeg_sustain", 0.0f }, { "l_aeg_release", 2.5f }, { "l_volume", 0.6f },
        { "ring_mix", 0.75f }, { "ring_freq", 523.0f }, { "ring_amount", 1.0f }, { "ring_balance", -0.4f },
        { "fx_mode", 1.0f }, { "fx_depth", 0.4f } }));

    bank.push_back (make ("Tremolo Keys", "Keys", {
        { "u_saw", 0.0f }, { "u_tri", 0.8f }, { "u_sine", 0.6f }, { "u_lpf_cutoff", 2600.0f },
        { "u_aeg_attack", 0.002f }, { "u_aeg_decay", 1.8f }, { "u_aeg_sustain", 0.25f }, { "u_aeg_release", 0.45f },
        { "u_vel_level", 0.8f }, { "u_vel_brilliance", 0.6f },
        { "l_saw", 0.0f }, { "l_sine", 0.7f }, { "l_feet", 2.0f }, { "l_aeg_attack", 0.001f }, { "l_aeg_decay", 0.5f },
        { "l_aeg_sustain", 0.0f }, { "l_volume", 0.35f },
        { "fx_mode", 2.0f }, { "fx_rate", 4.5f }, { "fx_depth", 0.6f } }));

    bank.push_back (make ("Wah Clav", "Keys", {
        { "u_saw", 0.0f }, { "u_pulse", 1.0f }, { "u_pw", 18.0f }, { "u_hpf_cutoff", 260.0f }, { "u_hpf_res", 0.3f },
        { "u_lpf_cutoff", 700.0f }, { "u_lpf_res", 0.62f }, { "u_feg_al", 1.0f }, { "u_feg_attack", 0.001f },
        { "u_feg_decay", 0.22f }, { "u_feg_amount", 0.6f }, { "u_aeg_attack", 0.001f }, { "u_aeg_decay", 0.7f },
        { "u_aeg_sustain", 0.0f }, { "u_aeg_release", 0.08f }, { "u_vel_brilliance", 0.7f }, { "l_on", 0.0f } }));

    bank.push_back (make ("Sky Choir", "Pads", {
        { "u_saw", 0.0f }, { "u_tri", 0.8f }, { "u_sine", 0.3f }, { "u_noise", 0.06f }, { "u_hpf_cutoff", 240.0f },
        { "u_lpf_cutoff", 1500.0f }, { "u_lpf_res", 0.5f }, { "u_aeg_attack", 0.9f }, { "u_aeg_release", 2.0f },
        { "l_saw", 0.5f }, { "l_lpf_cutoff", 900.0f }, { "l_lpf_res", 0.4f }, { "l_aeg_attack", 1.1f },
        { "l_aeg_release", 2.4f }, { "l_volume", 0.45f },
        { "lfo_rate", 4.8f }, { "lfo_pitch", 0.12f }, { "lfo_delay", 1.5f }, { "fx_mode", 1.0f }, { "fx_depth", 0.6f } }));

    bank.push_back (make ("Falling Sweep", "FX", {
        { "u_saw", 0.8f }, { "u_noise", 0.3f }, { "u_peg_amount", -12.0f }, { "u_peg_attack", 0.001f },
        { "u_peg_decay", 2.5f }, { "u_lpf_cutoff", 900.0f }, { "u_lpf_res", 0.7f }, { "u_aeg_attack", 0.01f },
        { "u_aeg_release", 1.5f }, { "l_on", 0.0f },
        { "lfo_wave", 5.0f }, { "lfo_rate", 9.0f }, { "lfo_filter", 0.6f } }));

    bank.push_back (make ("Organ Drawbars", "Keys", {
        { "u_saw", 0.0f }, { "u_sine", 1.0f }, { "u_sub", 0.25f }, { "u_aeg_attack", 0.004f }, { "u_aeg_sustain", 1.0f },
        { "u_aeg_release", 0.05f }, { "u_vel_level", 0.0f },
        { "l_saw", 0.0f }, { "l_sine", 0.7f }, { "l_feet", 2.0f }, { "l_aeg_attack", 0.004f }, { "l_aeg_sustain", 1.0f },
        { "l_aeg_release", 0.05f }, { "l_vel_level", 0.0f }, { "l_volume", 0.6f },
        { "fx_mode", 2.0f }, { "fx_rate", 6.2f }, { "fx_depth", 0.35f } }));

    // ---------------------------------------------------------------------------------------------------------------
    //  v1.0 additions
    // ---------------------------------------------------------------------------------------------------------------
    bank.push_back (make ("Init Dual", "Init", {
        { "l_saw", 0.0f }, { "l_square", 1.0f }, { "l_feet", 0.0f }, { "l_volume", 0.6f }, { "detune", 8.0f } }));

    bank.push_back (make ("Neon Fanfare", "Brass", {
        { "u_saw", 1.0f }, { "u_pulse", 0.4f }, { "u_pw", 30.0f }, { "u_lpf_cutoff", 700.0f }, { "u_lpf_res", 0.3f },
        { "u_feg_il", -0.2f }, { "u_feg_al", 1.0f }, { "u_feg_attack", 0.08f }, { "u_feg_decay", 0.9f }, { "u_feg_sustain", 0.4f },
        { "u_feg_amount", 0.55f }, { "u_aeg_attack", 0.03f }, { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.5f },
        { "u_vel_brilliance", 0.6f }, { "u_at_brilliance", 0.5f },
        { "l_saw", 1.0f }, { "l_feet", 0.0f }, { "l_lpf_cutoff", 450.0f }, { "l_feg_al", 0.8f }, { "l_feg_attack", 0.12f },
        { "l_feg_decay", 1.2f }, { "l_feg_amount", 0.45f }, { "l_aeg_attack", 0.05f }, { "l_volume", 0.55f },
        { "detune", 10.0f }, { "lfo_rate", 5.5f }, { "lfo_pitch", 0.12f }, { "lfo_delay", 0.7f }, { "fx_mode", 1.0f },
        { "fx_depth", 0.35f } }));

    bank.push_back (make ("Soft Horns", "Brass", {
        { "u_saw", 0.8f }, { "u_tri", 0.4f }, { "u_lpf_cutoff", 420.0f }, { "u_lpf_res", 0.12f }, { "u_feg_al", 0.7f },
        { "u_feg_attack", 0.35f }, { "u_feg_decay", 1.6f }, { "u_feg_sustain", 0.3f }, { "u_feg_amount", 0.4f },
        { "u_aeg_attack", 0.18f }, { "u_aeg_sustain", 0.85f }, { "u_aeg_release", 0.9f }, { "u_at_brilliance", 0.7f },
        { "u_at_level", 0.3f }, { "l_on", 0.0f }, { "lfo_rate", 4.8f }, { "lfo_pitch", 0.1f }, { "lfo_delay", 1.0f },
        { "at_vibrato", 0.5f }, { "fx_mode", 1.0f }, { "fx_depth", 0.3f } }));

    bank.push_back (make ("Analog Ensemble", "Strings", {
        { "u_saw", 1.0f }, { "u_lpf_cutoff", 2400.0f }, { "u_hpf_cutoff", 220.0f }, { "u_aeg_attack", 0.4f },
        { "u_aeg_sustain", 0.95f }, { "u_aeg_release", 1.8f }, { "u_drift", 0.5f },
        { "l_saw", 1.0f }, { "l_tune", 0.0f }, { "l_fine", -7.0f }, { "l_lpf_cutoff", 2000.0f }, { "l_hpf_cutoff", 180.0f },
        { "l_aeg_attack", 0.5f }, { "l_aeg_release", 2.0f }, { "l_drift", 0.5f }, { "l_volume", 0.75f },
        { "u_pan", 0.35f }, { "l_pan", -0.35f }, { "detune", 14.0f },
        { "fx_mode", 1.0f }, { "fx_rate", 0.55f }, { "fx_depth", 0.9f } }));

    bank.push_back (make ("Cello Section", "Strings", {
        { "u_saw", 1.0f }, { "u_feet", 0.0f }, { "u_lpf_cutoff", 900.0f }, { "u_lpf_res", 0.2f }, { "u_key_track", 0.8f },
        { "u_feg_al", 0.4f }, { "u_feg_attack", 0.3f }, { "u_feg_decay", 1.0f }, { "u_feg_amount", 0.3f },
        { "u_aeg_attack", 0.25f }, { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.8f }, { "u_at_brilliance", 0.5f },
        { "u_at_level", 0.25f }, { "l_on", 0.0f }, { "lfo_rate", 5.2f }, { "lfo_pitch", 0.1f }, { "lfo_delay", 0.6f },
        { "at_vibrato", 0.6f }, { "fx_mode", 1.0f }, { "fx_depth", 0.4f } }));

    bank.push_back (make ("Polar Drift", "Pads", {
        { "u_saw", 0.5f }, { "u_pulse", 0.6f }, { "u_pwm_depth", 0.6f }, { "u_pwm_rate", 0.2f }, { "u_drift", 0.8f },
        { "u_lpf_cutoff", 1100.0f }, { "u_lpf_res", 0.35f }, { "u_aeg_attack", 2.5f }, { "u_aeg_release", 4.0f },
        { "u_feg_il", -0.5f }, { "u_feg_al", 0.4f }, { "u_feg_attack", 4.0f }, { "u_feg_decay", 5.0f }, { "u_feg_amount", 0.4f },
        { "l_saw", 0.0f }, { "l_sine", 0.6f }, { "l_tri", 0.5f }, { "l_feet", 0.0f }, { "l_aeg_attack", 3.0f },
        { "l_aeg_release", 4.5f }, { "l_volume", 0.5f },
        { "lfo_wave", 1.0f }, { "lfo_rate", 0.25f }, { "lfo_filter", 0.35f }, { "fx_mode", 1.0f }, { "fx_rate", 0.2f },
        { "fx_depth", 1.0f } }));

    bank.push_back (make ("Glass Choir", "Pads", {
        { "u_saw", 0.0f }, { "u_sine", 0.8f }, { "u_tri", 0.6f }, { "u_feet", 2.0f }, { "u_aeg_attack", 0.8f },
        { "u_aeg_release", 2.5f }, { "l_saw", 0.0f }, { "l_pulse", 0.7f }, { "l_pw", 15.0f }, { "l_hpf_cutoff", 600.0f },
        { "l_lpf_cutoff", 3500.0f }, { "l_lpf_res", 0.45f }, { "l_aeg_attack", 1.2f }, { "l_aeg_release", 3.0f },
        { "l_volume", 0.45f }, { "ring_mix", 0.25f }, { "ring_freq", 3.0f }, { "ring_amount", 0.5f },
        { "lfo_rate", 5.0f }, { "lfo_pitch", 0.08f }, { "lfo_delay", 1.2f }, { "fx_mode", 1.0f }, { "fx_depth", 0.7f } }));

    bank.push_back (make ("Slow Bloom", "Pads", {
        { "u_saw", 1.0f }, { "u_lpf_cutoff", 300.0f }, { "u_lpf_res", 0.4f }, { "u_feg_il", 0.0f }, { "u_feg_al", 1.0f },
        { "u_feg_attack", 3.5f }, { "u_feg_decay", 4.0f }, { "u_feg_sustain", 0.6f }, { "u_feg_release", 2.5f },
        { "u_feg_amount", 0.6f }, { "u_aeg_attack", 1.8f }, { "u_aeg_release", 3.0f },
        { "l_saw", 0.6f }, { "l_square", 0.4f }, { "l_feet", 0.0f }, { "l_lpf_cutoff", 500.0f }, { "l_aeg_attack", 2.2f },
        { "l_aeg_release", 3.2f }, { "l_volume", 0.5f }, { "detune", 9.0f }, { "fx_mode", 1.0f }, { "fx_depth", 0.6f } }));

    bank.push_back (make ("Breathing Pad (MPE)", "Pads", {
        { "mpe", 1.0f }, { "bend_range", 2.0f },
        { "u_saw", 0.7f }, { "u_pulse", 0.5f }, { "u_pwm_depth", 0.4f }, { "u_lpf_cutoff", 600.0f }, { "u_lpf_res", 0.3f },
        { "u_aeg_attack", 0.6f }, { "u_aeg_release", 2.0f }, { "u_at_brilliance", 0.8f }, { "u_at_level", 0.5f },
        { "u_vel_level", 0.3f }, { "l_saw", 0.0f }, { "l_sine", 0.6f }, { "l_feet", 0.0f }, { "l_aeg_attack", 0.8f },
        { "l_aeg_release", 2.2f }, { "l_at_level", 0.4f }, { "l_volume", 0.5f }, { "fx_mode", 1.0f }, { "fx_depth", 0.6f } }));

    bank.push_back (make ("Siren Lead", "Leads", {
        { "voice_mode", 1.0f }, { "glide_time", 0.08f },
        { "u_saw", 0.7f }, { "u_pulse", 0.7f }, { "u_pw", 25.0f }, { "u_lpf_cutoff", 2400.0f }, { "u_lpf_res", 0.55f },
        { "u_peg_amount", 7.0f }, { "u_peg_attack", 0.001f }, { "u_peg_decay", 0.12f }, { "u_aeg_attack", 0.005f },
        { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.2f }, { "u_at_brilliance", 0.4f }, { "l_on", 0.0f },
        { "lfo_rate", 6.5f }, { "at_vibrato", 0.8f }, { "mw_vibrato", 0.7f }, { "fx_mode", 1.0f }, { "fx_depth", 0.3f } }));

    bank.push_back (make ("Mono Whistle", "Leads", {
        { "voice_mode", 1.0f }, { "glide_time", 0.12f },
        { "u_saw", 0.0f }, { "u_sine", 1.0f }, { "u_tri", 0.3f }, { "u_feet", 2.0f }, { "u_noise", 0.04f },
        { "u_aeg_attack", 0.04f }, { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.15f }, { "u_vel_level", 0.2f },
        { "l_on", 0.0f }, { "lfo_rate", 5.4f }, { "lfo_pitch", 0.14f }, { "lfo_delay", 0.4f }, { "at_vibrato", 0.6f } }));

    bank.push_back (make ("Expressive Lead (MPE)", "Leads", {
        { "mpe", 1.0f },
        { "u_saw", 1.0f }, { "u_square", 0.3f }, { "u_lpf_cutoff", 900.0f }, { "u_lpf_res", 0.4f }, { "u_feg_al", 0.5f },
        { "u_feg_attack", 0.01f }, { "u_feg_decay", 0.5f }, { "u_feg_amount", 0.35f }, { "u_aeg_attack", 0.01f },
        { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.3f }, { "u_at_brilliance", 0.7f }, { "u_at_level", 0.4f },
        { "l_on", 0.0f }, { "lfo_rate", 5.6f }, { "at_vibrato", 0.5f } }));

    bank.push_back (make ("Rubber Bass", "Bass", {
        { "voice_mode", 1.0f }, { "glide_time", 0.04f },
        { "u_feet", 0.0f }, { "u_saw", 0.0f }, { "u_square", 1.0f }, { "u_sub", 0.6f }, { "u_lpf_cutoff", 250.0f },
        { "u_lpf_res", 0.5f }, { "u_feg_al", 1.0f }, { "u_feg_attack", 0.001f }, { "u_feg_decay", 0.18f },
        { "u_feg_amount", 0.55f }, { "u_aeg_attack", 0.001f }, { "u_aeg_decay", 0.4f }, { "u_aeg_sustain", 0.6f },
        { "u_aeg_release", 0.08f }, { "u_vel_brilliance", 0.6f }, { "u_key_track", 0.4f }, { "l_on", 0.0f } }));

    bank.push_back (make ("Sub Pulse", "Bass", {
        { "u_feet", 0.0f }, { "u_saw", 0.0f }, { "u_pulse", 0.8f }, { "u_pw", 22.0f }, { "u_pwm_depth", 0.25f },
        { "u_pwm_rate", 0.6f }, { "u_sub", 0.8f }, { "u_lpf_cutoff", 500.0f }, { "u_lpf_res", 0.2f },
        { "u_aeg_attack", 0.002f }, { "u_aeg_sustain", 0.9f }, { "u_aeg_release", 0.15f }, { "l_on", 0.0f },
        { "voices", 4.0f } }));

    bank.push_back (make ("Chime Piano", "Keys", {
        { "u_saw", 0.0f }, { "u_sine", 1.0f }, { "u_tri", 0.3f }, { "u_aeg_attack", 0.001f }, { "u_aeg_decay", 2.4f },
        { "u_aeg_sustain", 0.1f }, { "u_aeg_release", 0.6f }, { "u_vel_level", 0.9f },
        { "l_saw", 0.0f }, { "l_sine", 0.5f }, { "l_feet", 3.0f }, { "l_aeg_attack", 0.001f }, { "l_aeg_decay", 0.35f },
        { "l_aeg_sustain", 0.0f }, { "l_aeg_release", 0.2f }, { "l_vel_level", 1.0f }, { "l_volume", 0.4f },
        { "ring_mix", 0.15f }, { "ring_freq", 1200.0f }, { "ring_balance", 1.0f }, { "kbd_level_high", -0.3f } }));

    bank.push_back (make ("Velvet EP", "Keys", {
        { "u_saw", 0.0f }, { "u_tri", 0.7f }, { "u_square", 0.2f }, { "u_lpf_cutoff", 1600.0f }, { "u_vel_brilliance", 0.8f },
        { "u_aeg_attack", 0.002f }, { "u_aeg_decay", 1.6f }, { "u_aeg_sustain", 0.3f }, { "u_aeg_release", 0.4f },
        { "u_vel_level", 0.7f }, { "l_on", 0.0f }, { "fx_mode", 2.0f }, { "fx_rate", 3.2f }, { "fx_depth", 0.45f } }));

    bank.push_back (make ("Ring Storm", "FX", {
        { "u_saw", 1.0f }, { "u_noise", 0.2f }, { "u_lpf_cutoff", 3000.0f }, { "u_lpf_res", 0.5f },
        { "u_aeg_attack", 0.5f }, { "u_aeg_release", 2.5f },
        { "ring_mix", 1.0f }, { "ring_freq", 180.0f }, { "ring_attack", 1.5f }, { "ring_decay", 3.0f },
        { "lfo_wave", 5.0f }, { "lfo_rate", 7.0f }, { "lfo_filter", 0.5f }, { "l_on", 0.0f }, { "fx_mode", 1.0f } }));

    bank.push_back (make ("Wind Noise", "FX", {
        { "u_saw", 0.0f }, { "u_noise", 1.0f }, { "u_hpf_cutoff", 200.0f }, { "u_lpf_cutoff", 800.0f }, { "u_lpf_res", 0.75f },
        { "u_key_track", 1.0f }, { "u_aeg_attack", 1.0f }, { "u_aeg_release", 2.0f }, { "l_on", 0.0f },
        { "lfo_rate", 0.3f }, { "lfo_filter", 0.6f }, { "fx_mode", 1.0f }, { "fx_depth", 0.8f } }));

    bank.push_back (make ("Space Drone", "FX", {
        { "u_feet", 0.0f }, { "u_saw", 0.8f }, { "u_sub", 0.5f }, { "u_drift", 1.0f }, { "u_lpf_cutoff", 400.0f },
        { "u_lpf_res", 0.6f }, { "u_aeg_attack", 3.0f }, { "u_aeg_release", 6.0f },
        { "l_saw", 0.0f }, { "l_pulse", 0.8f }, { "l_pwm_depth", 0.9f }, { "l_pwm_rate", 0.1f }, { "l_feet", 2.0f },
        { "l_aeg_attack", 4.0f }, { "l_aeg_release", 7.0f }, { "l_volume", 0.4f },
        { "lfo_wave", 1.0f }, { "lfo_rate", 0.08f }, { "lfo_filter", 0.5f }, { "ring_mix", 0.3f }, { "ring_freq", 0.7f },
        { "fx_mode", 1.0f }, { "fx_rate", 0.1f }, { "fx_depth", 1.0f } }));

    return bank;
}
} // namespace

std::vector<std::string> PresetManager::factoryValidationErrors()
{
    (void) factoryPresets();
    return validationErrors();
}

const std::vector<PresetData>& PresetManager::factoryPresets()
{
    static const std::vector<PresetData> bank = buildFactory();
    return bank;
}

} // namespace oshtro
