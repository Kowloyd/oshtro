// =============================================================================
//  OSHTRO — PluginEditor.h
//
//  1100 x 760 front panel built entirely from LayoutSpec. The panel is a
//  fixed-size component that the editor scales uniformly (resizable window,
//  locked aspect ratio), so the artwork stays pixel-consistent at any size.
// =============================================================================
#pragma once

#include "Components/BacklitButton.h"
#include "Components/PanelComponents.h"
#include "Components/PresetBar.h"
#include "Components/VintageKnob.h"
#include "OshtroLookAndFeel.h"
#include "Plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace oshtro::gui
{

/** The unscaled 1100 x 760 panel with every control. */
class FrontPanel : public juce::Component
{
public:
    explicit FrontPanel (OshtroProcessor& processor);
    ~FrontPanel() override;

    void selectLayer (int layer);
    void refresh();   // called by the editor's timer (lamps, meters, learn state, preset display)

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct KnobEntry
    {
        std::unique_ptr<VintageKnob> knob;
        int paramIndex = -1;
        int layer = -1;     // -1: global control, 0/1: belongs to the per-layer page of that layer
    };

    void buildControls();
    VintageKnob& addKnob (const layout::Section& s, const layout::Control& c, int layer);
    void addToggle (const layout::Control& c);
    bool handleLearnClick (VintageKnob& knob, bool rightClick);
    void refreshLearnDecorations();

    // preset actions
    void browsePresets (juce::Component& anchor);
    void savePresetDialog();
    void renamePresetDialog();
    void deletePresetDialog();
    void refreshPresetDisplay();

    OshtroProcessor& proc;
    PanelBackground background;

    std::vector<KnobEntry> knobs;
    std::vector<std::unique_ptr<BacklitButton>> toggles;
    std::unique_ptr<BacklitButton> layerButtons[2];
    BacklitButton learnButton { "LEARN", BacklitButton::Kind::Toggle };
    PilotLamp midiLamp;
    VoiceMeter voiceMeter;
    std::unique_ptr<PresetBar> presetBar;

    // attachments are declared last so they are destroyed first
    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;

    int selectedLayer = 0;
    int lastMidiActivity = 0;
    float lampLevel = 0.0f;
    int lastLearnTarget = -1;
    bool anyArmed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrontPanel)
};

class OshtroEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OshtroEditor (OshtroProcessor&);
    ~OshtroEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    OshtroProcessor& proc;
    OshtroLookAndFeel lookAndFeel;
    std::unique_ptr<FrontPanel> panel;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OshtroEditor)
};

} // namespace oshtro::gui
