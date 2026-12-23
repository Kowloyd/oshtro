// =============================================================================
//  OSHTRO — CS-80 Reincarnation
//  ParameterDefs.h
//
//  Single source of truth for every automatable parameter of the instrument.
//  This header is framework-free (pure C++17): the DSP engine, the preset
//  system, the MIDI CC map, the unit tests, the JUCE AudioProcessorValueTreeState
//  and the GUI layout all derive from the tables declared here.
//
//  Layer parameters are declared ONCE and instantiated twice (Upper "u_",
//  Lower "l_"), which guarantees that both layers have identical, independent
//  signal paths.
// =============================================================================
#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace oshtro
{

enum class ParamKind { Continuous, Choice, Toggle };

enum class ParamUnit { None, Hz, Seconds, Semitones, Cents, Decibels, Percent, Octaves };

// Signature of every X entry:
// X(Enum, "id", "Display Name", "SECTION", Kind, min, max, default, skewCentre, step, Unit, "choice|list")
//   skewCentre : value that sits at the centre of the knob travel (0 or out of
//                range => linear mapping). Mirrors juce::NormalisableRange::setSkewForCentre.
//   step       : 0 => continuous, 1 => integer steps.

#define OSHTRO_GLOBAL_PARAMS(X)                                                                                                   \
    /* ---- GLOBAL CONTROL / OUTPUT ---------------------------------------------------------------------------------------- */ \
    X(MasterVolume,  "master_vol",    "Master Volume",        "OUTPUT",      Continuous, -60.0f,  6.0f,   -6.0f,  -12.0f, 0.0f, Decibels,  "") \
    X(Brilliance,    "brilliance",    "Brilliance",           "OUTPUT",      Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(Resonance,     "resonance",     "Resonance",            "OUTPUT",      Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(Quality,       "quality",       "Quality",              "OUTPUT",      Choice,       0.0f,  2.0f,    1.0f,    0.0f, 1.0f, None,      "1x|2x|4x") \
    /* ---- LAYER MIXER ---------------------------------------------------------------------------------------------------- */ \
    X(LayerBalance,  "balance",       "Layer Balance",        "MIXER",       Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(LayerDetune,   "detune",        "Layer Detune",         "MIXER",       Continuous,   0.0f, 50.0f,    6.0f,   12.0f, 0.0f, Cents,     "") \
    /* ---- LFO (CS-80 "Sub Oscillator") ----------------------------------------------------------------------------------- */ \
    X(LfoWave,       "lfo_wave",      "LFO Waveform",         "LFO",         Choice,       0.0f,  5.0f,    0.0f,    0.0f, 1.0f, None,      "SINE|TRI|SAW UP|SAW DN|SQR|S&H") \
    X(LfoRate,       "lfo_rate",      "LFO Rate",             "LFO",         Continuous,   0.05f, 40.0f,   5.0f,    4.0f, 0.0f, Hz,        "") \
    X(LfoDelay,      "lfo_delay",     "LFO Delay",            "LFO",         Continuous,   0.0f,  5.0f,    0.0f,    1.0f, 0.0f, Seconds,   "") \
    X(LfoDepth,      "lfo_depth",     "LFO Depth",            "LFO",         Continuous,   0.0f,  1.0f,    1.0f,    0.0f, 0.0f, Percent,   "") \
    X(LfoPitch,      "lfo_pitch",     "LFO to Pitch",         "LFO",         Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(LfoFilter,     "lfo_filter",    "LFO to Filter",        "LFO",         Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(LfoAmp,        "lfo_amp",       "LFO to Amplitude",     "LFO",         Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(LfoSync,       "lfo_sync",      "LFO Sync",             "LFO",         Choice,       0.0f,  1.0f,    0.0f,    0.0f, 1.0f, None,      "FREE|KEY") \
    /* ---- RING MODULATOR ------------------------------------------------------------------------------------------------- */ \
    X(RingAmount,    "ring_amount",   "Ring Amount",          "RING MOD",    Continuous,   0.0f,  1.0f,    1.0f,    0.0f, 0.0f, Percent,   "") \
    X(RingFreq,      "ring_freq",     "Ring Frequency",       "RING MOD",    Continuous,   0.1f, 2000.0f, 30.0f,   60.0f, 0.0f, Hz,        "") \
    X(RingBalance,   "ring_balance",  "Ring Balance",         "RING MOD",    Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(RingMix,       "ring_mix",      "Ring Mix",             "RING MOD",    Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(RingAttack,    "ring_attack",   "Ring Attack",          "RING MOD",    Continuous,   0.0f, 10.0f,    0.0f,    1.0f, 0.0f, Seconds,   "") \
    X(RingDecay,     "ring_decay",    "Ring Decay",           "RING MOD",    Continuous,   0.01f,10.0f,   10.0f,    2.0f, 0.0f, Seconds,   "") \
    /* ---- KEYBOARD CONTROL (CS-80 [9] [10]) ------------------------------------------------------------------------------ */ \
    X(KbdBrillLow,   "kbd_brill_low", "Key Brilliance Low",   "KEY CONTROL", Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(KbdBrillHigh,  "kbd_brill_high","Key Brilliance High",  "KEY CONTROL", Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(KbdLevelLow,   "kbd_level_low", "Key Level Low",        "KEY CONTROL", Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(KbdLevelHigh,  "kbd_level_high","Key Level High",       "KEY CONTROL", Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    /* ---- CHORUS / TREMOLO (CS-80 [15]) ---------------------------------------------------------------------------------- */ \
    X(FxMode,        "fx_mode",       "Chorus/Tremolo",       "CHORUS",      Choice,       0.0f,  2.0f,    0.0f,    0.0f, 1.0f, None,      "OFF|CHORUS|TREM") \
    X(FxRate,        "fx_rate",       "Chorus Speed",         "CHORUS",      Continuous,   0.05f, 10.0f,   0.6f,    1.0f, 0.0f, Hz,        "") \
    X(FxDepth,       "fx_depth",      "Chorus Depth",         "CHORUS",      Continuous,   0.0f,  1.0f,    0.5f,    0.0f, 0.0f, Percent,   "") \
    /* ---- PERFORMANCE ---------------------------------------------------------------------------------------------------- */ \
    X(VoiceMode,     "voice_mode",    "Voice Mode",           "PERFORMANCE", Choice,       0.0f,  2.0f,    0.0f,    0.0f, 1.0f, None,      "POLY|MONO|UNI") \
    X(Voices,        "voices",        "Voices",               "PERFORMANCE", Continuous,   1.0f, 16.0f,    8.0f,    0.0f, 1.0f, None,      "") \
    X(UnisonDetune,  "unison_detune", "Unison Detune",        "PERFORMANCE", Continuous,   0.0f, 50.0f,   12.0f,    0.0f, 0.0f, Cents,     "") \
    X(GlideTime,     "glide_time",    "Glide Time",           "PERFORMANCE", Continuous,   0.0f,  5.0f,    0.0f,    0.5f, 0.0f, Seconds,   "") \
    X(GlideMode,     "glide_mode",    "Glide Mode",           "PERFORMANCE", Choice,       0.0f,  1.0f,    0.0f,    0.0f, 1.0f, None,      "PORTA|GLISS") \
    X(BendRange,     "bend_range",    "Bend Range",           "PERFORMANCE", Continuous,   0.0f, 24.0f,    2.0f,    0.0f, 1.0f, Semitones, "") \
    X(AtVibrato,     "at_vibrato",    "Aftertouch Vibrato",   "PERFORMANCE", Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(MwVibrato,     "mw_vibrato",    "Mod Wheel Vibrato",    "PERFORMANCE", Continuous,   0.0f,  1.0f,    0.5f,    0.0f, 0.0f, Percent,   "") \
    /* ---- MPE (MIDI Polyphonic Expression, lower zone: master channel 1, member channels 2-16) --------------------------- */ \
    X(Mpe,           "mpe",           "MPE",                  "PERFORMANCE", Toggle,       0.0f,  1.0f,    0.0f,    0.0f, 1.0f, None,      "OFF|ON")

#define OSHTRO_LAYER_PARAMS(X)                                                                                                    \
    /* ---- LAYER --------------------------------------------------------------------------------------------------------- */  \
    X(On,            "on",            "On",                   "LAYER",       Toggle,       0.0f,  1.0f,    1.0f,    0.0f, 1.0f, None,      "OFF|ON") \
    X(Volume,        "volume",        "Volume",               "MIXER",       Continuous,   0.0f,  1.0f,    0.8f,    0.0f, 0.0f, Percent,   "") \
    X(Pan,           "pan",           "Pan",                  "MIXER",       Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    /* ---- OSCILLATOR ---------------------------------------------------------------------------------------------------- */  \
    X(Feet,          "feet",          "Feet",                 "OSCILLATOR",  Choice,       0.0f,  3.0f,    1.0f,    0.0f, 1.0f, None,      "16'|8'|4'|2'") \
    X(Tune,          "tune",          "Tune",                 "OSCILLATOR",  Continuous, -12.0f, 12.0f,    0.0f,    0.0f, 1.0f, Semitones, "") \
    X(Fine,          "fine",          "Fine",                 "OSCILLATOR",  Continuous, -50.0f, 50.0f,    0.0f,    0.0f, 0.0f, Cents,     "") \
    X(Drift,         "drift",         "Drift",                "OSCILLATOR",  Continuous,   0.0f,  1.0f,    0.25f,   0.0f, 0.0f, Percent,   "") \
    X(PulseWidth,    "pw",            "Pulse Width",          "OSCILLATOR",  Continuous,   5.0f, 95.0f,   50.0f,    0.0f, 0.0f, Percent,   "") \
    X(PwmRate,       "pwm_rate",      "PWM Speed",            "OSCILLATOR",  Continuous,   0.05f, 20.0f,   4.0f,    2.0f, 0.0f, Hz,        "") \
    X(PwmDepth,      "pwm_depth",     "PWM Depth",            "OSCILLATOR",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    /* ---- WAVE MIXER ---------------------------------------------------------------------------------------------------- */  \
    X(SawLevel,      "saw",           "Sawtooth",             "WAVE MIXER",  Continuous,   0.0f,  1.0f,    1.0f,    0.0f, 0.0f, Percent,   "") \
    X(SquareLevel,   "square",        "Square",               "WAVE MIXER",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(PulseLevel,    "pulse",         "Pulse",                "WAVE MIXER",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(TriLevel,      "tri",           "Triangle",             "WAVE MIXER",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(SineLevel,     "sine",          "Sine",                 "WAVE MIXER",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(SubLevel,      "sub",           "Sub Osc",              "WAVE MIXER",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(NoiseLevel,    "noise",         "Noise",                "WAVE MIXER",  Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    /* ---- FILTERS (CS-80: 12 dB HPF -> 12 dB LPF) ------------------------------------------------------------------------ */  \
    X(HpfCutoff,     "hpf_cutoff",    "HPF Cutoff",           "FILTERS",     Continuous,  20.0f, 10000.0f, 20.0f, 400.0f, 0.0f, Hz,        "") \
    X(HpfRes,        "hpf_res",       "HPF Resonance",        "FILTERS",     Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(LpfCutoff,     "lpf_cutoff",    "LPF Cutoff",           "FILTERS",     Continuous,  20.0f, 20000.0f, 8000.0f, 1000.0f, 0.0f, Hz,     "") \
    X(LpfRes,        "lpf_res",       "LPF Resonance",        "FILTERS",     Continuous,   0.0f,  1.0f,    0.1f,    0.0f, 0.0f, Percent,   "") \
    X(KeyTrack,      "key_track",     "Key Tracking",         "FILTERS",     Continuous,   0.0f,  1.0f,    0.5f,    0.0f, 0.0f, Percent,   "") \
    /* ---- FILTER ENVELOPE (CS-80 IL / AL / A / D / R + sustain + amount) ------------------------------------------------- */  \
    X(FegInitial,    "feg_il",        "FEG Initial Level",    "FILTER ENV",  Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(FegAttackLvl,  "feg_al",        "FEG Attack Level",     "FILTER ENV",  Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(FegAttack,     "feg_attack",    "FEG Attack",           "FILTER ENV",  Continuous,   0.001f,10.0f,   0.01f,   0.5f, 0.0f, Seconds,   "") \
    X(FegDecay,      "feg_decay",     "FEG Decay",            "FILTER ENV",  Continuous,   0.001f,10.0f,   0.5f,    0.7f, 0.0f, Seconds,   "") \
    X(FegSustain,    "feg_sustain",   "FEG Sustain",          "FILTER ENV",  Continuous,  -1.0f,  1.0f,    0.0f,    0.0f, 0.0f, None,      "") \
    X(FegRelease,    "feg_release",   "FEG Release",          "FILTER ENV",  Continuous,   0.001f,10.0f,   0.4f,    0.7f, 0.0f, Seconds,   "") \
    X(FegAmount,     "feg_amount",    "FEG Amount",           "FILTER ENV",  Continuous,   0.0f,  1.0f,    0.5f,    0.0f, 0.0f, Percent,   "") \
    /* ---- PITCH ENVELOPE ------------------------------------------------------------------------------------------------ */  \
    X(PegAmount,     "peg_amount",    "PEG Amount",           "PITCH ENV",   Continuous, -24.0f, 24.0f,    0.0f,    0.0f, 0.0f, Semitones, "") \
    X(PegAttack,     "peg_attack",    "PEG Attack",           "PITCH ENV",   Continuous,   0.001f,10.0f,   0.001f,  0.5f, 0.0f, Seconds,   "") \
    X(PegDecay,      "peg_decay",     "PEG Decay",            "PITCH ENV",   Continuous,   0.001f,10.0f,   0.3f,    0.7f, 0.0f, Seconds,   "") \
    X(PegSustain,    "peg_sustain",   "PEG Sustain",          "PITCH ENV",   Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "") \
    X(PegRelease,    "peg_release",   "PEG Release",          "PITCH ENV",   Continuous,   0.001f,10.0f,   0.3f,    0.7f, 0.0f, Seconds,   "") \
    /* ---- AMPLITUDE ENVELOPE -------------------------------------------------------------------------------------------- */  \
    X(AegAttack,     "aeg_attack",    "AEG Attack",           "AMP ENV",     Continuous,   0.001f,10.0f,   0.005f,  0.5f, 0.0f, Seconds,   "") \
    X(AegDecay,      "aeg_decay",     "AEG Decay",            "AMP ENV",     Continuous,   0.001f,10.0f,   0.5f,    0.7f, 0.0f, Seconds,   "") \
    X(AegSustain,    "aeg_sustain",   "AEG Sustain",          "AMP ENV",     Continuous,   0.0f,  1.0f,    0.8f,    0.0f, 0.0f, Percent,   "") \
    X(AegRelease,    "aeg_release",   "AEG Release",          "AMP ENV",     Continuous,   0.001f,10.0f,   0.4f,    0.7f, 0.0f, Seconds,   "") \
    /* ---- TOUCH RESPONSE (CS-80 [42]-[45]) ------------------------------------------------------------------------------ */  \
    X(VelBrilliance, "vel_brilliance","Initial Brilliance",   "TOUCH",       Continuous,   0.0f,  1.0f,    0.3f,    0.0f, 0.0f, Percent,   "") \
    X(VelLevel,      "vel_level",     "Initial Level",        "TOUCH",       Continuous,   0.0f,  1.0f,    0.5f,    0.0f, 0.0f, Percent,   "") \
    X(AtBrilliance,  "at_brilliance", "After Brilliance",     "TOUCH",       Continuous,   0.0f,  1.0f,    0.2f,    0.0f, 0.0f, Percent,   "") \
    X(AtLevel,       "at_level",      "After Level",          "TOUCH",       Continuous,   0.0f,  1.0f,    0.0f,    0.0f, 0.0f, Percent,   "")

// ---------------------------------------------------------------------------------------------------------------------------
//  Index enumerations
// ---------------------------------------------------------------------------------------------------------------------------
namespace GP   // global parameters
{
#define OSHTRO_ENUM_ENTRY(e, ...) e,
    enum Index : int { OSHTRO_GLOBAL_PARAMS(OSHTRO_ENUM_ENTRY) kCount };
}
namespace LP   // per-layer parameters (offset inside a layer block)
{
    enum Index : int { OSHTRO_LAYER_PARAMS(OSHTRO_ENUM_ENTRY) kCount };
#undef OSHTRO_ENUM_ENTRY
}

enum class Layer : int { Upper = 0, Lower = 1 };
constexpr int kNumLayers = 2;
constexpr int kNumParams = GP::kCount + kNumLayers * LP::kCount;

/** Flat index of a global parameter. */
constexpr int gIndex (GP::Index p) noexcept { return static_cast<int> (p); }
/** Flat index of a layer parameter. */
constexpr int lIndex (Layer layer, LP::Index p) noexcept
{
    return GP::kCount + static_cast<int> (layer) * LP::kCount + static_cast<int> (p);
}

// ---------------------------------------------------------------------------------------------------------------------------
//  Definition records
// ---------------------------------------------------------------------------------------------------------------------------
struct ParamDef
{
    std::string id;          // stable, automation/preset safe identifier, e.g. "u_lpf_cutoff"
    std::string name;        // host-visible name, e.g. "Upper LPF Cutoff"
    std::string shortName;   // label printed under the knob, e.g. "LPF CUTOFF"
    std::string section;     // GUI section
    ParamKind kind;
    float minValue, maxValue, defaultValue;
    float skewCentre;        // see header comment
    float step;
    ParamUnit unit;
    std::vector<std::string> choices;
    int layer;               // -1 global, 0 upper, 1 lower
    int localIndex;          // index inside GP or LP

    /** JUCE-compatible skew factor (1 == linear). */
    float skew() const noexcept;
    /** Plain value -> 0..1, identical to juce::NormalisableRange<float>::convertTo0to1. */
    float toNormalised (float plain) const noexcept;
    /** 0..1 -> plain value, identical to juce::NormalisableRange<float>::convertFrom0to1 (+ snapping). */
    float fromNormalised (float norm) const noexcept;
    /** Clamp + snap to legal value. */
    float snap (float plain) const noexcept;
    bool isBipolar() const noexcept { return minValue < 0.0f && maxValue > 0.0f; }
    /** Knob scale style: "- 0 +" for centred parameters, 0..10 otherwise (a dB volume is not centred). */
    bool showsBipolarScale() const noexcept { return isBipolar() && unit != ParamUnit::Decibels; }
    int numChoices() const noexcept { return static_cast<int> (choices.size()); }
};

/** All parameter definitions, indexed by flat index (0 .. kNumParams-1). */
const std::vector<ParamDef>& parameterDefs();

/** Flat index for an id, or -1. */
int findParameter (const std::string& id);

/** Prefix used for layer parameter ids. */
const char* layerPrefix (Layer layer) noexcept;

/** Human readable value text, e.g. "1.20 kHz", "350 ms", "-6.0 dB", "8'". */
std::string formatValue (const ParamDef& def, float plain, int maxChars = 12);

/** Parse user text ("1.2k", "350 ms", "-6", "8'") into a plain value. Returns false on failure. */
bool parseValue (const ParamDef& def, const std::string& text, float& outPlain);

/** Plain array initialised to defaults. */
std::array<float, kNumParams> defaultParameterValues();

} // namespace oshtro
