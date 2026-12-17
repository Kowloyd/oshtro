// =============================================================================
//  OSHTRO — BacklitButton.cpp
// =============================================================================
#include "BacklitButton.h"

#include "../OshtroLookAndFeel.h"
#include "../Palette.h"

namespace oshtro::gui
{

BacklitButton::BacklitButton (const juce::String& text, Kind k, int radioGroup)
    : juce::Button (text), caption (text), kind (k)
{
    setClickingTogglesState (kind != Kind::Momentary);
    if (kind == Kind::Radio && radioGroup != 0) setRadioGroupId (radioGroup);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void BacklitButton::setBlinking (bool shouldBlink)
{
    if (blinking == shouldBlink) return;
    blinking = shouldBlink;
    if (blinking) blinkTimer.startTimerHz (30);
    else { blinkTimer.stopTimer(); blinkPhase = 1.0f; }
    repaint();
}

void BacklitButton::timerTick()
{
    blinkPhase = 0.5f + 0.5f * std::sin (static_cast<float> (juce::Time::getMillisecondCounter()) * 0.008f);
    repaint();
}

void BacklitButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto cap = getLocalBounds().toFloat().reduced (static_cast<float> (kHalo));
    const bool lit = kind == Kind::Momentary ? down : getToggleState();
    drawCap (g, cap, lit || blinking, highlighted, down, caption, subCaption, blinking ? blinkPhase : 1.0f);
}

void BacklitButton::drawCap (juce::Graphics& g, juce::Rectangle<float> cap, bool lit, bool highlighted, bool down,
                             const juce::String& text, const juce::String& sub, float glow)
{
    using namespace palette;
    const float corner = 3.0f;

    // ---- back-light halo spilling onto the panel
    if (lit)
    {
        const auto c = cap.getCentre();
        juce::ColourGradient halo (backlight.withAlpha (0.55f * glow), c.x, c.y,
                                   backlight.withAlpha (0.0f), c.x + cap.getWidth() * 0.5f + kHalo, c.y, true);
        g.setGradientFill (halo);
        g.fillRoundedRectangle (cap.expanded (static_cast<float> (kHalo)), corner + kHalo);
    }

    // ---- bezel / recess in the panel
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (cap.expanded (1.5f).translated (0.0f, 1.0f), corner + 1.0f);
    g.setColour (panelShadow.darker (0.4f));
    g.fillRoundedRectangle (cap.expanded (1.5f), corner + 1.0f);

    // ---- the cap itself
    auto body = cap.translated (0.0f, down ? 1.0f : 0.0f);
    if (lit)
    {
        const auto top = creamLit.interpolatedWith (backlight, 0.25f * glow);
        const auto bottom = backlight.interpolatedWith (cream, 0.35f).darker (0.04f);
        g.setGradientFill (juce::ColourGradient (top, body.getX(), body.getY(), bottom, body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, corner);
        // diffuser hot-spot: the lamp behind the cap
        const auto c = body.getCentre();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f * glow), c.x, c.y,
                                                 juce::Colours::white.withAlpha (0.0f), c.x + body.getWidth() * 0.55f, c.y, true));
        g.fillRoundedRectangle (body.reduced (1.0f), corner);
    }
    else
    {
        const auto top = highlighted ? cream.brighter (0.05f) : cream.darker (0.03f);
        g.setGradientFill (juce::ColourGradient (top, body.getX(), body.getY(), creamShade, body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, corner);
    }

    // edge highlight + outline
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.7f : 0.45f));
    g.drawLine (body.getX() + corner, body.getY() + 0.8f, body.getRight() - corner, body.getY() + 0.8f, 1.0f);
    g.setColour (capText.withAlpha (0.45f));
    g.drawRoundedRectangle (body, corner, 0.8f);

    // ---- legend printed on the cap
    const auto ink = lit ? juce::Colour (0xff5a4520) : capText;
    g.setColour (ink);
    if (sub.isEmpty())
    {
        g.setFont (OshtroLookAndFeel::legendFont (juce::jlimit (8.0f, 12.0f, body.getHeight() * 0.36f)));
        g.drawFittedText (text, body.reduced (3.0f, 1.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    }
    else
    {
        auto r = body.reduced (3.0f, 3.0f);
        g.setFont (OshtroLookAndFeel::legendFont (juce::jlimit (9.0f, 15.0f, body.getHeight() * 0.34f)));
        g.drawFittedText (text, r.removeFromTop (r.getHeight() * 0.55f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        g.setFont (OshtroLookAndFeel::legendFont (juce::jlimit (7.5f, 10.0f, body.getHeight() * 0.22f)));
        g.drawFittedText (sub, r.toNearestInt(), juce::Justification::centredTop, 1, 0.8f);
    }
}

// -----------------------------------------------------------------------------------------------------------------------
void PilotLamp::paint (juce::Graphics& g)
{
    drawLamp (g, getLocalBounds().toFloat().reduced (2.0f), brightness);
}

void PilotLamp::drawLamp (juce::Graphics& g, juce::Rectangle<float> area, float b)
{
    using namespace palette;
    const auto c = area.getCentre();
    const float R = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;

    // glow on the panel
    if (b > 0.02f)
    {
        g.setGradientFill (juce::ColourGradient (lampRed.withAlpha (0.55f * b), c.x, c.y, lampRed.withAlpha (0.0f), c.x + R * 1.9f, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (R * 3.8f, R * 3.8f).withCentre (c));
    }
    // chrome bezel
    const auto bezel = juce::Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (metalLight, bezel.getX(), bezel.getY(), metalDark, bezel.getRight(), bezel.getBottom(), false));
    g.fillEllipse (bezel);
    // jewel
    const auto jewel = bezel.reduced (R * 0.22f);
    const auto core = lampRedOff.interpolatedWith (juce::Colour (0xffff9a8f), b);
    const auto edge = lampRedOff.darker (0.4f).interpolatedWith (lampRedBody, b);
    g.setGradientFill (juce::ColourGradient (core, c.x - R * 0.15f, c.y - R * 0.15f, edge, c.x + R * 0.8f, c.y + R * 0.8f, true));
    g.fillEllipse (jewel);
    // facet highlight
    g.setColour (juce::Colours::white.withAlpha (0.35f + 0.3f * b));
    g.fillEllipse (juce::Rectangle<float> (R * 0.55f, R * 0.35f).withCentre ({ c.x - R * 0.25f, c.y - R * 0.32f }));
}

// -----------------------------------------------------------------------------------------------------------------------
void VoiceMeter::paint (juce::Graphics& g)
{
    using namespace palette;
    auto r = getLocalBounds().toFloat();
    auto labelArea = r.removeFromBottom (11.0f);
    g.setFont (OshtroLookAndFeel::legendFont (8.5f));
    g.setColour (legend);
    g.drawText ("VOICES", labelArea, juce::Justification::centred, false);

    const int n = juce::jlimit (1, 16, maxVoices);
    const float gap = 2.0f;
    const float cellW = (r.getWidth() - gap * 7.0f) / 8.0f;
    const float cellH = (r.getHeight() - gap) / 2.0f;
    for (int i = 0; i < 16; ++i)
    {
        const int row = i / 8, col = i % 8;
        const auto cell = juce::Rectangle<float> (r.getX() + static_cast<float> (col) * (cellW + gap),
                                                  r.getY() + static_cast<float> (row) * (cellH + gap), cellW, cellH);
        const bool available = i < n;
        const bool lit = i < voices;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cell.expanded (1.0f), 2.0f);
        if (lit)
        {
            g.setColour (backlight.withAlpha (0.35f));
            g.fillRoundedRectangle (cell.expanded (2.0f), 3.0f);
            g.setColour (creamLit);
        }
        else
            g.setColour (available ? creamShade.darker (0.35f) : panelShadow);
        g.fillRoundedRectangle (cell, 1.5f);
    }
}

} // namespace oshtro::gui
