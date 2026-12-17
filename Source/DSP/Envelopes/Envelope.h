// =============================================================================
//  OSHTRO — Envelope.h
//
//  One analog-style segment envelope class serves all three generators:
//
//   AEG  : 0  --A--> 1  --D--> S  (hold)  --R--> 0           (classic ADSR)
//   FEG  : IL --A--> AL --D--> S  (hold)  --R--> IL          (CS-80 IL/AL EG)
//   PEG  : 0  --A--> 1  --D--> S  (hold)  --R--> 0           (scaled by amount)
//
//  Segments follow RC-like exponential curves computed incrementally (one
//  multiply per sample, no transcendental calls in the audio loop). Every
//  segment has an exact, sample-rate independent duration, so a "500 ms"
//  setting means the same at 44.1 kHz and 192 kHz.
// =============================================================================
#pragma once

#include "../Utilities/DspMath.h"

namespace oshtro::dsp
{

struct EnvelopeSettings
{
    float initialLevel = 0.0f;   // value at note-on (FEG: IL)
    float attackLevel  = 1.0f;   // peak of the attack segment (FEG: AL)
    float attack  = 0.005f;      // seconds
    float decay   = 0.3f;        // seconds
    float sustain = 0.8f;        // level held while the key is down
    float release = 0.3f;        // seconds
    float releaseLevel = 0.0f;   // level reached at the end of the release (FEG: IL)
};

class Envelope
{
public:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    /** @param resetOnTrigger true: value jumps to initialLevel on note-on (FEG/PEG).
                              false: attack starts from the current value (AEG, click-free retrigger). */
    void prepare (float newSampleRate, bool resetOnTrigger, float attackCurve = 1.6f, float decayCurve = 4.0f) noexcept
    {
        sampleRate = newSampleRate;
        resetToInitial = resetOnTrigger;
        attackK = attackCurve;
        decayK = decayCurve;
        sustainCoeff = 1.0f - std::exp (-1.0f / (0.005f * sampleRate));
        reset();
    }

    void reset() noexcept { stage = Stage::Idle; value = settings.releaseLevel; }

    void setSettings (const EnvelopeSettings& s) noexcept { settings = s; }
    const EnvelopeSettings& getSettings() const noexcept { return settings; }

    void noteOn() noexcept
    {
        if (resetToInitial || stage == Stage::Idle)
            value = resetToInitial ? settings.initialLevel : value;
        startSegment (Stage::Attack, value, settings.attack, attackK);
    }

    void noteOff() noexcept
    {
        if (stage == Stage::Idle || stage == Stage::Release) return;
        startSegment (Stage::Release, value, settings.release, decayK);
    }

    inline float next() noexcept
    {
        switch (stage)
        {
            case Stage::Idle:
                value = settings.releaseLevel;
                break;

            case Stage::Attack:
                if (advance (settings.attackLevel))
                    startSegment (Stage::Decay, settings.attackLevel, settings.decay, decayK);
                break;

            case Stage::Decay:
                if (advance (settings.sustain))
                    stage = Stage::Sustain;
                break;

            case Stage::Sustain:
                // follow sustain-knob changes smoothly (~5 ms)
                value += (settings.sustain - value) * sustainCoeff;
                break;

            case Stage::Release:
                if (advance (settings.releaseLevel))
                {
                    stage = Stage::Idle;
                    value = settings.releaseLevel;
                }
                break;
        }
        return value;
    }

    Stage getStage() const noexcept { return stage; }
    bool isActive() const noexcept { return stage != Stage::Idle; }
    float getValue() const noexcept { return value; }

private:
    void startSegment (Stage s, float from, float seconds, float k) noexcept
    {
        stage = s;
        segStart = from;
        segLength = std::max (1.0f, seconds * sampleRate);
        segPos = 0.0f;
        curveK = k;
        curveU = 1.0f;
        curveMul = std::exp (-k / segLength);
        curveNorm = 1.0f / (1.0f - std::exp (-k));
    }

    /** Move along the current segment towards `target`; returns true when finished. */
    inline bool advance (float target) noexcept
    {
        segPos += 1.0f;
        curveU *= curveMul;
        if (segPos >= segLength)
        {
            value = target;
            return true;
        }
        const float shape = (1.0f - curveU) * curveNorm;
        value = segStart + (target - segStart) * shape;
        return false;
    }

    EnvelopeSettings settings;
    Stage stage = Stage::Idle;
    float sampleRate = 48000.0f;
    bool resetToInitial = false;
    float attackK = 1.6f, decayK = 4.0f, sustainCoeff = 0.004f;

    float value = 0.0f;
    float segStart = 0.0f, segLength = 1.0f, segPos = 0.0f;
    float curveK = 1.0f, curveU = 1.0f, curveMul = 1.0f, curveNorm = 1.0f;
};

} // namespace oshtro::dsp
