// =============================================================================
//  OSHTRO — BacklitButton.h
//  Cream key-cap push button with warm back-light (CS-80 tone-selector style).
//  The component bounds include a halo margin so the glow can spill onto the
//  panel when the button is lit.
// =============================================================================
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace oshtro::gui
{

class BacklitButton : public juce::Button
{
public:
    enum class Kind { Toggle, Momentary, Radio };

    static constexpr int kHalo = 7;   // glow margin around the cap (px)

    BacklitButton (const juce::String& caption, Kind kind, int radioGroup = 0);

    void setCaption (const juce::String& c) { caption = c; repaint(); }
    void setBlinking (bool shouldBlink);
    void setSubCaption (const juce::String& s) { subCaption = s; repaint(); }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    /** Shared cap renderer (used by the preset bar and documentation). */
    static void drawCap (juce::Graphics&, juce::Rectangle<float> cap, bool lit, bool highlighted, bool down,
                         const juce::String& caption, const juce::String& subCaption, float glow = 1.0f);

private:
    void timerTick();

    juce::String caption, subCaption;
    Kind kind;
    bool blinking = false;
    float blinkPhase = 1.0f;

    struct BlinkTimer : juce::Timer
    {
        BacklitButton& owner;
        explicit BlinkTimer (BacklitButton& o) : owner (o) {}
        void timerCallback() override { owner.timerTick(); }
    } blinkTimer { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BacklitButton)
};

/** Red jewel pilot lamp with chrome bezel (from the reference photo). */
class PilotLamp : public juce::Component
{
public:
    void setBrightness (float b) { if (std::abs (b - brightness) > 0.01f) { brightness = b; repaint(); } }
    void paint (juce::Graphics&) override;
    static void drawLamp (juce::Graphics&, juce::Rectangle<float> area, float brightness);
private:
    float brightness = 0.0f;
};

/** Row of small back-lit cells showing the number of sounding voices. */
class VoiceMeter : public juce::Component
{
public:
    void setVoices (int active, int maximum) { if (active != voices || maximum != maxVoices) { voices = active; maxVoices = maximum; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    int voices = 0, maxVoices = 16;
};

} // namespace oshtro::gui
