// =============================================================================
//  OSHTRO — VintageKnob.cpp
// =============================================================================
#include "VintageKnob.h"

#include "../OshtroLookAndFeel.h"
#include "../Palette.h"

namespace oshtro::gui
{
namespace
{
constexpr float kPi = juce::MathConstants<float>::pi;
constexpr float kKnobStart = kPi * (7.0f / 6.0f);    // 7 o'clock  (-150 deg)
constexpr float kKnobEnd   = kPi * (17.0f / 6.0f);   // 5 o'clock  (+150 deg)

juce::Point<float> polar (juce::Point<float> c, float radius, float angle)
{
    // JUCE rotary convention: 0 = 12 o'clock, clockwise positive
    return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
}

void drawEngraved (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float height,
                   juce::Colour colour, juce::Justification just = juce::Justification::centred)
{
    g.setFont (OshtroLookAndFeel::legendFont (height).withExtraKerningFactor (0.03f));
    g.setColour (palette::engraveShadow.withAlpha (0.8f));
    g.drawText (text, r.translated (0.0f, 1.0f), just, false);
    g.setColour (colour);
    g.drawText (text, r, just, false);
}
} // namespace

VintageKnob::VintageKnob (const ParamDef& definition, Style s, const juce::String& text)
    : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
      def (definition), style (s), label (text)
{
    if (style == Style::Selector)
    {
        const int n = juce::jmax (2, def.numChoices());
        const float spread = juce::jmin (kPi * (5.0f / 3.0f), static_cast<float> (n - 1) * kPi * 0.30f);
        startAngle = kPi * 2.0f - spread * 0.5f;
        endAngle = kPi * 2.0f + spread * 0.5f;
        setMouseDragSensitivity (60 * n);
    }
    else
    {
        startAngle = kKnobStart;
        endAngle = kKnobEnd;
        setMouseDragSensitivity (style == Style::Large ? 300 : 220);
    }
    setRotaryParameters (startAngle, endAngle, true);
    setScrollWheelEnabled (true);
    setPopupDisplayEnabled (false, false, nullptr);
    setTooltip (juce::String (def.name));
    setWantsKeyboardFocus (false);
}

VintageKnob::~VintageKnob() = default;

void VintageKnob::setKnobArea (juce::Rectangle<int> area)
{
    knobArea = area;
    repaint();
}

void VintageKnob::setLearnState (bool armed, int assignedCC)
{
    if (armed == learnArmed && assignedCC == learnCC) return;
    learnArmed = armed;
    learnCC = assignedCC;
    repaint();
}

float VintageKnob::angleForProportion (float proportion) const noexcept
{
    return startAngle + juce::jlimit (0.0f, 1.0f, proportion) * (endAngle - startAngle);
}

void VintageKnob::valueChanged()
{
    const float target = static_cast<float> (valueToProportionOfLength (getValue()));
    if (shownProportion < 0.0f || isMouseButtonDown() || valueEditor != nullptr)
        shownProportion = target;   // the hand on the knob is never delayed
    repaint();
}

void VintageKnob::animate()
{
    const float target = static_cast<float> (valueToProportionOfLength (getValue()));
    if (shownProportion < 0.0f) { shownProportion = target; repaint(); return; }
    const float diff = target - shownProportion;
    if (diff == 0.0f) return;
    if (std::abs (diff) < 0.0005f) shownProportion = target;
    else shownProportion += diff * 0.3f;   // ~100 ms ease-out at 60 Hz
    repaint();
}

juce::String VintageKnob::getTextFromValue (double value)
{
    return formatValue (def, static_cast<float> (value));
}

double VintageKnob::getValueFromText (const juce::String& text)
{
    float v = static_cast<float> (getValue());
    parseValue (def, text.toStdString(), v);
    return v;
}

// -----------------------------------------------------------------------------------------------------------------------
//  Mouse
// -----------------------------------------------------------------------------------------------------------------------
void VintageKnob::mouseDown (const juce::MouseEvent& e)
{
    const bool right = e.mods.isPopupMenu();
    if (onLearnClick && onLearnClick (*this, right))
        return;

    if (right)
    {
        showValueEditor();
        return;
    }
    juce::Slider::mouseDown (e);
}

void VintageKnob::mouseEnter (const juce::MouseEvent& e) { hovering = true;  repaint(); juce::Slider::mouseEnter (e); }
void VintageKnob::mouseExit (const juce::MouseEvent& e)  { hovering = false; repaint(); juce::Slider::mouseExit (e); }

void VintageKnob::showValueEditor()
{
    auto* parent = getParentComponent();
    if (parent == nullptr) return;

    valueEditor = std::make_unique<juce::TextEditor>();
    auto& ed = *valueEditor;
    ed.setFont (OshtroLookAndFeel::displayFont (12.0f));
    ed.setJustification (juce::Justification::centred);
    ed.setSelectAllWhenFocused (true);
    ed.setText (getTextFromValue (getValue()), false);
    const int w = juce::jmax (64, getWidth());
    ed.setBounds (getX() + (getWidth() - w) / 2, getBottom() - 18, w, 18);
    parent->addAndMakeVisible (ed);
    ed.grabKeyboardFocus();

    juce::Component::SafePointer<VintageKnob> safe (this);
    ed.onReturnKey = [safe] { if (safe != nullptr) safe->commitValueEditor(); };
    ed.onFocusLost = [safe] { if (safe != nullptr) safe->commitValueEditor(); };
    ed.onEscapeKey = [safe]
    {
        if (safe == nullptr) return;
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->valueEditor.reset(); });
    };
}

void VintageKnob::commitValueEditor()
{
    if (valueEditor == nullptr) return;
    float plain = 0.0f;
    if (parseValue (def, valueEditor->getText().toStdString(), plain))
        setValue (plain, juce::sendNotificationSync);

    // the editor cannot delete itself from inside its own callback
    juce::Component::SafePointer<VintageKnob> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->valueEditor.reset(); });
}

// -----------------------------------------------------------------------------------------------------------------------
//  Drawing
// -----------------------------------------------------------------------------------------------------------------------
void VintageKnob::paint (juce::Graphics& g)
{
    const auto body = (knobArea.isEmpty() ? getLocalBounds().withTrimmedBottom (16).reduced (12) : knobArea).toFloat();
    const float proportion = shownProportion >= 0.0f ? shownProportion
                                                     : static_cast<float> (valueToProportionOfLength (getValue()));
    const float angle = angleForProportion (proportion);

    drawScale (g, body);

    if (learnArmed)
    {
        const float pulse = 0.55f + 0.45f * std::sin (static_cast<float> (juce::Time::getMillisecondCounter() % 1000) * 0.00628f);
        g.setColour (palette::learnAmber.withAlpha (0.35f * pulse));
        g.fillEllipse (body.expanded (7.0f));
        g.setColour (palette::learnAmber.withAlpha (0.9f));
        g.drawEllipse (body.expanded (3.5f), 2.0f);
    }

    if (style == Style::Selector)
        drawSelectorBody (g, body, angle);
    else
        drawKnobBody (g, body, angle, style == Style::Large);

    // label / live value under the knob
    const auto labelArea = (hitArea.isEmpty() ? getLocalBounds() : hitArea).removeFromBottom (13).toFloat().expanded (6.0f, 0.0f);
    const bool showValue = hovering || isMouseButtonDown() || valueEditor != nullptr;
    if (showValue)
        drawEngraved (g, getTextFromValue (getValue()), labelArea, 10.5f, palette::backlight);
    else
        drawEngraved (g, label, labelArea, style == Style::Small ? 8.5f : 9.0f, palette::legend);

    if (learnCC >= 0)
    {
        g.setFont (OshtroLookAndFeel::legendFont (8.0f));
        g.setColour (palette::backlight.withAlpha (0.85f));
        g.drawText ("CC" + juce::String (learnCC), (hitArea.isEmpty() ? getLocalBounds() : hitArea).removeFromTop (10).toFloat(),
                    juce::Justification::centredRight, false);
    }
}

void VintageKnob::drawScale (juce::Graphics& g, juce::Rectangle<float> body) const
{
    const auto c = body.getCentre();
    const float r = body.getWidth() * 0.5f;

    if (style == Style::Selector)
    {
        const int n = def.numChoices();
        const float labelR = r + 11.0f;
        const int current = juce::roundToInt (getValue() - def.minValue);
        for (int i = 0; i < n; ++i)
        {
            const float a = n > 1 ? startAngle + (endAngle - startAngle) * static_cast<float> (i) / static_cast<float> (n - 1) : 0.0f;
            const auto p = polar (c, labelR, a);
            g.setColour (palette::legend.withAlpha (0.8f));
            g.drawLine ({ polar (c, r + 2.0f, a), polar (c, r + 5.0f, a) }, 1.0f);
            const auto text = juce::String (def.choices[(size_t) i]);
            const float w = 8.0f + 5.6f * static_cast<float> (text.length());
            juce::Rectangle<float> tr (w, 10.0f);
            tr.setCentre (p.x + std::sin (a) * w * 0.32f, p.y - 1.0f);
            drawEngraved (g, text, tr, 8.0f, i == current ? palette::backlight : palette::legendDim);
        }
        return;
    }

    // tick marks
    const int ticks = 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * static_cast<float> (i) / (ticks - 1);
        const bool major = (i % 5) == 0;
        g.setColour (palette::legend.withAlpha (major ? 0.95f : 0.6f));
        g.drawLine ({ polar (c, r + 2.5f, a), polar (c, r + (major ? 6.5f : 5.0f), a) }, major ? 1.3f : 1.0f);
    }

    if (style == Style::Small) return;

    // printed numerals, as on the reference panel
    const float numR = r + 11.5f;
    const float fontH = style == Style::Large ? 9.0f : 8.0f;
    if (def.showsBipolarScale())
    {
        const char* marks[] = { "-", "0", "+" };
        for (int i = 0; i < 3; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * 0.5f * static_cast<float> (i);
            juce::Rectangle<float> tr (14.0f, 10.0f);
            tr.setCentre (polar (c, numR, a));
            drawEngraved (g, marks[i], tr, fontH + 1.0f, palette::legend);
        }
        return;
    }
    const int step = style == Style::Large ? 1 : 5;   // medium knobs: 0 / 5 / 10 keep neighbours legible
    for (int i = 0; i <= 10; i += step)
    {
        const float a = startAngle + (endAngle - startAngle) * static_cast<float> (i) / 10.0f;
        juce::Rectangle<float> tr (14.0f, 10.0f);
        tr.setCentre (polar (c, numR, a));
        drawEngraved (g, juce::String (i), tr, fontH, palette::legend);
    }
}

void VintageKnob::drawKnobBody (juce::Graphics& g, juce::Rectangle<float> area, float angle, bool large)
{
    const auto c = area.getCentre();
    const float R = area.getWidth() * 0.5f;

    // ---- cast shadow on the panel
    juce::Path disc;
    disc.addEllipse (area);
    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), juce::roundToInt (R * 0.35f) + 3, { 1, 3 }).drawForPath (g, disc);

    // ---- fluted skirt (rotates with the knob)
    const int flutes = large ? 28 : 22;
    juce::Path skirt;
    for (int i = 0; i <= flutes * 2; ++i)
    {
        const float a = angle + static_cast<float> (i) * kPi / static_cast<float> (flutes);
        const float rr = (i % 2 == 0) ? R : R - juce::jmax (1.2f, R * 0.06f);
        const auto p = polar (c, rr, a);
        if (i == 0) skirt.startNewSubPath (p); else skirt.lineTo (p);
    }
    skirt.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d3d3b), c.x - R, c.y - R, palette::knobEdge, c.x + R, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (skirt, juce::PathStrokeType (0.8f));

    // ---- cap with bevel
    const float capR = R * 0.80f;
    const auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);
    juce::ColourGradient capFill (palette::knobTop.brighter (0.25f), c.x - capR * 0.45f, c.y - capR * 0.55f,
                                  palette::knob.darker (0.3f), c.x + capR * 0.7f, c.y + capR * 0.8f, true);
    g.setGradientFill (capFill);
    g.fillEllipse (cap);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), c.x - capR, c.y - capR,
                                             juce::Colours::black.withAlpha (0.5f), c.x + capR, c.y + capR, false));
    g.drawEllipse (cap.reduced (0.6f), 1.2f);

    // ---- specular reflection (soft window light from top-left)
    const auto spec = juce::Rectangle<float> (capR * 1.1f, capR * 0.55f).withCentre ({ c.x - capR * 0.18f, c.y - capR * 0.48f });
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), spec.getCentreX(), spec.getCentreY(),
                                             juce::Colours::white.withAlpha (0.0f), spec.getRight(), spec.getBottom(), true));
    g.fillEllipse (spec);

    // ---- pointer line
    const float lw = juce::jmax (1.6f, R * 0.085f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawLine ({ polar (c, capR * 0.30f, angle).translated (0.0f, 0.8f), polar (c, R * 0.97f, angle).translated (0.0f, 0.8f) }, lw);
    g.setColour (palette::legend);
    g.drawLine ({ polar (c, capR * 0.30f, angle), polar (c, R * 0.97f, angle) }, lw);
}

void VintageKnob::drawSelectorBody (juce::Graphics& g, juce::Rectangle<float> area, float angle)
{
    const auto c = area.getCentre();
    const float R = area.getWidth() * 0.5f;

    // round base
    juce::Path base;
    base.addEllipse (juce::Rectangle<float> (R * 1.3f, R * 1.3f).withCentre (c));
    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 6, { 1, 3 }).drawForPath (g, base);
    g.setColour (palette::knobEdge);
    g.fillPath (base);

    // tapered "chicken-head" bar, long end points at the selected value
    const float tipLen = R * 1.02f, tailLen = R * 0.72f, baseW = R * 0.36f, tipW = R * 0.17f;
    juce::Path bar;
    bar.startNewSubPath (-tipW, -tipLen);
    bar.quadraticTo (0.0f, -tipLen - tipW * 1.2f, tipW, -tipLen);
    bar.lineTo (baseW, 0.0f);
    bar.lineTo (baseW * 0.8f, tailLen);
    bar.quadraticTo (0.0f, tailLen + baseW * 0.7f, -baseW * 0.8f, tailLen);
    bar.lineTo (-baseW, 0.0f);
    bar.closeSubPath();
    bar.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));

    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 5, { 1, 2 }).drawForPath (g, bar);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4f54), c.x - R, c.y - R, juce::Colour (0xff17191b), c.x + R, c.y + R, false));
    g.fillPath (bar);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.strokePath (bar, juce::PathStrokeType (1.0f));

    // white inlay on the long end
    g.setColour (palette::legend);
    g.drawLine ({ polar (c, R * 0.25f, angle), polar (c, R * 0.92f, angle) }, juce::jmax (1.5f, R * 0.09f));
}

} // namespace oshtro::gui
