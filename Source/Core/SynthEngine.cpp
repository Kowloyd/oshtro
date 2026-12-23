// =============================================================================
//  OSHTRO — SynthEngine.cpp
// =============================================================================
#include "SynthEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace oshtro
{
using namespace dsp;

namespace
{
constexpr float kFeetSemitones[] = { -12.0f, 0.0f, 12.0f, 24.0f };   // 16' 8' 4' 2'
}

SynthEngine::SynthEngine()
{
    const auto& defs = parameterDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        isDiscrete[i] = defs[i].kind != ParamKind::Continuous || defs[i].step > 0.0f;
    target = defaultParameterValues();
    smoothed = target;
}

// -----------------------------------------------------------------------------------------------------------------------
void SynthEngine::prepare (double newSampleRate, int maxBlockSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    maxBlock = std::max (16, maxBlockSize);

    upL.assign ((size_t) maxBlock, 0.0f);
    upR.assign ((size_t) maxBlock, 0.0f);
    loL.assign ((size_t) maxBlock, 0.0f);
    loR.assign ((size_t) maxBlock, 0.0f);

    const float sr = static_cast<float> (sampleRate);
    const float controlRate = sr / static_cast<float> (kControlInterval);
    paramSmoothCoeff = 1.0f - std::exp (-1.0f / (0.015f * controlRate));

    oversampling = 1 << std::clamp (static_cast<int> (std::lround (target[(size_t) gIndex (GP::Quality)])), 0, 2);
    pendingOversampling = oversampling;
    qualityGain = 1.0f;
    qualityStep = 1.0f / (0.004f * sr);
    for (int i = 0; i < kPoolSize; ++i)
        voices[(size_t) i].prepare (sr, oversampling, i);

    lfo.prepare (controlRate);
    pwmLfo[0].prepare (controlRate, 0.0f);
    pwmLfo[1].prepare (controlRate, 0.31f);
    ring.prepare (sr);
    chorus.prepare (sr);
    dcL.prepare (sr);
    dcR.prepare (sr);
    masterGain.prepare (sr, 0.02f);
    for (int l = 0; l < 2; ++l)
    {
        layerEnable[l].prepare (controlRate, 0.008f);
        layerBusGain[l].prepare (sr, 0.02f);
    }

    firstParameterUpdate = true;
    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices) v.reset();
    lfo.reset();
    ring.reset();
    chorus.reset();
    dcL.reset(); dcR.reset();
    pitchBend = modWheel = modWheelTarget = channelPressure = 0.0f;
    polyPressure.fill (0.0f);
    mpeBendSemis.fill (0.0f);
    mpePressure.fill (0.0f);
    mpeTimbre.fill (0.5f);
    sustainPedal = false;
    heldCount = 0;
    unisonCount = 0;
    monoVoice = -1;
    lastNote = -1.0f;
    tickCounter = 0;
    smoothed = target;
    masterGain.reset (dbToGain (target[(size_t) gIndex (GP::MasterVolume)]));
    for (int l = 0; l < 2; ++l)
    {
        const float on = target[(size_t) lIndex (static_cast<Layer> (l), LP::On)] > 0.5f ? 1.0f : 0.0f;
        layerEnable[l].reset (on);
    }
    activeVoices.store (0);
}

// -----------------------------------------------------------------------------------------------------------------------
void SynthEngine::setParameters (const float* plainValues) noexcept
{
    const auto& defs = parameterDefs();
    for (int i = 0; i < kNumParams; ++i)
        target[(size_t) i] = defs[(size_t) i].snap (plainValues[i]);

    const bool first = firstParameterUpdate;
    if (firstParameterUpdate)
    {
        smoothed = target;
        masterGain.reset (dbToGain (target[(size_t) gIndex (GP::MasterVolume)]));
        firstParameterUpdate = false;
    }

    // Quality (oversampling) change: before any audio it applies at once; while playing the output
    // fades out (4 ms), the voices are re-configured at silence, and the output fades back in.
    pendingOversampling = 1 << std::clamp (static_cast<int> (std::lround (target[(size_t) gIndex (GP::Quality)])), 0, 2);
    if (first && pendingOversampling != oversampling) applyOversampling();
}

void SynthEngine::applyOversampling() noexcept
{
    oversampling = pendingOversampling;
    for (auto& v : voices) v.setOversampling (oversampling);
}

// -----------------------------------------------------------------------------------------------------------------------
void SynthEngine::process (float* left, float* right, int numSamples, const MidiEvent* events, int numEvents) noexcept
{
    int done = 0, ev = 0;
    while (done < numSamples)
    {
        const int len = std::min (maxBlock, numSamples - done);
        // collect the events that belong to this sub-block
        int evEnd = ev;
        while (evEnd < numEvents && events[evEnd].sampleOffset < done + len) ++evEnd;

        // events are passed with offsets relative to the sub-block start
        MidiEvent local[256];
        int localCount = 0;
        for (int i = ev; i < evEnd; ++i)
        {
            if (localCount == 256)
            {
                processSubBlock (left + done, right + done, 0, local, localCount);   // flush (zero-length render)
                localCount = 0;
            }
            local[localCount] = events[i];
            local[localCount].sampleOffset = std::clamp (events[i].sampleOffset - done, 0, len - 1);
            ++localCount;
        }
        processSubBlock (left + done, right + done, len, local, localCount);
        ev = evEnd;
        done += len;
    }
}

void SynthEngine::processSubBlock (float* left, float* right, int numSamples, const MidiEvent* events, int numEvents) noexcept
{
    if (numSamples <= 0)
    {
        for (int i = 0; i < numEvents; ++i) handleEvent (events[i]);
        return;
    }

    std::fill (upL.begin(), upL.begin() + numSamples, 0.0f);
    std::fill (upR.begin(), upR.begin() + numSamples, 0.0f);
    std::fill (loL.begin(), loL.begin() + numSamples, 0.0f);
    std::fill (loR.begin(), loR.begin() + numSamples, 0.0f);

    int pos = 0, ev = 0;
    while (pos < numSamples)
    {
        while (ev < numEvents && events[ev].sampleOffset <= pos)
            handleEvent (events[ev++]);

        if (tickCounter <= 0)
        {
            controlUpdate();
            tickCounter = kControlInterval;
        }

        const int nextEvent = ev < numEvents ? events[ev].sampleOffset : numSamples;
        const int len = std::max (1, std::min ({ tickCounter, nextEvent - pos, numSamples - pos }));
        renderVoices (pos, len);
        tickCounter -= len;
        pos += len;
    }
    while (ev < numEvents) handleEvent (events[ev++]);

    // ---- ring modulator on the layer busses
    ring.process (upL.data(), upR.data(), loL.data(), loR.data(), numSamples);

    // ---- layer mixer: balance + smooth layer on/off
    const float balance = g (GP::LayerBalance);
    layerBusGain[0].setTarget (balance <= 0.0f ? 1.0f : 1.0f - balance);
    layerBusGain[1].setTarget (balance >= 0.0f ? 1.0f : 1.0f + balance);
    for (int i = 0; i < numSamples; ++i)
    {
        const float gu = layerBusGain[0].next();
        const float gl = layerBusGain[1].next();
        left[i]  = upL[(size_t) i] * gu + loL[(size_t) i] * gl;
        right[i] = upR[(size_t) i] * gu + loR[(size_t) i] * gl;
    }

    // ---- chorus / tremolo
    chorus.process (left, right, numSamples);

    // ---- output stage
    masterGain.setTarget (g (GP::MasterVolume) <= -59.9f ? 0.0f : dbToGain (g (GP::MasterVolume)));
    const bool switching = pendingOversampling != oversampling;
    for (int i = 0; i < numSamples; ++i)
    {
        qualityGain = switching ? std::max (0.0f, qualityGain - qualityStep) : std::min (1.0f, qualityGain + qualityStep);
        const float m = masterGain.next() * qualityGain;
        left[i]  = dcL.process (left[i]) * m;
        right[i] = dcR.process (right[i]) * m;
    }
    if (switching && qualityGain <= 0.0f) applyOversampling();

    int count = 0;
    for (const auto& v : voices) count += v.isActive() ? 1 : 0;
    activeVoices.store (count, std::memory_order_relaxed);
}

void SynthEngine::renderVoices (int start, int length) noexcept
{
    for (auto& v : voices)
        if (v.isActive())
            v.render (upL.data() + start, upR.data() + start, loL.data() + start, loR.data() + start, length, ctx);
}

// -----------------------------------------------------------------------------------------------------------------------
void SynthEngine::controlUpdate() noexcept
{
    // ---- parameter smoothing at control rate (discrete params snap)
    for (int i = 0; i < kNumParams; ++i)
    {
        float& s = smoothed[(size_t) i];
        const float t = target[(size_t) i];
        if (isDiscrete[(size_t) i]) s = t;
        else
        {
            s += (t - s) * paramSmoothCoeff;
            if (std::abs (t - s) < 1.0e-6f * (1.0f + std::abs (t))) s = t;
        }
    }
    modWheel += (modWheelTarget - modWheel) * paramSmoothCoeff;

    buildContext();

    for (auto& v : voices)
        if (v.isActive())
            v.controlTick (ctx, kControlInterval);
}

void SynthEngine::buildContext() noexcept
{
    const float sr = static_cast<float> (sampleRate);
    ctx.controlRate = sr / static_cast<float> (kControlInterval);
    ctx.oversampledRate = sr * static_cast<float> (oversampling);

    // ---- LFO (global, CS-80 sub oscillator)
    lfo.setWave (static_cast<LFO::Wave> (std::clamp (static_cast<int> (g (GP::LfoWave)), 0, 5)));
    lfo.setRate (g (GP::LfoRate));
    const float depth = g (GP::LfoDepth);
    ctx.lfoValue = lfo.next();
    ctx.lfoDelaySeconds = g (GP::LfoDelay);
    ctx.lfoPitchSemis = depth * 12.0f * g (GP::LfoPitch) * g (GP::LfoPitch);
    ctx.lfoFilterOctaves = depth * 4.0f * g (GP::LfoFilter);
    ctx.lfoAmpDepth = depth * g (GP::LfoAmp);
    ctx.vibratoWheelSemis = modWheel * g (GP::MwVibrato) * 1.0f;
    ctx.vibratoPressureAmount = g (GP::AtVibrato) * 1.0f;
    ctx.pitchBendSemis = pitchBend * g (GP::BendRange);

    // ---- global tone
    ctx.brillianceOctaves = g (GP::Brilliance) * 2.0f;
    ctx.resonanceOffset = g (GP::Resonance);
    ctx.kbdBrillLow = g (GP::KbdBrillLow);
    ctx.kbdBrillHigh = g (GP::KbdBrillHigh);
    ctx.kbdLevelLow = g (GP::KbdLevelLow);
    ctx.kbdLevelHigh = g (GP::KbdLevelHigh);

    // ---- performance
    ctx.glideTime = g (GP::GlideTime);
    ctx.glissando = g (GP::GlideMode) > 0.5f;
    ctx.channelPressure = channelPressure;
    ctx.polyPressure = polyPressure.data();
    ctx.mpe = g (GP::Mpe) > 0.5f;
    ctx.mpeBendSemis = mpeBendSemis.data();
    ctx.mpePressure = mpePressure.data();
    ctx.mpeTimbre = mpeTimbre.data();

    // ---- layers
    const float detune = g (GP::LayerDetune);
    for (int l = 0; l < 2; ++l)
    {
        LayerControl& lc = ctx.layer[l];
        layerEnable[l].setTarget (lp (l, LP::On) > 0.5f ? 1.0f : 0.0f);
        const float enable = layerEnable[l].next();
        lc.on = enable > 1.0e-4f;
        lc.volume = lp (l, LP::Volume) * enable;
        lc.pan = lp (l, LP::Pan);

        const int feet = std::clamp (static_cast<int> (lp (l, LP::Feet)), 0, 3);
        lc.semitoneOffset = kFeetSemitones[feet] + lp (l, LP::Tune) + lp (l, LP::Fine) * 0.01f
                          + (l == 0 ? 0.5f : -0.5f) * detune * 0.01f;
        lc.drift = lp (l, LP::Drift);

        pwmLfo[l].setRate (lp (l, LP::PwmRate));
        const float pwm = pwmLfo[l].next() * lp (l, LP::PwmDepth) * 0.45f;
        lc.pulseWidth = std::clamp (lp (l, LP::PulseWidth) * 0.01f + pwm, 0.03f, 0.97f);

        lc.mix.saw = lp (l, LP::SawLevel);
        lc.mix.square = lp (l, LP::SquareLevel);
        lc.mix.pulse = lp (l, LP::PulseLevel);
        lc.mix.tri = lp (l, LP::TriLevel);
        lc.mix.sine = lp (l, LP::SineLevel);
        lc.mix.sub = lp (l, LP::SubLevel);
        lc.mix.noise = lp (l, LP::NoiseLevel);

        lc.hpfHz = lp (l, LP::HpfCutoff);
        lc.hpfRes = lp (l, LP::HpfRes);
        lc.lpfHz = lp (l, LP::LpfCutoff);
        lc.lpfRes = lp (l, LP::LpfRes);
        lc.keyTrack = lp (l, LP::KeyTrack);
        lc.fegOctaves = lp (l, LP::FegAmount) * 5.0f;

        lc.feg.initialLevel = lp (l, LP::FegInitial);
        lc.feg.attackLevel = lp (l, LP::FegAttackLvl);
        lc.feg.attack = lp (l, LP::FegAttack);
        lc.feg.decay = lp (l, LP::FegDecay);
        lc.feg.sustain = lp (l, LP::FegSustain);
        lc.feg.release = lp (l, LP::FegRelease);
        lc.feg.releaseLevel = lc.feg.initialLevel;

        lc.peg.initialLevel = 0.0f;
        lc.peg.attackLevel = 1.0f;
        lc.peg.attack = lp (l, LP::PegAttack);
        lc.peg.decay = lp (l, LP::PegDecay);
        lc.peg.sustain = lp (l, LP::PegSustain);
        lc.peg.release = lp (l, LP::PegRelease);
        lc.peg.releaseLevel = 0.0f;
        lc.pegSemitones = lp (l, LP::PegAmount);

        lc.aeg.initialLevel = 0.0f;
        lc.aeg.attackLevel = 1.0f;
        lc.aeg.attack = lp (l, LP::AegAttack);
        lc.aeg.decay = lp (l, LP::AegDecay);
        lc.aeg.sustain = lp (l, LP::AegSustain);
        lc.aeg.release = lp (l, LP::AegRelease);
        lc.aeg.releaseLevel = 0.0f;

        lc.velBrilliance = lp (l, LP::VelBrilliance);
        lc.velLevel = lp (l, LP::VelLevel);
        lc.atBrilliance = lp (l, LP::AtBrilliance);
        lc.atLevel = lp (l, LP::AtLevel);
    }

    // ---- ring modulator
    RingModulator::Settings rs;
    rs.amount = g (GP::RingAmount);
    rs.frequency = g (GP::RingFreq);
    rs.balance = g (GP::RingBalance);
    rs.mix = g (GP::RingMix);
    rs.attack = g (GP::RingAttack);
    rs.decay = g (GP::RingDecay);
    rs.decayHolds = rs.decay >= 9.99f;
    ring.setSettings (rs);

    // ---- chorus / tremolo
    chorus.setParameters (static_cast<ChorusTremolo::Mode> (std::clamp (static_cast<int> (g (GP::FxMode)), 0, 2)),
                          g (GP::FxRate), g (GP::FxDepth));
}

// -----------------------------------------------------------------------------------------------------------------------
void SynthEngine::handleEvent (const MidiEvent& e) noexcept
{
    // MPE lower zone: channel 1 is the master channel, 2..16 carry per-note expression
    const bool member = mpeOn() && e.channel >= 2 && e.channel <= 16;
    const size_t ch = static_cast<size_t> (std::clamp (e.channel, 0, 16));

    switch (e.type)
    {
        case MidiEvent::Type::NoteOn:
            if (e.value <= 0.0f) noteOff (e.data1, e.channel);
            else noteOn (e.data1, e.value, e.channel);
            break;
        case MidiEvent::Type::NoteOff:         noteOff (e.data1, e.channel); break;
        case MidiEvent::Type::PitchBend:
            if (member) mpeBendSemis[ch] = std::clamp (e.value, -1.0f, 1.0f) * kMpeBendRange;
            else pitchBend = std::clamp (e.value, -1.0f, 1.0f);
            break;
        case MidiEvent::Type::ChannelPressure:
            if (member) mpePressure[ch] = std::clamp (e.value, 0.0f, 1.0f);
            else channelPressure = std::clamp (e.value, 0.0f, 1.0f);
            break;
        case MidiEvent::Type::PolyPressure:    polyPressure[(size_t) (e.data1 & 127)] = std::clamp (e.value, 0.0f, 1.0f); break;
        case MidiEvent::Type::AllNotesOff:     allNotesOff(); break;
        case MidiEvent::Type::AllSoundOff:     allSoundOff(); break;
        case MidiEvent::Type::Controller:
            if (member)
            {
                // member channels: CC74 is the per-note timbre (MPE "slide"); other member CCs are ignored
                if (e.data1 == 74) mpeTimbre[ch] = std::clamp (e.value, 0.0f, 1.0f);
                break;
            }
            switch (e.data1)
            {
                case 1:  modWheelTarget = std::clamp (e.value, 0.0f, 1.0f); break;
                case 64:
                {
                    const bool down = e.value >= 0.5f;
                    const bool wasDown = sustainPedal;
                    sustainPedal = down;
                    if (wasDown && ! down)
                        for (auto& v : voices)
                            if (v.isActive() && v.sustained) v.release();
                    break;
                }
                case 120: allSoundOff(); break;
                case 123: allNotesOff(); break;
                default: break;
            }
            break;
    }
}

// -----------------------------------------------------------------------------------------------------------------------
//  Voice allocation
// -----------------------------------------------------------------------------------------------------------------------
VoiceMode SynthEngine::voiceMode() const noexcept
{
    return static_cast<VoiceMode> (std::clamp (static_cast<int> (std::lround (target[(size_t) gIndex (GP::VoiceMode)])), 0, 2));
}

int SynthEngine::polyphony() const noexcept
{
    return std::clamp (static_cast<int> (std::lround (target[(size_t) gIndex (GP::Voices)])), 1, kMaxVoices);
}

void SynthEngine::pushHeld (int note) noexcept
{
    removeHeld (note);
    if (heldCount < 128) heldStack[(size_t) heldCount++] = note;
}

void SynthEngine::removeHeld (int note) noexcept
{
    for (int i = 0; i < heldCount; ++i)
        if (heldStack[(size_t) i] == note)
        {
            for (int j = i; j < heldCount - 1; ++j) heldStack[(size_t) j] = heldStack[(size_t) j + 1];
            --heldCount;
            return;
        }
}

int SynthEngine::findFreeVoice() const noexcept
{
    for (int i = 0; i < kPoolSize; ++i)
        if (! voices[(size_t) i].isActive()) return i;
    return -1;
}

int SynthEngine::countPlayingVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices) n += (v.isActive() && ! v.isStealing()) ? 1 : 0;
    return n;
}

int SynthEngine::chooseVoiceToSteal() const noexcept
{
    // 1) quietest releasing voice, 2) oldest held voice
    int best = -1;
    float bestLevel = 2.0f;
    for (int i = 0; i < kPoolSize; ++i)
    {
        const auto& v = voices[(size_t) i];
        if (v.isActive() && ! v.isStealing() && v.isReleasing() && ! v.sustained && v.getLevel() < bestLevel)
        {
            bestLevel = v.getLevel();
            best = i;
        }
    }
    if (best >= 0) return best;

    unsigned long long oldest = ~0ull;
    for (int i = 0; i < kPoolSize; ++i)
    {
        const auto& v = voices[(size_t) i];
        if (v.isActive() && ! v.isStealing() && v.getAge() < oldest)
        {
            oldest = v.getAge();
            best = i;
        }
    }
    return best;
}

void SynthEngine::releaseVoice (Voice& v) noexcept
{
    if (sustainPedal) { v.gate = false; v.sustained = true; }
    else v.release();
}

void SynthEngine::noteOn (int note, float velocity, int channel) noexcept
{
    note = std::clamp (note, 0, 127);
    noteChannel = std::clamp (channel, 1, 16);
    heldChannel[(size_t) note] = noteChannel;
    const bool phraseStart = heldCount == 0;
    pushHeld (note);
    heldVelocity[(size_t) note] = velocity;

    if (phraseStart)
    {
        ring.trigger();
        if (g (GP::LfoSync) > 0.5f) lfo.resetPhase();
    }

    // The context must reflect the latest parameters before a voice starts.
    if (tickCounter <= 0 || ctx.controlRate <= 0.0f) buildContext();

    const VoiceMode mode = voiceMode();
    if (mode != lastMode)
    {
        for (auto& v : voices) if (v.isActive()) v.steal();
        unisonCount = 0;
        monoVoice = -1;
        lastMode = mode;
    }

    switch (mode)
    {
        case VoiceMode::Poly:   startPolyNote (note, velocity); break;
        case VoiceMode::Mono:   startMonoNote (note, velocity, ! phraseStart); break;
        case VoiceMode::Unison: startUnisonNotes (note, velocity, ! phraseStart); break;
    }
    lastNote = static_cast<float> (note);
}

void SynthEngine::startPolyNote (int note, float velocity) noexcept
{
    const int ticks = std::max (1, tickCounter);

    // retrigger a voice that is still sounding this very note (avoids doubled notes)
    for (auto& v : voices)
        if (v.isActive() && ! v.isStealing() && v.getNote() == note && (! mpeOn() || v.getChannel() == noteChannel))
        {
            v.setChannel (noteChannel);
            v.start (note, velocity, lastNote, false, 0.0f, 0.0f, ctx, ticks, ++ageCounter);
            return;
        }

    if (countPlayingVoices() >= polyphony())
    {
        const int victim = chooseVoiceToSteal();
        if (victim >= 0) voices[(size_t) victim].steal();
    }

    int idx = findFreeVoice();
    if (idx < 0)
    {
        // pool exhausted by fading voices: hard-recycle the quietest one
        float lowest = 2.0f;
        for (int i = 0; i < kPoolSize; ++i)
            if (voices[(size_t) i].getLevel() < lowest) { lowest = voices[(size_t) i].getLevel(); idx = i; }
        voices[(size_t) idx].reset();
    }
    voices[(size_t) idx].setChannel (noteChannel);
    voices[(size_t) idx].start (note, velocity, lastNote, false, 0.0f, 0.0f, ctx, ticks, ++ageCounter);
}

void SynthEngine::startMonoNote (int note, float velocity, bool legato) noexcept
{
    const int ticks = std::max (1, tickCounter);
    if (monoVoice >= 0 && voices[(size_t) monoVoice].isActive() && ! voices[(size_t) monoVoice].isStealing())
    {
        auto& v = voices[(size_t) monoVoice];
        v.setChannel (noteChannel);
        v.start (note, velocity, lastNote, legato && v.gate, 0.0f, 0.0f, ctx, ticks, ++ageCounter);
        return;
    }
    int idx = findFreeVoice();
    if (idx < 0) { idx = 0; voices[0].reset(); }
    monoVoice = idx;
    voices[(size_t) idx].setChannel (noteChannel);
    voices[(size_t) idx].start (note, velocity, lastNote, false, 0.0f, 0.0f, ctx, ticks, ++ageCounter);
}

void SynthEngine::startUnisonNotes (int note, float velocity, bool legato) noexcept
{
    const int ticks = std::max (1, tickCounter);
    const int n = polyphony();
    const float spread = g (GP::UnisonDetune);

    bool groupAlive = unisonCount > 0;
    for (int i = 0; i < unisonCount; ++i)
        groupAlive = groupAlive && voices[(size_t) unisonGroup[(size_t) i]].isActive()
                                && ! voices[(size_t) unisonGroup[(size_t) i]].isStealing();

    if (groupAlive && unisonCount == n)
    {
        for (int i = 0; i < unisonCount; ++i)
        {
            auto& v = voices[(size_t) unisonGroup[(size_t) i]];
            const float pos = n > 1 ? (static_cast<float> (i) / static_cast<float> (n - 1)) * 2.0f - 1.0f : 0.0f;
            v.setChannel (noteChannel);
            v.start (note, velocity, lastNote, legato && v.gate, pos * spread, pos * 0.6f, ctx, ticks, ++ageCounter);
        }
        return;
    }

    // new phrase: fade out whatever plays and build a fresh stack
    for (auto& v : voices) if (v.isActive()) v.steal();
    unisonCount = 0;
    for (int i = 0; i < n; ++i)
    {
        int idx = findFreeVoice();
        if (idx < 0) break;
        const float pos = n > 1 ? (static_cast<float> (i) / static_cast<float> (n - 1)) * 2.0f - 1.0f : 0.0f;
        voices[(size_t) idx].setChannel (noteChannel);
        voices[(size_t) idx].start (note, velocity, lastNote, false, pos * spread, pos * 0.6f, ctx, ticks, ++ageCounter);
        unisonGroup[(size_t) unisonCount++] = idx;
    }
}

void SynthEngine::noteOff (int note, int channel) noexcept
{
    note = std::clamp (note, 0, 127);
    const bool matchChannel = mpeOn() && channel > 0;
    const int previousTop = heldCount > 0 ? heldStack[(size_t) heldCount - 1] : -1;
    removeHeld (note);

    const VoiceMode mode = voiceMode();
    if (mode == VoiceMode::Poly)
    {
        for (auto& v : voices)
            if (v.isActive() && v.gate && v.getNote() == note && ! v.isStealing()
                && (! matchChannel || v.getChannel() == channel))
                releaseVoice (v);
        return;
    }

    // mono / unison: last-note priority with legato return to the previous key
    if (note != previousTop) return;
    const int ticks = std::max (1, tickCounter);

    if (heldCount > 0)
    {
        const int back = heldStack[(size_t) heldCount - 1];
        if (mode == VoiceMode::Mono && monoVoice >= 0)
        {
            auto& v = voices[(size_t) monoVoice];
            if (v.isActive())
            {
                v.setChannel (heldChannel[(size_t) back]);
                v.start (back, heldVelocity[(size_t) back], lastNote, true, 0.0f, 0.0f, ctx, ticks, ++ageCounter);
            }
        }
        else if (mode == VoiceMode::Unison)
        {
            const int n = std::max (1, unisonCount);
            const float spread = g (GP::UnisonDetune);
            for (int i = 0; i < unisonCount; ++i)
            {
                auto& v = voices[(size_t) unisonGroup[(size_t) i]];
                const float pos = n > 1 ? (static_cast<float> (i) / static_cast<float> (n - 1)) * 2.0f - 1.0f : 0.0f;
                if (v.isActive())
                {
                    v.setChannel (heldChannel[(size_t) back]);
                    v.start (back, heldVelocity[(size_t) back], lastNote, true, pos * spread, pos * 0.6f, ctx, ticks, ++ageCounter);
                }
            }
        }
        lastNote = static_cast<float> (back);
        return;
    }

    if (mode == VoiceMode::Mono && monoVoice >= 0 && voices[(size_t) monoVoice].isActive())
        releaseVoice (voices[(size_t) monoVoice]);
    if (mode == VoiceMode::Unison)
        for (int i = 0; i < unisonCount; ++i)
        {
            auto& v = voices[(size_t) unisonGroup[(size_t) i]];
            if (v.isActive() && v.gate) releaseVoice (v);
        }
}

void SynthEngine::allNotesOff() noexcept
{
    heldCount = 0;
    sustainPedal = false;
    for (auto& v : voices) if (v.isActive()) v.release();
}

void SynthEngine::allSoundOff() noexcept
{
    heldCount = 0;
    sustainPedal = false;
    for (auto& v : voices) v.reset();
    unisonCount = 0;
    monoVoice = -1;
}

} // namespace oshtro
