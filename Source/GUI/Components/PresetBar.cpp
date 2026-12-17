// =============================================================================
//  OSHTRO — PresetBar.cpp
// =============================================================================
#include "PresetBar.h"

#include "../OshtroLookAndFeel.h"
#include "../Palette.h"

namespace oshtro::gui
{

PresetBar::PresetBar (Callbacks callbacks) : cb (std::move (callbacks))
{
    for (auto* b : { &prev, &next, &save, &rename, &remove }) addAndMakeVisible (*b);
    prev.onClick = [this] { if (cb.step) cb.step (-1); };
    next.onClick = [this] { if (cb.step) cb.step (+1); };
    save.onClick = [this] { if (cb.save) cb.save(); };
    rename.onClick = [this] { if (cb.rename) cb.rename(); };
    remove.onClick = [this] { if (cb.remove) cb.remove(); };
    prev.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    save.setTooltip ("Save the complete instrument state as a user preset");
    rename.setTooltip ("Rename the current user preset");
    remove.setTooltip ("Delete the current user preset");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PresetBar::setPreset (const juce::String& n, const juce::String& c, bool isFactory, bool modified)
{
    if (n == name && c == category && isFactory == factory && modified == dirty) return;
    name = n; category = c; factory = isFactory; dirty = modified;
    rename.setEnabled (! factory);
    remove.setEnabled (! factory);
    repaint();
}

juce::Rectangle<int> PresetBar::displayArea() const
{
    auto r = getLocalBounds();
    r.removeFromLeft (34);
    r.removeFromRight (34 + 3 * 46);
    return r.reduced (4, 2);
}

void PresetBar::resized()
{
    const int h = getHeight();
    auto r = getLocalBounds();
    const int halo = BacklitButton::kHalo;
    prev.setBounds (r.removeFromLeft (34).withSizeKeepingCentre (34, h).expanded (halo - 5, halo - 5));
    remove.setBounds (r.removeFromRight (46).withSizeKeepingCentre (46, h).expanded (halo - 7, halo - 7));
    rename.setBounds (r.removeFromRight (46).withSizeKeepingCentre (46, h).expanded (halo - 7, halo - 7));
    save.setBounds (r.removeFromRight (46).withSizeKeepingCentre (46, h).expanded (halo - 7, halo - 7));
    next.setBounds (r.removeFromRight (34).withSizeKeepingCentre (34, h).expanded (halo - 5, halo - 5));
}

void PresetBar::paint (juce::Graphics& g)
{
    using namespace palette;
    const auto d = displayArea().toFloat();

    // recessed glass window with chrome trim
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (d.expanded (2.5f).translated (0.0f, 1.0f), 4.0f);
    g.setGradientFill (juce::ColourGradient (metalLight, d.getX(), d.getY() - 2.0f, metalDark, d.getX(), d.getBottom() + 2.0f, false));
    g.fillRoundedRectangle (d.expanded (2.0f), 4.0f);
    g.setColour (glass);
    g.fillRoundedRectangle (d, 3.0f);
    // faint scan of back-light behind the glass
    g.setGradientFill (juce::ColourGradient (backlight.withAlpha (0.10f), d.getCentreX(), d.getCentreY(),
                                             backlight.withAlpha (0.0f), d.getRight(), d.getCentreY(), true));
    g.fillRoundedRectangle (d, 3.0f);

    auto text = d.reduced (10.0f, 3.0f);
    g.setFont (OshtroLookAndFeel::legendFont (9.0f));
    g.setColour (backlight.withAlpha (0.7f));
    g.drawText (category.toUpperCase() + (factory ? "  /  FACTORY" : "  /  USER"), text.removeFromTop (11.0f),
                juce::Justification::centredLeft, true);
    g.setFont (OshtroLookAndFeel::displayFont (15.0f));
    g.setColour (backlight);
    g.drawText (name + (dirty ? " *" : ""), text, juce::Justification::centredLeft, true);

    // glass reflection
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), d.getX(), d.getY(),
                                             juce::Colours::white.withAlpha (0.0f), d.getX(), d.getCentreY(), false));
    g.fillRoundedRectangle (d.withHeight (d.getHeight() * 0.5f), 3.0f);
}

void PresetBar::mouseUp (const juce::MouseEvent& e)
{
    if (displayArea().contains (e.getPosition()) && cb.browse) cb.browse (*this);
}

} // namespace oshtro::gui
