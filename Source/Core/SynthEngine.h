// =============================================================================
//  OSHTRO — SynthEngine.h
//
//  Framework-independent heart of the instrument. Owns the voice pool, the
//  global modulation sources, the ring modulator, the layer mixer, the
//  chorus/tremolo and the output stage.
//
//  Threading contract (identical to a JUCE AudioProcessor):
//    prepare()           : message thread, may allocate
//    setParameters()     : audio thread, once per block, no allocation
//    process()           : audio thread, no allocation, no locks
//    getActiveVoices()   : any thread (atomic)
// =============================================================================
#pragma once

#include "../DSP/Modulation/ChorusTremolo.h"
#include "../DSP/Modulation/LFO.h"
#include "../DSP/Modulation/RingModulator.h"
#include "../DSP/Voices/Voice.h"
#include "../Parameters/ParameterDefs.h"
#include "MidiEvent.h"

#include <array>
#include <atomic>
#include <vector>

namespace oshtro
{

enum class VoiceMode { Poly = 0, Mono = 1, Unison = 2 };

class SynthEngine
{
public:
    static constexpr int kPoolSize = dsp::kMaxVoices + 4;   // 4 spare voices fade out stolen notes click-free

    SynthEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Plain-value parameter array (kNumParams entries). Call once per block before process(). */
    void setParameters (const float* plainValues) noexcept;

    /** Render `numSamples` stereo samples (overwrites the buffers). Events must be sorted by sampleOffset. */
    void process (float* left, float* right, int numSamples, const MidiEvent* events, int numEvents) noexcept;

    // ---- direct performance API (used by tests; the plugin goes through MidiEvent)
    /** channel: MIDI channel 1..16 (relevant only in MPE mode). */
    void noteOn (int note, float velocity, int channel = 1) noexcept;
    /** channel <= 0 releases the note on every channel. */
    void noteOff (int note, int channel = 0) noexcept;
    void allNotesOff() noexcept;
    void allSoundOff() noexcept;

    // ---- introspection
    int getActiveVoices() const noexcept { return activeVoices.load (std::memory_order_relaxed); }
    int getOversamplingFactor() const noexcept { return oversampling; }
    double getSampleRate() const noexcept { return sampleRate; }
    float getModWheel() const noexcept { return modWheelTarget; }
    bool isSustainPedalDown() const noexcept { return sustainPedal; }
    const dsp::Voice& getVoice (int i) const noexcept { return voices[(size_t) i]; }
    float getSmoothedParameter (int index) const noexcept { return smoothed[(size_t) index]; }

private:
    void handleEvent (const MidiEvent& e) noexcept;
    void controlUpdate() noexcept;
    void buildContext() noexcept;
    void renderVoices (int start, int length) noexcept;
    void applyOversampling() noexcept;
    void processSubBlock (float* left, float* right, int numSamples, const MidiEvent* events, int numEvents) noexcept;

    // voice allocation
    int findFreeVoice() const noexcept;
    int countPlayingVoices() const noexcept;
    int chooseVoiceToSteal() const noexcept;
    void startPolyNote (int note, float velocity) noexcept;
    void startMonoNote (int note, float velocity, bool legato) noexcept;
    void startUnisonNotes (int note, float velocity, bool legato) noexcept;
    void releaseVoice (dsp::Voice& v) noexcept;
    void pushHeld (int note) noexcept;
    void removeHeld (int note) noexcept;
    int polyphony() const noexcept;
    VoiceMode voiceMode() const noexcept;

    float p (int index) const noexcept { return smoothed[(size_t) index]; }
    float g (GP::Index i) const noexcept { return smoothed[(size_t) gIndex (i)]; }
    float lp (int layer, LP::Index i) const noexcept { return smoothed[(size_t) lIndex (static_cast<Layer> (layer), i)]; }

    double sampleRate = 48000.0;
    int maxBlock = 512;
    int oversampling = 2;
    int pendingOversampling = 2;
    float qualityGain = 1.0f, qualityStep = 0.005f;   // click-free Quality switching
    int tickCounter = 0;
    unsigned long long ageCounter = 0;

    std::array<float, kNumParams> target {};
    std::array<float, kNumParams> smoothed {};
    std::array<bool, kNumParams> isDiscrete {};
    float paramSmoothCoeff = 0.1f;
    bool firstParameterUpdate = true;

    std::array<dsp::Voice, kPoolSize> voices;
    dsp::ControlContext ctx;

    dsp::LFO lfo;
    dsp::SineLFO pwmLfo[2];
    dsp::RingModulator ring;
    dsp::ChorusTremolo chorus;
    dsp::DCBlocker dcL, dcR;
    dsp::OnePoleSmoother masterGain, layerEnable[2], layerBusGain[2];

    std::vector<float> upL, upR, loL, loR;

    // performance state
    float pitchBend = 0.0f, modWheelTarget = 0.0f, modWheel = 0.0f, channelPressure = 0.0f;
    std::array<float, 128> polyPressure {};
    // MPE per member channel (index = MIDI channel 0..16)
    std::array<float, 17> mpeBendSemis {}, mpePressure {}, mpeTimbre {};
    std::array<int, 128> heldChannel {};
    int noteChannel = 1;
    bool mpeOn() const noexcept { return target[(size_t) gIndex (GP::Mpe)] > 0.5f; }
    static constexpr float kMpeBendRange = 48.0f;   // MPE default per-note pitch bend range (semitones)
    bool sustainPedal = false;
    std::array<int, 128> heldStack {};
    std::array<float, 128> heldVelocity {};
    int heldCount = 0;
    float lastNote = -1.0f;
    std::array<int, dsp::kMaxVoices> unisonGroup {};
    int unisonCount = 0;
    int monoVoice = -1;
    VoiceMode lastMode = VoiceMode::Poly;

    std::atomic<int> activeVoices { 0 };
};

} // namespace oshtro
