// =============================================================================
//  OSHTRO — Voice.cpp
// =============================================================================
#include "Voice.h"

namespace oshtro::dsp
{
namespace
{
constexpr float kVoiceGain = 0.5f;    // headroom: 16 voices x 2 layers stay well below clipping
}

void Voice::prepare (float newSampleRate, int oversampling, int voiceIndex)
{
    sampleRate = newSampleRate;
    index = voiceIndex;
    rng.seed (0xA5A5u + 7919u * static_cast<uint32_t> (voiceIndex + 1));
    const float controlRate = sampleRate / static_cast<float> (kControlInterval);

    for (int l = 0; l < 2; ++l)
    {
        auto& lv = layers[l];
        lv.drift.prepare (controlRate, 0x51u + static_cast<uint32_t> (voiceIndex * 2 + l) * 104729u);
        lv.aeg.prepare (sampleRate, false, 1.6f, 4.0f);
        lv.feg.prepare (controlRate, true, 1.6f, 4.0f);
        lv.peg.prepare (controlRate, true, 1.6f, 4.0f);
    }
    setOversampling (oversampling);
    reset();
}

void Voice::setOversampling (int factor)
{
    os = factor >= 4 ? 4 : (factor >= 2 ? 2 : 1);
    for (auto& lv : layers)
    {
        lv.decimator.setFactor (os);
        lv.hpf.reset();
        lv.lpf.reset();
        lv.snapNext = true;
    }
}

void Voice::reset()
{
    active = false;
    stealing = false;
    gate = sustained = false;
    stealGain = 1.0f;
    for (auto& lv : layers)
    {
        lv.aeg.reset(); lv.feg.reset(); lv.peg.reset();
        lv.hpf.reset(); lv.lpf.reset(); lv.decimator.reset();
        lv.snapNext = true;
        lv.gain = 0.0f;
    }
}

float Voice::getLevel() const noexcept
{
    return std::max (layers[0].aeg.getValue(), layers[1].aeg.getValue()) * stealGain;
}

// -----------------------------------------------------------------------------------------------------------------------
void Voice::start (int newNote, float newVelocity, float glideFromNote, bool legato, float newUnisonCents,
                   float newUnisonPan, const ControlContext& ctx, int samplesUntilTick, unsigned long long ageStamp)
{
    const bool wasActive = active && ! stealing;

    note = newNote;
    targetNote = static_cast<float> (newNote);
    velocity = std::clamp (newVelocity, 0.0f, 1.0f);
    unisonCents = newUnisonCents;
    unisonPan = newUnisonPan;
    age = ageStamp;

    if (! legato || ! wasActive)
    {
        currentNote = (glideFromNote >= 0.0f && ctx.glideTime > 0.0005f) ? glideFromNote : targetNote;

        const float startPhase = rng.nextUnipolar();   // free-running analog VCOs: random phase per note
        for (int l = 0; l < 2; ++l)
        {
            auto& lv = layers[l];
            lv.aeg.setSettings (ctx.layer[l].aeg);
            lv.feg.setSettings (ctx.layer[l].feg);
            lv.peg.setSettings (ctx.layer[l].peg);
            if (! wasActive)
            {
                lv.osc.reset (startPhase + 0.37f * static_cast<float> (l), rng.nextU32());
                lv.hpf.reset();
                lv.lpf.reset();
                lv.decimator.reset();
                lv.snapNext = true;
            }
            lv.aeg.noteOn();
            lv.feg.noteOn();
            lv.peg.noteOn();
        }
        lfoFade = ctx.lfoDelaySeconds > 0.001f ? 0.0f : 1.0f;
        if (! wasActive)
        {
            const float poly = ctx.polyPressure != nullptr ? ctx.polyPressure[note & 127] : 0.0f;
            pressure = std::max (ctx.channelPressure, poly);
        }
        mpeBend = 0.0f;
        mpeTimbreOctaves = 0.0f;
    }

    active = true;
    stealing = false;
    stealGain = 1.0f;
    gate = true;
    sustained = false;

    controlTick (ctx, std::max (1, samplesUntilTick));
}

void Voice::release()
{
    gate = false;
    sustained = false;
    for (auto& lv : layers)
    {
        lv.aeg.noteOff();
        lv.feg.noteOff();
        lv.peg.noteOff();
    }
}

void Voice::steal()
{
    if (! active) return;
    stealing = true;
    stealStep = 1.0f / std::max (1.0f, 0.003f * sampleRate);   // 3 ms fade-out
}

// -----------------------------------------------------------------------------------------------------------------------
void Voice::controlTick (const ControlContext& ctx, int rampSamples)
{
    if (! active) return;

    // ---- glide (portamento / glissando), constant-time in the semitone domain
    if (ctx.glideTime > 0.0005f)
    {
        const float coeff = 1.0f - std::exp (-1.0f / (ctx.glideTime * 0.25f * ctx.controlRate));
        currentNote += (targetNote - currentNote) * coeff;
        if (std::abs (targetNote - currentNote) < 1.0e-4f) currentNote = targetNote;
    }
    else
    {
        currentNote = targetNote;
    }

    // ---- aftertouch (poly pressure wins over channel pressure when larger), ~10 ms smoothing
    const float poly = ctx.polyPressure != nullptr ? ctx.polyPressure[note & 127] : 0.0f;
    float targetPressure = std::max (ctx.channelPressure, poly);

    // ---- MPE: per-note bend / pressure / timbre from this voice's member channel
    const bool memberChannel = ctx.mpe && channel >= 2 && channel <= 16 && ctx.mpeBendSemis != nullptr;
    if (memberChannel)
    {
        mpeBend = ctx.mpeBendSemis[channel];
        targetPressure = std::max (targetPressure, ctx.mpePressure[channel]);
        mpeTimbreOctaves = (ctx.mpeTimbre[channel] - 0.5f) * 3.0f;   // CC74 64 = neutral, +-1.5 octaves
    }
    else
    {
        mpeBend = 0.0f;
        mpeTimbreOctaves = 0.0f;
    }
    pressure += (targetPressure - pressure) * (1.0f - std::exp (-1.0f / (0.010f * ctx.controlRate)));

    // ---- delayed LFO onset (CS-80 style vibrato delay)
    if (lfoFade < 1.0f)
        lfoFade = std::min (1.0f, lfoFade + 1.0f / std::max (1.0f, ctx.lfoDelaySeconds * ctx.controlRate));

    controlTickLayer (0, ctx, rampSamples);
    controlTickLayer (1, ctx, rampSamples);
}

void Voice::controlTickLayer (int l, const ControlContext& ctx, int rampSamples)
{
    const LayerControl& lc = ctx.layer[l];
    LayerVoice& lv = layers[l];

    lv.aeg.setSettings (lc.aeg);
    lv.feg.setSettings (lc.feg);
    lv.peg.setSettings (lc.peg);

    const float fegValue = lv.feg.next();
    const float pegValue = lv.peg.next();
    const float driftCents = lv.drift.next (lc.drift);
    const float lfo = ctx.lfoValue * lfoFade;

    // ---- pitch
    const float playedNote = ctx.glissando ? std::round (currentNote) : currentNote;
    const float vibratoSemis = lfo * (ctx.lfoPitchSemis + ctx.vibratoWheelSemis + pressure * ctx.vibratoPressureAmount);
    const float semis = playedNote + lc.semitoneOffset + ctx.pitchBendSemis + mpeBend + pegValue * lc.pegSemitones + vibratoSemis
                      + (driftCents + unisonCents) * 0.01f;
    const float dtTarget = std::min (0.45f, midiNoteToHz (semis) / ctx.oversampledRate);

    // ---- filters
    const float keyRel = currentNote - 60.0f;
    const float kbdOct = keyRel < 0.0f ? ctx.kbdBrillLow * (-keyRel / 36.0f) * 2.0f
                                       : ctx.kbdBrillHigh * (keyRel / 36.0f) * 2.0f;
    const float commonOct = fegValue * lc.fegOctaves + lfo * ctx.lfoFilterOctaves + lc.keyTrack * keyRel / 12.0f;
    const float lpfOct = commonOct + ctx.brillianceOctaves + kbdOct + mpeTimbreOctaves
                       + lc.velBrilliance * 3.0f * (velocity - 1.0f) + lc.atBrilliance * 3.0f * pressure;
    const float hpfOct = commonOct;

    const float lpfHz = std::clamp (lc.lpfHz * std::exp2 (std::clamp (lpfOct, -12.0f, 12.0f)), 10.0f, 40000.0f);
    const float hpfHz = std::clamp (lc.hpfHz * std::exp2 (std::clamp (hpfOct, -12.0f, 12.0f)), 10.0f, 40000.0f);

    const float gLTarget = AnalogSVF::computeG (lpfHz, ctx.oversampledRate);
    const float gHTarget = AnalogSVF::computeG (hpfHz, ctx.oversampledRate);
    const float kLTarget = AnalogSVF::computeK (lc.lpfRes + ctx.resonanceOffset * 0.5f);
    const float kHTarget = AnalogSVF::computeK (lc.hpfRes + ctx.resonanceOffset * 0.5f);

    // ---- amplitude (VCA level, touch response, keyboard level, LFO tremolo)
    const float kbdLevelDb = keyRel < 0.0f ? ctx.kbdLevelLow * (-keyRel / 36.0f) * 12.0f
                                           : ctx.kbdLevelHigh * (keyRel / 36.0f) * 12.0f;
    const float velDb = -lc.velLevel * (1.0f - velocity) * 30.0f;
    const float lfoAmp = 1.0f - ctx.lfoAmpDepth * 0.5f * (1.0f - lfo);
    const float gainTarget = dbToGain (std::clamp (kbdLevelDb + velDb, -60.0f, 12.0f))
                           * (1.0f + lc.atLevel * pressure) * lfoAmp * lc.volume * kVoiceGain;

    panGains (lc.pan + unisonPan, lv.panL, lv.panR);

    // ---- ramps
    const int n = std::max (1, rampSamples);
    const float invOs = 1.0f / static_cast<float> (n * os);
    if (lv.snapNext)
    {
        lv.dt = dtTarget; lv.pw = lc.pulseWidth;
        lv.gH = gHTarget; lv.kH = kHTarget; lv.gL = gLTarget; lv.kL = kLTarget;
        lv.gain = gainTarget;
        lv.dtStep = lv.pwStep = lv.gHStep = lv.kHStep = lv.gLStep = lv.kLStep = lv.gainStep = 0.0f;
        lv.snapNext = false;
    }
    else
    {
        lv.dtStep = (dtTarget - lv.dt) * invOs;
        lv.pwStep = (lc.pulseWidth - lv.pw) * invOs;
        lv.gHStep = (gHTarget - lv.gH) * invOs;
        lv.kHStep = (kHTarget - lv.kH) * invOs;
        lv.gLStep = (gLTarget - lv.gL) * invOs;
        lv.kLStep = (kLTarget - lv.kL) * invOs;
        lv.gainStep = (gainTarget - lv.gain) / static_cast<float> (n);
    }
}

// -----------------------------------------------------------------------------------------------------------------------
void Voice::render (float* upL, float* upR, float* loL, float* loR, int numSamples, const ControlContext& ctx)
{
    if (! active) return;

    const float stealStart = stealGain;
    float* outs[2][2] = { { upL, upR }, { loL, loR } };

    for (int l = 0; l < 2; ++l)
    {
        stealGain = stealStart;
        if (ctx.layer[l].on)
            renderLayer (l, outs[l][0], outs[l][1], numSamples, ctx);
        else
            for (int i = 0; i < numSamples; ++i) layers[l].aeg.next();   // keep envelopes in time
    }

    if (stealing)
    {
        stealGain = std::max (0.0f, stealStart - stealStep * static_cast<float> (numSamples));
        if (stealGain <= 0.0f) { reset(); return; }
    }

    bool anyActive = false;
    for (int l = 0; l < 2; ++l)
        anyActive = anyActive || layers[l].aeg.isActive();
    if (! anyActive) reset();
}

void Voice::renderLayer (int l, float* outL, float* outR, int numSamples, const ControlContext& ctx)
{
    LayerVoice& lv = layers[l];
    const OscMix& mix = ctx.layer[l].mix;
    float osBuf[Decimator::kMaxFactor];
    float sg = stealGain;

    for (int i = 0; i < numSamples; ++i)
    {
        const float env = lv.aeg.next();

        for (int o = 0; o < os; ++o)
        {
            lv.dt += lv.dtStep;  lv.pw += lv.pwStep;
            lv.gH += lv.gHStep;  lv.kH += lv.kHStep;
            lv.gL += lv.gLStep;  lv.kL += lv.kLStep;

            float filtered, sine;
            lv.osc.process (lv.dt, lv.pw, mix, filtered, sine);
            float y = lv.hpf.process (filtered, lv.gH, lv.kH, AnalogSVF::Mode::HighPass);
            y = lv.lpf.process (y, lv.gL, lv.kL, AnalogSVF::Mode::LowPass);
            osBuf[o] = y + sine;   // CS-80: the sine bypasses the VCF
        }

        float s = lv.decimator.process (osBuf);
        lv.gain += lv.gainStep;
        if (stealing) sg = std::max (0.0f, sg - stealStep);
        s *= env * lv.gain * sg;

        outL[i] += s * lv.panL;
        outR[i] += s * lv.panR;
    }
}

} // namespace oshtro::dsp
