// =============================================================================
//  OSHTRO — OshtroLookAndFeel.cpp
// =============================================================================
#include "OshtroLookAndFeel.h"

#include "Palette.h"

namespace oshtro::gui
{

OshtroLookAndFeel::OshtroLookAndFeel()
{
    using namespace palette;
    setColour (juce::ResizableWindow::backgroundColourId, panel);
    setColour (juce::PopupMenu::backgroundColourId, background);
    setColour (juce::PopupMenu::textColourId, legend);
    setColour (juce::PopupMenu::headerTextColourId, backlight);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cream);
    setColour (juce::PopupMenu::highlightedTextColourId, capText);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, legend);
    setColour (juce::AlertWindow::outlineColourId, metal);
    setColour (juce::TextEditor::backgroundColourId, glass);
    setColour (juce::TextEditor::textColourId, backlight);
    setColour (juce::TextEditor::highlightColourId, cream.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, creamLit);
    setColour (juce::TextEditor::outlineColourId, metalDark);
    setColour (juce::TextEditor::focusedOutlineColourId, backlight);
    setColour (juce::CaretComponent::caretColourId, backlight);
    setColour (juce::TextButton::buttonColourId, cream);
    setColour (juce::TextButton::buttonOnColourId, creamLit);
    setColour (juce::TextButton::textColourOffId, capText);
    setColour (juce::TextButton::textColourOnId, capText);
    setColour (juce::ComboBox::backgroundColourId, glass);
    setColour (juce::ComboBox::textColourId, backlight);
    setColour (juce::ComboBox::outlineColourId, metalDark);
    setColour (juce::ComboBox::arrowColourId, cream);
    setColour (juce::TooltipWindow::backgroundColourId, glass);
    setColour (juce::TooltipWindow::textColourId, backlight);
    setColour (juce::TooltipWindow::outlineColourId, metalDark);
}

juce::Font OshtroLookAndFeel::legendFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), height,
                                          bold ? juce::Font::bold : juce::Font::plain))
        .withExtraKerningFactor (0.06f);
}

juce::Font OshtroLookAndFeel::displayFont (float height)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::bold));
}

juce::Font OshtroLookAndFeel::getPopupMenuFont()                           { return legendFont (14.0f, false); }
juce::Font OshtroLookAndFeel::getAlertWindowTitleFont()                    { return legendFont (16.0f); }
juce::Font OshtroLookAndFeel::getAlertWindowMessageFont()                  { return legendFont (14.0f, false); }
juce::Font OshtroLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return legendFont (juce::jmin (14.0f, h * 0.5f)); }

void OshtroLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (palette::background);
    g.setColour (palette::metalDark);
    g.drawRect (0, 0, width, height, 1);
}

void OshtroLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<int> (width, height).toFloat();
    g.setColour (palette::glass);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (palette::metalDark);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (palette::backlight);
    g.setFont (legendFont (13.0f, false));
    g.drawFittedText (text, r.toNearestInt().reduced (6, 2), juce::Justification::centred, 2);
}

juce::Rectangle<int> OshtroLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                          juce::Rectangle<int> parentArea)
{
    const auto font = legendFont (13.0f, false);
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (font, tipText, 0.0f, 0.0f);
    const int w = juce::jmin (320, juce::roundToInt (glyphs.getBoundingBox (0, -1, true).getWidth()) + 16);
    const int h = 22;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin (parentArea);
}

void OshtroLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                              bool highlighted, bool down)
{
    // Text buttons inside dialogs use the same cream key-cap look as the panel buttons.
    auto r = button.getLocalBounds().toFloat().reduced (1.5f);
    const auto base = down ? palette::creamShade : (highlighted ? palette::creamLit : palette::cream);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 3.0f);
    g.setGradientFill (juce::ColourGradient (base.brighter (0.06f), r.getX(), r.getY(), base.darker (0.12f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (palette::capText.withAlpha (0.4f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

} // namespace oshtro::gui
