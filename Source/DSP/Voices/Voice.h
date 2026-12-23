// =============================================================================
//  OSHTRO — Voice.h
//
//  One polyphonic voice = one key = TWO complete layer voices (Upper I and
//  Lower II), exactly like a CS-80 voice card pair. Each layer voice owns its
//  own oscillator, HPF, LPF, three envelopes and decimator, so the two layers
//  are fully independent signal paths that only meet in the layer busses.
//
//  Processing is split in two rates:
//   * control rate (host rate / kControlInterval): pitch, cutoff, PEG, FEG,
//     LFO, glide, aftertouch -> targets that are linearly ramped per sample
//   * audio rate (host rate * oversampling): oscillator + filters, then
//     decimation; AEG and VCA at host rate.
// =============================================================================
#pragma once

#include "../Envelopes/Envelope.h"
#include "../Filters/AnalogSVF.h"
#include "../Oscillators/AnalogOscillator.h"
#include "../Utilities/Decimator.h"
#include "../Utilities/DspMath.h"

namespace oshtro::dsp
{

constexpr int kControlInterval = 8;   // host samples per control tick
constexpr int kMaxVoices = 16;

/** Resolved (smoothed, plain-unit) settings for one layer, refreshed every control tick. */
struct LayerControl
{
    bool on = true;
    float volume = 0.8f, pan = 0.0f;
    float semitoneOffset = 0.0f;           // feet + tune + fine + layer detune
    float drift = 0.25f;
    float pulseWidth = 0.5f;               // includes PWM (computed by the engine per layer)
    OscMix mix;
    float hpfHz = 20.0f, hpfRes = 0.0f, lpfHz = 8000.0f, lpfRes = 0.1f, keyTrack = 0.5f;
    float fegOctaves = 2.5f;               // FEG amount in octaves
    EnvelopeSettings aeg, feg, peg;
    float pegSemitones = 0.0f;
    float velBrilliance = 0.3f, velLevel = 0.5f, atBrilliance = 0.2f, atLevel = 0.0f;
};

/** Everything a voice needs at a control tick. Built once per tick by the engine. */
struct ControlContext
{
    LayerControl layer[2];
    float controlRate = 6000.0f;
    float oversampledRate = 96000.0f;
    // modulation
    float lfoValue = 0.0f;                 // bipolar
    float lfoDelaySeconds = 0.0f;
    float lfoPitchSemis = 0.0f;            // depth already includes master LFO depth
    float lfoFilterOctaves = 0.0f;
    float lfoAmpDepth = 0.0f;
    float vibratoWheelSemis = 0.0f;        // mod wheel * amount (semitones)
    float vibratoPressureAmount = 0.0f;    // aftertouch -> vibrato (semitones at full pressure)
    float pitchBendSemis = 0.0f;
    // global tone
    float brillianceOctaves = 0.0f;
    float resonanceOffset = 0.0f;
    float kbdBrillLow = 0.0f, kbdBrillHigh = 0.0f, kbdLevelLow = 0.0f, kbdLevelHigh = 0.0f;
    // performance
    float glideTime = 0.0f;
    bool glissando = false;
    float channelPressure = 0.0f;
    const float* polyPressure = nullptr;   // 128 entries
    // MPE (lower zone): per member-channel expression, arrays indexed by MIDI channel 0..16
    bool mpe = false;
    const float* mpeBendSemis = nullptr;   // per-note pitch bend in semitones
    const float* mpePressure = nullptr;    // per-note pressure 0..1
    const float* mpeTimbre = nullptr;      // per-note CC74 0..1 (0.5 = neutral)
};

class Voice
{
public:
    void prepare (float sampleRate, int oversampling, int voiceIndex);
    void setOversampling (int factor);
    void reset();

    /** Start (or legato-retarget) a note. */
    void start (int note, float velocity, float glideFromNote, bool legato, float unisonCents, float unisonPan,
                const ControlContext& ctx, int samplesUntilTick, unsigned long long ageStamp);
    void release();
    /** Fast click-free fade, then the voice becomes free (used for voice stealing). */
    void steal();

    /** Recompute control-rate targets; ramp over `rampSamples` host samples. */
    void controlTick (const ControlContext& ctx, int rampSamples);

    /** Add this voice's output to the four layer busses. */
    void render (float* upL, float* upR, float* loL, float* loR, int numSamples, const ControlContext& ctx);

    bool isActive() const noexcept { return active; }
    bool isReleasing() const noexcept { return active && ! gate; }
    bool isStealing() const noexcept { return stealing; }
    int getNote() const noexcept { return note; }
    /** MIDI channel the note arrived on (MPE member channel). */
    void setChannel (int ch) noexcept { channel = ch; }
    int getChannel() const noexcept { return channel; }
    float getTargetNote() const noexcept { return targetNote; }
    unsigned long long getAge() const noexcept { return age; }
    float getLevel() const noexcept;

    // gate / sustain bookkeeping (managed by the engine)
    bool gate = false;
    bool sustained = false;

private:
    struct LayerVoice
    {
        AnalogOscillator osc;
        AnalogDrift drift;
        AnalogSVF hpf, lpf;
        Envelope aeg, feg, peg;
        Decimator decimator;

        // control-rate ramps (per oversampled sample for osc/filter, per host sample for gain)
        float dt = 0.0f, dtStep = 0.0f;
        float pw = 0.5f, pwStep = 0.0f;
        float gH = 0.1f, gHStep = 0.0f, kH = 1.7f, kHStep = 0.0f;
        float gL = 0.5f, gLStep = 0.0f, kL = 1.7f, kLStep = 0.0f;
        float gain = 0.0f, gainStep = 0.0f;
        float panL = 0.7071f, panR = 0.7071f;
        bool snapNext = true;
    };

    void controlTickLayer (int layerIndex, const ControlContext& ctx, int rampSamples);
    void renderLayer (int layerIndex, float* outL, float* outR, int numSamples, const ControlContext& ctx);

    LayerVoice layers[2];
    float sampleRate = 48000.0f;
    int os = 2;
    int index = 0;

    bool active = false;
    bool stealing = false;
    float stealGain = 1.0f, stealStep = 0.0f;
    int note = 60;
    int channel = 1;
    float mpeBend = 0.0f, mpeTimbreOctaves = 0.0f;
    float velocity = 1.0f;
    float currentNote = 60.0f, targetNote = 60.0f;
    float pressure = 0.0f;
    float lfoFade = 1.0f;
    float unisonCents = 0.0f, unisonPan = 0.0f;
    unsigned long long age = 0;
    Random rng;
};

} // namespace oshtro::dsp
