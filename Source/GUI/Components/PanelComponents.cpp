// =============================================================================
//  OSHTRO — PanelComponents.cpp
// =============================================================================
#include "PanelComponents.h"

#include "../OshtroLookAndFeel.h"
#include "../Palette.h"

#include <random>

namespace oshtro::gui
{
using namespace palette;

namespace
{
juce::Rectangle<float> toF (const layout::Rect& r)
{
    return { static_cast<float> (r.x), static_cast<float> (r.y), static_cast<float> (r.w), static_cast<float> (r.h) };
}
} // namespace

PanelBackground::PanelBackground()
{
    setInterceptsMouseClicks (false, false);
    setBufferedToImage (true);
    renderTexture();
}

void PanelBackground::setSelectedLayer (int layer)
{
    if (layer == selectedLayer) return;
    selectedLayer = layer;
    repaint();
}

void PanelBackground::renderTexture()
{
    // Enamel paint: fine speckle + faint horizontal brushing, generated once.
    texture = juce::Image (juce::Image::RGB, layout::kWidth, layout::kHeight, false);
    juce::Image::BitmapData bmp (texture, juce::Image::BitmapData::writeOnly);
    std::mt19937 rng (0x0517a0u);
    std::uniform_int_distribution<int> speckle (-4, 4);
    std::vector<int> rowBrush ((size_t) layout::kHeight);
    for (auto& v : rowBrush) v = speckle (rng) / 2;

    for (int y = 0; y < layout::kHeight; ++y)
        for (int x = 0; x < layout::kWidth; ++x)
        {
            const int n = speckle (rng) + rowBrush[(size_t) y];
            // very soft vignette towards the edges
            const float dx = (static_cast<float> (x) - layout::kWidth * 0.5f) / (layout::kWidth * 0.5f);
            const float dy = (static_cast<float> (y) - layout::kHeight * 0.5f) / (layout::kHeight * 0.5f);
            const int vignette = static_cast<int> (-6.0f * (dx * dx * 0.6f + dy * dy * 0.4f));
            const auto c = panel;
            bmp.setPixelColour (x, y, juce::Colour::fromRGB (
                static_cast<juce::uint8> (juce::jlimit (0, 255, c.getRed() + n + vignette)),
                static_cast<juce::uint8> (juce::jlimit (0, 255, c.getGreen() + n + vignette)),
                static_cast<juce::uint8> (juce::jlimit (0, 255, c.getBlue() + n + vignette))));
        }
}

void PanelBackground::drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float slotAngle)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c.translated (0.6f, 1.2f)));
    g.setGradientFill (juce::ColourGradient (metalLight, c.x - r, c.y - r, metalDark, c.x + r, c.y + r, false));
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 0.8f);
    const juce::Point<float> d (std::cos (slotAngle) * r * 0.8f, std::sin (slotAngle) * r * 0.8f);
    g.setColour (juce::Colour (0xff2b2d2e));
    g.drawLine ({ c - d, c + d }, juce::jmax (1.4f, r * 0.28f));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine ({ (c - d).translated (0.0f, 1.0f), (c + d).translated (0.0f, 1.0f) }, 0.6f);
}

void PanelBackground::drawEngravedTitle (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, float h)
{
    g.setFont (OshtroLookAndFeel::legendFont (h));
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (OshtroLookAndFeel::legendFont (h), text, 0.0f, 0.0f);
    const float tw = glyphs.getBoundingBox (0, -1, true).getWidth() + 14.0f;
    const float y = area.getCentreY();

    // rules either side of the title
    for (const float side : { -1.0f, 1.0f })
    {
        const float x0 = side < 0 ? area.getX() + 4.0f : area.getCentreX() + tw * 0.5f;
        const float x1 = side < 0 ? area.getCentreX() - tw * 0.5f : area.getRight() - 4.0f;
        if (x1 - x0 < 4.0f) continue;
        g.setColour (engraveShadow.withAlpha (0.9f));
        g.drawLine (x0, y, x1, y, 1.0f);
        g.setColour (panelLight.brighter (0.15f).withAlpha (0.7f));
        g.drawLine (x0, y + 1.0f, x1, y + 1.0f, 0.8f);
    }
    g.setColour (engraveShadow);
    g.drawText (text, area.translated (0.0f, 1.0f), juce::Justification::centred, false);
    g.setColour (legend);
    g.drawText (text, area, juce::Justification::centred, false);
}

void PanelBackground::paint (juce::Graphics& g)
{
    const auto& L = layout::getLayout();
    g.drawImageAt (texture, 0, 0);

    // ---- rack ears with slots and screws
    for (const float x : { 0.0f, static_cast<float> (layout::kWidth - 30) })
    {
        const auto ear = juce::Rectangle<float> (x, 0.0f, 30.0f, static_cast<float> (layout::kHeight));
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.fillRect (ear);
        g.setColour (engraveShadow.withAlpha (0.6f));
        g.drawLine (x < 1.0f ? 30.0f : x, 0.0f, x < 1.0f ? 30.0f : x, static_cast<float> (layout::kHeight), 1.0f);
        for (const float y : { 150.0f, 610.0f })
        {
            // capsule rack slot, open towards the outer edge
            const auto slot = juce::Rectangle<float> (x < 1.0f ? -6.0f : x + 12.0f, y - 6.0f, 24.0f, 12.0f);
            g.setColour (juce::Colour (0xff121414));
            g.fillRoundedRectangle (slot, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawRoundedRectangle (slot.translated (0.0f, 1.0f), 6.0f, 0.8f);
        }
        drawScrew (g, { x + 15.0f, 38.0f }, 6.0f, 0.35f);
        drawScrew (g, { x + 15.0f, 380.0f }, 6.0f, 1.9f);
        drawScrew (g, { x + 15.0f, static_cast<float> (layout::kHeight) - 38.0f }, 6.0f, 2.6f);
    }

    // ---- brand plate (original emblem: sine inside a hexagon)
    {
        const auto b = toF (L.brandPlate);
        const auto emblem = juce::Rectangle<float> (40.0f, 40.0f).withCentre ({ b.getX() + 22.0f, b.getCentreY() });
        juce::Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::pi / 3.0f * static_cast<float> (i) + juce::MathConstants<float>::pi / 6.0f;
            const juce::Point<float> p (emblem.getCentreX() + 17.0f * std::cos (a), emblem.getCentreY() + 17.0f * std::sin (a));
            if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
        }
        hex.closeSubPath();
        juce::Path wave;
        for (int i = 0; i <= 24; ++i)
        {
            const float t = static_cast<float> (i) / 24.0f;
            const juce::Point<float> p (emblem.getX() + 8.0f + t * 24.0f,
                                        emblem.getCentreY() - 7.0f * std::sin (t * juce::MathConstants<float>::twoPi));
            if (i == 0) wave.startNewSubPath (p); else wave.lineTo (p);
        }
        g.setColour (engraveShadow);
        g.strokePath (hex, juce::PathStrokeType (1.6f), juce::AffineTransform::translation (0.0f, 1.0f));
        g.strokePath (wave, juce::PathStrokeType (1.6f), juce::AffineTransform::translation (0.0f, 1.0f));
        g.setColour (legend);
        g.strokePath (hex, juce::PathStrokeType (1.6f));
        g.strokePath (wave, juce::PathStrokeType (1.6f));

        auto t = b.withTrimmedLeft (52.0f);
        const auto line1 = t.removeFromTop (24.0f);
        g.setFont (OshtroLookAndFeel::legendFont (22.0f).withExtraKerningFactor (0.32f));
        g.setColour (engraveShadow);
        g.drawText ("OSHTRO", line1.translated (0.0f, 1.0f), juce::Justification::bottomLeft, false);
        g.setColour (legend);
        g.drawText ("OSHTRO", line1, juce::Justification::bottomLeft, false);
        g.setFont (OshtroLookAndFeel::legendFont (8.5f).withExtraKerningFactor (0.14f));
        g.drawText ("DUAL LAYER POLYPHONIC SYNTHESIZER", t.removeFromTop (13.0f), juce::Justification::centredLeft, false);
        g.setFont (OshtroLookAndFeel::legendFont (8.0f).withExtraKerningFactor (0.2f));
        g.setColour (legendDim);
        g.drawText ("MODEL OS-80", t.removeFromTop (11.0f), juce::Justification::centredLeft, false);
    }

    // ---- header captions
    g.setFont (OshtroLookAndFeel::legendFont (8.5f));
    g.setColour (legend);
    g.drawText ("MIDI", toF (L.midiLamp).translated (0.0f, 22.0f).withHeight (10.0f).expanded (8.0f, 0.0f),
                juce::Justification::centred, false);

    // ---- engraved horizontal dividers
    for (const float y : { 69.0f, 451.0f })
    {
        g.setColour (engraveShadow.withAlpha (0.9f));
        g.drawLine (38.0f, y, static_cast<float> (layout::kWidth) - 38.0f, y, 1.2f);
        g.setColour (panelLight.brighter (0.2f).withAlpha (0.6f));
        g.drawLine (38.0f, y + 1.2f, static_cast<float> (layout::kWidth) - 38.0f, y + 1.2f, 0.8f);
    }

    // ---- sections
    for (const auto& s : L.sections)
    {
        const auto r = toF (s.bounds);
        if (s.title == "LAYER")
        {
            // recessed selector column
            g.setColour (juce::Colours::black.withAlpha (0.14f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (engraveShadow.withAlpha (0.8f));
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            g.setColour (panelLight.withAlpha (0.5f));
            g.drawRoundedRectangle (r.translated (0.0f, 1.0f), 5.0f, 0.6f);
        }
        if (s.title.empty()) continue;   // untitled header switches (e.g. MPE)
        drawEngravedTitle (g, s.title, r.withHeight (16.0f), 10.0f);

        // faint engraved divider on the right edge of each section (except row ends)
        if (s.bounds.right() < layout::kWidth - 40)
        {
            const float x = r.getRight() + 3.0f;
            g.setColour (engraveShadow.withAlpha (0.55f));
            g.drawLine (x, r.getY() + 20.0f, x, r.getBottom() - 6.0f, 1.0f);
            g.setColour (panelLight.withAlpha (0.45f));
            g.drawLine (x + 1.0f, r.getY() + 20.0f, x + 1.0f, r.getBottom() - 6.0f, 0.6f);
        }
    }
}

} // namespace oshtro::gui
