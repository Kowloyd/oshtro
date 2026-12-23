// =============================================================================
//  OSHTRO — PluginProcessor.cpp
// =============================================================================
#include "PluginProcessor.h"

#include "GUI/PluginEditor.h"

namespace oshtro
{
namespace
{
std::filesystem::path userPresetDirectory()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    const auto dir = base.getChildFile ("OSHTRO").getChildFile ("Presets");
    return std::filesystem::u8path (dir.getFullPathName().toStdString());
}

juce::String unitSuffix (ParamUnit u)
{
    switch (u)
    {
        case ParamUnit::Hz:        return "Hz";
        case ParamUnit::Seconds:   return "s";
        case ParamUnit::Semitones: return "st";
        case ParamUnit::Cents:     return "ct";
        case ParamUnit::Decibels:  return "dB";
        case ParamUnit::Percent:   return "%";
        case ParamUnit::Octaves:   return "oct";
        case ParamUnit::None:      break;
    }
    return {};
}
} // namespace

// -----------------------------------------------------------------------------------------------------------------------
juce::AudioProcessorValueTreeState::ParameterLayout OshtroProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& d : parameterDefs())
    {
        const juce::ParameterID pid { juce::String (d.id), 1 };
        const ParamDef* def = &d;   // parameterDefs() is a function-static, lives for the whole program

        switch (d.kind)
        {
            case ParamKind::Choice:
            {
                juce::StringArray choices;
                for (const auto& c : d.choices) choices.add (juce::String (c));
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, juce::String (d.name), choices, juce::roundToInt (d.defaultValue)));
                break;
            }
            case ParamKind::Toggle:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, juce::String (d.name), d.defaultValue > 0.5f));
                break;

            case ParamKind::Continuous:
            {
                const juce::NormalisableRange<float> range (d.minValue, d.maxValue, d.step, d.skew());
                auto attributes = juce::AudioParameterFloatAttributes()
                    .withLabel (unitSuffix (d.unit))
                    .withStringFromValueFunction ([def] (float v, int maxLength)
                                                  { return juce::String (formatValue (*def, v, maxLength)); })
                    .withValueFromStringFunction ([def] (const juce::String& text)
                                                  {
                                                      float v = def->defaultValue;
                                                      parseValue (*def, text.toStdString(), v);
                                                      return v;
                                                  });
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, juce::String (d.name), range, d.defaultValue, attributes));
                break;
            }
        }
    }
    return layout;
}

// -----------------------------------------------------------------------------------------------------------------------
OshtroProcessor::OshtroProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "OSHTRO", createParameterLayout())
{
    const auto& defs = parameterDefs();
    for (size_t i = 0; i < defs.size(); ++i)
    {
        rawValues[i] = apvts.getRawParameterValue (juce::String (defs[i].id));
        parameters[i] = apvts.getParameter (juce::String (defs[i].id));
        jassert (rawValues[i] != nullptr && parameters[i] != nullptr);
    }

    presets = std::make_unique<PresetManager> (userPresetDirectory());
    events.reserve (4096);

    modifiedListener = std::make_unique<ModifiedListener> (presetModified, suppressModified);
    for (const auto& d : defs) apvts.addParameterListener (juce::String (d.id), modifiedListener.get());

    const int init = presets->indexOf ("Init", "Init");
    if (init >= 0) loadPreset (init);
}

OshtroProcessor::~OshtroProcessor()
{
    for (const auto& d : parameterDefs()) apvts.removeParameterListener (juce::String (d.id), modifiedListener.get());
}

// -----------------------------------------------------------------------------------------------------------------------
void OshtroProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (size_t i = 0; i < plainBlock.size(); ++i) plainBlock[i] = rawValues[i]->load();
    engine.setParameters (plainBlock.data());
    engine.prepare (sampleRate, juce::jmax (16, samplesPerBlock));
}

void OshtroProcessor::releaseResources() {}

bool OshtroProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet().isDisabled() || layouts.getMainInputChannelSet() == out;
}

void OshtroProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0) return;

    const auto& defs = parameterDefs();
    for (size_t i = 0; i < plainBlock.size(); ++i)
        plainBlock[i] = rawValues[i]->load (std::memory_order_relaxed);

    // ---- MIDI -> engine events (no allocation: capacity reserved in the constructor)
    events.clear();
    auto push = [this] (const MidiEvent& e) { if (events.size() < events.capacity()) events.push_back (e); };
    const bool mpe = plainBlock[(size_t) gIndex (GP::Mpe)] > 0.5f;
    int activity = 0;

    for (const auto meta : midi)
    {
        const auto& m = meta.getMessage();
        const int pos = juce::jlimit (0, numSamples - 1, meta.samplePosition);
        const int ch = m.getChannel();

        if (m.isNoteOn())                { push (MidiEvent::noteOn (pos, m.getNoteNumber(), m.getFloatVelocity(), ch)); ++activity; }
        else if (m.isNoteOff())          { push (MidiEvent::noteOff (pos, m.getNoteNumber(), ch)); }
        else if (m.isPitchWheel())       push (MidiEvent::pitchBend (pos, juce::jlimit (-1.0f, 1.0f, static_cast<float> (m.getPitchWheelValue() - 8192) / 8191.0f), ch));
        else if (m.isChannelPressure())  push (MidiEvent::pressure (pos, static_cast<float> (m.getChannelPressureValue()) / 127.0f, ch));
        else if (m.isAftertouch())       push (MidiEvent::polyPressure (pos, m.getNoteNumber(), static_cast<float> (m.getAfterTouchValue()) / 127.0f, ch));
        else if (m.isAllSoundOff())      push ({ MidiEvent::Type::AllSoundOff, pos, 0, 0.0f, ch });
        else if (m.isAllNotesOff())      push ({ MidiEvent::Type::AllNotesOff, pos, 0, 0.0f, ch });
        else if (m.isController())
        {
            const int cc = m.getControllerNumber();
            const float value = static_cast<float> (m.getControllerValue()) / 127.0f;
            // MPE member channels carry per-note expression (CC74 timbre): never drive global parameters
            const int p = (mpe && ch >= 2) ? -1 : midiMap.handleController (cc);
            if (p >= 0)
            {
                // mapped (or just learned) CC: update the host-visible parameter and use the value in this very block
                const float plain = defs[(size_t) p].fromNormalised (value);
                plainBlock[(size_t) p] = plain;
                auto* param = parameters[(size_t) p];
                param->setValueNotifyingHost (param->convertTo0to1 (plain));
            }
            push (MidiEvent::controller (pos, cc, value, ch));
            ++activity;
        }
    }
    if (activity > 0) midiActivity.fetch_add (activity, std::memory_order_relaxed);

    engine.setParameters (plainBlock.data());

    // ---- render
    float* left = buffer.getWritePointer (0);
    if (buffer.getNumChannels() >= 2)
    {
        engine.process (left, buffer.getWritePointer (1), numSamples, events.data(), static_cast<int> (events.size()));
        for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);
    }
    else
    {
        // mono host bus: render stereo in place in chunks through a small stack buffer and fold down
        float right[512];
        int done = 0, ev = 0;
        while (done < numSamples)
        {
            const int len = juce::jmin (512, numSamples - done);
            int evEnd = ev;
            while (evEnd < static_cast<int> (events.size()) && events[(size_t) evEnd].sampleOffset < done + len) ++evEnd;
            for (int i = ev; i < evEnd; ++i) events[(size_t) i].sampleOffset -= done;
            engine.process (left + done, right, len, events.data() + ev, evEnd - ev);
            for (int i = 0; i < len; ++i) left[done + i] = 0.5f * (left[done + i] + right[i]);
            ev = evEnd;
            done += len;
        }
    }
}

// -----------------------------------------------------------------------------------------------------------------------
juce::AudioProcessorEditor* OshtroProcessor::createEditor()
{
    return new gui::OshtroEditor (*this);
}

int OshtroProcessor::getNumPrograms() { return juce::jmax (1, static_cast<int> (presets->getPresets().size())); }
int OshtroProcessor::getCurrentProgram() { return juce::jmax (0, currentPreset); }
void OshtroProcessor::setCurrentProgram (int index) { loadPreset (index); }

const juce::String OshtroProcessor::getProgramName (int index)
{
    const auto& list = presets->getPresets();
    if (index < 0 || index >= static_cast<int> (list.size())) return {};
    return juce::String (list[(size_t) index].category + " / " + list[(size_t) index].name);
}

// -----------------------------------------------------------------------------------------------------------------------
void OshtroProcessor::applyValues (const float* plain)
{
    for (size_t i = 0; i < parameters.size(); ++i)
    {
        auto* p = parameters[i];
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain[i]));
        p->endChangeGesture();
    }
}

void OshtroProcessor::collectValues (float* plain) const
{
    for (size_t i = 0; i < parameters.size(); ++i)
        plain[i] = parameters[i]->convertFrom0to1 (parameters[i]->getValue());
}

bool OshtroProcessor::isCurrentPresetFactory() const
{
    const auto& list = presets->getPresets();
    return currentPreset >= 0 && currentPreset < static_cast<int> (list.size()) && list[(size_t) currentPreset].isFactory;
}

bool OshtroProcessor::loadPreset (int index)
{
    PresetData data;
    if (! presets->load (index, data)) return false;
    suppressModified = true;
    applyValues (data.values.data());
    suppressModified = false;
    currentPreset = index;
    currentPresetName = data.name;
    currentPresetCategory = data.category;
    presetModified = false;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool OshtroProcessor::savePreset (const juce::String& name, const juce::String& category, juce::String& error)
{
    std::array<float, kNumParams> values {};
    collectValues (values.data());
    std::string err;
    if (! presets->save (name.toStdString(), category.toStdString(), values.data(), err))
    {
        error = err;
        return false;
    }
    currentPreset = presets->indexOf (name.trim().toStdString(), category.trim().isEmpty() ? "User" : category.trim().toStdString());
    currentPresetName = name.trim();
    currentPresetCategory = category.trim().isEmpty() ? "User" : category.trim();
    presetModified = false;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool OshtroProcessor::renameCurrentPreset (const juce::String& newName, juce::String& error)
{
    std::string err;
    if (! presets->rename (currentPreset, newName.toStdString(), err)) { error = err; return false; }
    currentPreset = presets->indexOf (newName.trim().toStdString(), currentPresetCategory.toStdString());
    currentPresetName = newName.trim();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool OshtroProcessor::deleteCurrentPreset (juce::String& error)
{
    std::string err;
    if (! presets->remove (currentPreset, err)) { error = err; return false; }
    // the sound stays as it is; it is simply no longer stored
    currentPreset = -1;
    currentPresetName = "Untitled";
    currentPresetCategory = "User";
    presetModified = true;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

// -----------------------------------------------------------------------------------------------------------------------
void OshtroProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("formatVersion", 1, nullptr);
    state.setProperty ("midiMap", juce::String (midiMap.serialise()), nullptr);
    state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("presetCategory", currentPresetCategory, nullptr);
    state.setProperty ("presetModified", presetModified.load(), nullptr);
    state.setProperty ("uiLayer", uiSelectedLayer, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void OshtroProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    const auto tree = juce::ValueTree::fromXml (*xml);
    suppressModified = true;
    apvts.replaceState (tree);
    // APVTS skips a parameter whose logical value is unchanged, which can leave an on/off parameter at an
    // in-between normalised value (e.g. 0.28 = "off"). Snap every parameter to its exact logical value.
    for (auto* p : parameters)
    {
        const float snapped = p->convertTo0to1 (p->convertFrom0to1 (p->getValue()));
        if (std::abs (snapped - p->getValue()) > 1.0e-6f)
            p->setValueNotifyingHost (snapped);
    }
    suppressModified = false;

    if (tree.hasProperty ("midiMap"))
        midiMap.deserialise (tree.getProperty ("midiMap").toString().toStdString());

    currentPresetName = tree.getProperty ("presetName", "Init").toString();
    currentPresetCategory = tree.getProperty ("presetCategory", "Init").toString();
    currentPreset = presets->indexOf (currentPresetName.toStdString(), currentPresetCategory.toStdString());
    presetModified = static_cast<bool> (tree.getProperty ("presetModified", false));
    uiSelectedLayer = juce::jlimit (0, 1, static_cast<int> (tree.getProperty ("uiLayer", 0)));
}

} // namespace oshtro

// -----------------------------------------------------------------------------------------------------------------------
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new oshtro::OshtroProcessor();
}
