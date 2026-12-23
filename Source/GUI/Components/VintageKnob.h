// =============================================================================
//  OSHTRO — VintageKnob.h
//
//  Rotary controls modelled on the reference photograph:
//   * Large / Medium / Small : black fluted bakelite knob with a white pointer
//                              line, printed 0-10 scale on the panel
//   * Selector               : "chicken-head" bar knob (like the CPS / KCS
//                              switches) for stepped choice parameters
//
//  Interaction
//   * drag up/down or around   : change value (Ctrl/Cmd/Alt = fine velocity mode)
//   * mouse wheel              : change value
//   * double-click             : reset to default
//   * right-click              : numeric entry ("1.2k", "350 ms", "-6 dB", "4'")
//   * LEARN mode + click       : arm MIDI Learn for this parameter
//   * LEARN mode + right-click : remove the MIDI CC assignment
// =============================================================================
#pragma once

#include "Parameters/ParameterDefs.h"

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace oshtro::gui
{

class VintageKnob : public juce::Slider
{
public:
    enum class Style { Large, Medium, Small, Selector };

    VintageKnob (const ParamDef& definition, Style style, const juce::String& label);
    ~VintageKnob() override;

    /** Area of the rotary body inside this component (component-local coordinates). */
    void setKnobArea (juce::Rectangle<int> area);

    /** Mouse-sensitive part of the component (the knob cell). The component itself may be wider so
        that scale legends are not clipped. */
    void setHitArea (juce::Rectangle<int> area) { hitArea = area; }
    bool hitTest (int x, int y) override { return hitArea.isEmpty() || hitArea.contains (x, y); }

    /** MIDI learn decoration. */
    void setLearnState (bool armed, int assignedCC);

    /** Called on click while the editor is in LEARN mode. Return true to consume the click. */
    std::function<bool (VintageKnob&, bool rightClick)> onLearnClick;

    const ParamDef& getDefinition() const noexcept { return def; }
    Style getStyle() const noexcept { return style; }

    // juce::Slider
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void valueChanged() override;
    juce::String getTextFromValue (double value) override;

    /** Visual glide of the pointer towards the parameter value (preset loads, automation, MIDI CC).
        Called by the editor's 60 Hz timer; direct mouse interaction is never delayed. */
    void animate();
    double getValueFromText (const juce::String& text) override;

    /** Shared drawing routines (also used by the preview documentation). */
    static void drawKnobBody (juce::Graphics&, juce::Rectangle<float> area, float angle, bool large);
    static void drawSelectorBody (juce::Graphics&, juce::Rectangle<float> area, float angle);

private:
    void showValueEditor();
    void commitValueEditor();
    void drawScale (juce::Graphics&, juce::Rectangle<float> body) const;
    float angleForProportion (float proportion) const noexcept;

    const ParamDef& def;
    const Style style;
    juce::String label;
    juce::Rectangle<int> knobArea, hitArea;
    float startAngle = 0.0f, endAngle = 0.0f;
    bool learnArmed = false;
    int learnCC = -1;
    bool hovering = false;
    float shownProportion = -1.0f;   // drawn position (0..1), < 0 = not initialised
    std::unique_ptr<juce::TextEditor> valueEditor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VintageKnob)
};

} // namespace oshtro::gui
