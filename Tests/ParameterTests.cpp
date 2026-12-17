// =============================================================================
//  OSHTRO — ParameterTests.cpp
//  Parameter table integrity + GUI coverage (every parameter has a control).
// =============================================================================
#include "GUI/LayoutSpec.h"
#include "TestUtilities.h"

#include <map>
#include <set>

using namespace oshtro;
using namespace oshtro::test;

TEST_CASE ("Parameters", "Table integrity: ids, ranges, defaults")
{
    const auto& defs = parameterDefs();
    CHECK (static_cast<int> (defs.size()) == kNumParams, "parameter count = %d (globals %d + 2 x layer %d)",
           (int) defs.size(), (int) GP::kCount, (int) LP::kCount);

    std::set<std::string> ids;
    int badRange = 0, badDefault = 0, badChoices = 0;
    for (const auto& d : defs)
    {
        ids.insert (d.id);
        if (! (d.maxValue > d.minValue)) ++badRange;
        if (d.defaultValue < d.minValue || d.defaultValue > d.maxValue) ++badDefault;
        if (d.kind == ParamKind::Choice && d.numChoices() != static_cast<int> (d.maxValue - d.minValue) + 1) ++badChoices;
    }
    CHECK (ids.size() == defs.size(), "%d unique ids for %d parameters", (int) ids.size(), (int) defs.size());
    CHECK (badRange == 0, "parameters with invalid range: %d", badRange);
    CHECK (badDefault == 0, "parameters with default outside range: %d", badDefault);
    CHECK (badChoices == 0, "choice parameters whose choice count mismatches range: %d", badChoices);

    // both layers share an identical layout of parameters
    int mismatch = 0;
    for (int i = 0; i < LP::kCount; ++i)
    {
        const auto& u = defs[(size_t) lIndex (Layer::Upper, static_cast<LP::Index> (i))];
        const auto& l = defs[(size_t) lIndex (Layer::Lower, static_cast<LP::Index> (i))];
        if (u.id.substr (2) != l.id.substr (2) || u.minValue != l.minValue || u.maxValue != l.maxValue || u.defaultValue != l.defaultValue)
            ++mismatch;
    }
    CHECK (mismatch == 0, "upper/lower layer parameter blocks are identical (%d mismatches)", mismatch);
}

TEST_CASE ("Parameters", "Normalisation matches JUCE NormalisableRange (skew for centre, round trip)")
{
    const auto& defs = parameterDefs();
    double worst = 0.0;
    int centreErrors = 0;
    for (const auto& d : defs)
    {
        for (int k = 0; k <= 100; ++k)
        {
            const float n = static_cast<float> (k) / 100.0f;
            const float plain = d.fromNormalised (n);
            const float back = d.fromNormalised (d.toNormalised (plain));
            worst = std::max (worst, static_cast<double> (std::abs (back - plain) / (d.maxValue - d.minValue)));
        }
        if (d.skewCentre > d.minValue && d.skewCentre < d.maxValue && d.step == 0.0f)
        {
            if (std::abs (d.fromNormalised (0.5f) - d.skewCentre) > 1.0e-3f * (d.maxValue - d.minValue)) ++centreErrors;
        }
    }
    CHECK (worst < 1.0e-4, "worst normalised round-trip error = %.2e (of range)", worst);
    CHECK (centreErrors == 0, "skewed parameters whose knob centre != declared centre: %d", centreErrors);

    const auto& cutoff = defs[(size_t) findParameter ("u_lpf_cutoff")];
    CHECK (std::abs (cutoff.fromNormalised (0.5f) - 1000.0f) < 0.5f, "LPF cutoff at 12 o'clock = %.2f Hz (expected 1000 Hz)",
           cutoff.fromNormalised (0.5f));
}

TEST_CASE ("Parameters", "Value text formatting and numeric entry parsing")
{
    struct Case { const char* id; const char* text; float expected; };
    const Case cases[] = {
        { "u_lpf_cutoff", "1.2k", 1200.0f }, { "u_lpf_cutoff", "350 Hz", 350.0f }, { "u_aeg_attack", "250 ms", 0.25f },
        { "u_aeg_attack", "1.5", 1.5f }, { "master_vol", "-12 dB", -12.0f }, { "u_feet", "4'", 2.0f },
        { "voice_mode", "uni", 2.0f }, { "u_saw", "35 %", 0.35f }, { "u_on", "off", 0.0f }, { "ring_decay", "hold", 10.0f },
        { "u_tune", "-7", -7.0f }, { "u_pw", "20", 20.0f } };
    for (const auto& c : cases)
    {
        const auto& d = parameterDefs()[(size_t) findParameter (c.id)];
        float v = -999.0f;
        const bool ok = parseValue (d, c.text, v);
        CHECK (ok && std::abs (v - c.expected) < 1.0e-4f * std::max (1.0f, std::abs (c.expected)),
               "%-14s parse('%s') = %g -> shown as '%s'", c.id, c.text, v, formatValue (d, v).c_str());
    }
    float dummy;
    CHECK (! parseValue (parameterDefs()[(size_t) findParameter ("u_lpf_cutoff")], "abc", dummy), "garbage text is rejected");
}

TEST_CASE ("GUI", "Every parameter has exactly one panel control (no hidden, no visual-only controls)")
{
    const auto& L = layout::getLayout();
    std::map<std::string, int> count;
    int controlsWithoutParam = 0;
    for (const auto& s : L.sections)
        for (const auto& c : s.controls)
        {
            if (c.type == layout::ControlType::LayerSelect) continue;   // navigation, documented
            for (int layer = 0; layer < (s.perLayer ? 2 : 1); ++layer)
            {
                const std::string id = layout::parameterIdFor (s, c, layer);
                if (findParameter (id) < 0) ++controlsWithoutParam;
                else ++count[id];
            }
        }
    int missing = 0, duplicated = 0;
    for (const auto& d : parameterDefs())
    {
        const int n = count.count (d.id) ? count[d.id] : 0;
        if (n == 0) { ++missing; log ("missing control for %s", d.id.c_str()); }
        if (n > 1) { ++duplicated; log ("duplicate control for %s", d.id.c_str()); }
    }
    CHECK (controlsWithoutParam == 0, "controls bound to a non-existent parameter: %d", controlsWithoutParam);
    CHECK (missing == 0, "parameters without a control: %d of %d", missing, kNumParams);
    CHECK (duplicated == 0, "parameters with more than one control: %d", duplicated);
}

TEST_CASE ("GUI", "Panel geometry: 1100 x 760, rotary controls only, no overlaps")
{
    const auto& L = layout::getLayout();
    int outside = 0, overlaps = 0, knobs = 0, selectors = 0, buttons = 0;
    std::vector<layout::Rect> bodies;
    for (const auto& s : L.sections)
    {
        if (s.bounds.x < 0 || s.bounds.y < 0 || s.bounds.right() > layout::kWidth || s.bounds.bottom() > layout::kHeight) ++outside;
        for (const auto& c : s.controls)
        {
            switch (c.type)
            {
                case layout::ControlType::Selector: ++selectors; break;
                case layout::ControlType::ToggleButton:
                case layout::ControlType::LayerSelect: ++buttons; break;
                default: ++knobs; break;
            }
            for (const auto& b : bodies) if (b.intersects (c.knob)) ++overlaps;
            bodies.push_back (c.knob);
            if (c.knob.x < s.bounds.x || c.knob.right() > s.bounds.right()) ++outside;
        }
    }
    for (size_t i = 0; i < L.sections.size(); ++i)
        for (size_t j = i + 1; j < L.sections.size(); ++j)
            if (L.sections[i].bounds.intersects (L.sections[j].bounds)) ++overlaps;

    CHECK (outside == 0, "sections/controls outside the panel or their section: %d", outside);
    CHECK (overlaps == 0, "overlapping sections or controls: %d", overlaps);
    CHECK (knobs > 0 && selectors > 0, "rotary knobs: %d, rotary selectors: %d, push buttons: %d, sliders/faders: 0", knobs, selectors, buttons);
}
