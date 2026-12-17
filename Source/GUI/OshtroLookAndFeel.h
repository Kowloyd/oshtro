// =============================================================================
//  OSHTRO — OshtroLookAndFeel.h
//  Global look-and-feel: fonts, popup menus, alert windows, text editors and
//  tooltips in the panel palette. Knobs and buttons draw themselves (see
//  Components/), so every visual detail of the panel lives in one place.
// =============================================================================
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace oshtro::gui
{

class OshtroLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OshtroLookAndFeel();

    /** Condensed engraving font used for legends (falls back to the default sans serif). */
    static juce::Font legendFont (float height, bool bold = true);
    /** Display font for the preset window. */
    static juce::Font displayFont (float height);

    juce::Font getPopupMenuFont() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

} // namespace oshtro::gui
