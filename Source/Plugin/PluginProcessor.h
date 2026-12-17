// =============================================================================
//  OSHTRO — PluginProcessor.h
//
//  JUCE shell around the framework-free engine:
//    * APVTS built from ParameterDefs (single source of truth)
//    * MIDI conversion (juce::MidiBuffer -> oshtro::MidiEvent), CC map + Learn
//    * complete state save/restore (parameters + MIDI map + preset identity)
//    * preset management bridge for the editor
// =============================================================================
#pragma once

#include "Core/SynthEngine.h"
#include "MIDI/MidiCCMap.h"
#include "Presets/PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace oshtro
{

class OshtroProcessor : public juce::AudioProcessor
{
public:
    OshtroProcessor();
    ~OshtroProcessor() override;

    // ---- juce::AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OSHTRO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- editor API (message thread)
    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }
    MidiCCMap& getMidiMap() noexcept { return midiMap; }
    PresetManager& getPresets() noexcept { return *presets; }
    const SynthEngine& getEngine() const noexcept { return engine; }

    bool loadPreset (int index);
    bool savePreset (const juce::String& name, const juce::String& category, juce::String& error);
    bool renameCurrentPreset (const juce::String& newName, juce::String& error);
    bool deleteCurrentPreset (juce::String& error);
    int getCurrentPresetIndex() const noexcept { return currentPreset; }
    juce::String getCurrentPresetName() const { return currentPresetName; }
    juce::String getCurrentPresetCategory() const { return currentPresetCategory; }
    bool isCurrentPresetFactory() const;
    /** True when any parameter changed since the preset was loaded/saved. */
    bool isPresetModified() const noexcept { return presetModified.load(); }

    /** Increments on every incoming note / CC (drives the MIDI lamp). */
    int getMidiActivity() const noexcept { return midiActivity.load (std::memory_order_relaxed); }
    int getActiveVoices() const noexcept { return engine.getActiveVoices(); }

    int uiSelectedLayer = 0;   // remembered between editor openings

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    struct ModifiedListener : juce::AudioProcessorValueTreeState::Listener
    {
        std::atomic<bool>& flag;
        std::atomic<bool>& suppress;
        ModifiedListener (std::atomic<bool>& f, std::atomic<bool>& s) : flag (f), suppress (s) {}
        void parameterChanged (const juce::String&, float) override { if (! suppress.load()) flag.store (true); }
    };

    void applyValues (const float* plainValues);
    void collectValues (float* plainValues) const;

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>*, kNumParams> rawValues {};
    std::array<juce::RangedAudioParameter*, kNumParams> parameters {};

    SynthEngine engine;
    MidiCCMap midiMap;
    std::unique_ptr<PresetManager> presets;

    std::array<float, kNumParams> plainBlock {};
    std::vector<MidiEvent> events;

    int currentPreset = 0;
    juce::String currentPresetName { "Init" }, currentPresetCategory { "Init" };
    std::atomic<bool> presetModified { false }, suppressModified { false };
    std::atomic<int> midiActivity { 0 };
    std::unique_ptr<ModifiedListener> modifiedListener;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OshtroProcessor)
};

} // namespace oshtro
