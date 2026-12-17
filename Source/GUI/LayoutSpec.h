// =============================================================================
//  OSHTRO — LayoutSpec.h
//
//  Framework-free description of the 1100 x 760 front panel. The JUCE editor
//  builds its components from this table, the layout tool exports it as JSON
//  for previews/documentation, and the tests verify that every parameter has
//  exactly one control on the panel (no hidden or visual-only controls).
// =============================================================================
#pragma once

#include <string>
#include <vector>

namespace oshtro::layout
{
constexpr int kWidth = 1100;
constexpr int kHeight = 760;

struct Rect
{
    int x = 0, y = 0, w = 0, h = 0;
    int right() const noexcept { return x + w; }
    int bottom() const noexcept { return y + h; }
    int centreX() const noexcept { return x + w / 2; }
    bool intersects (const Rect& o) const noexcept
    {
        return x < o.right() && o.x < right() && y < o.bottom() && o.y < bottom();
    }
};

enum class ControlType
{
    KnobLarge,      // main tone controls (cutoffs, master)
    KnobMedium,     // standard parameters
    KnobSmall,      // fine / secondary parameters
    Selector,       // stepped "chicken-head" rotary switch for choice parameters
    ToggleButton,   // cream back-lit push button bound to a toggle parameter
    LayerSelect     // cream back-lit button that selects which layer is shown (navigation)
};

struct Control
{
    std::string param;     // global id, or layer suffix (e.g. "lpf_cutoff") when the section is per-layer
    ControlType type = ControlType::KnobMedium;
    std::string label;     // engraved label under the control
    Rect bounds;           // full cell (knob + scale + label)
    Rect knob;             // the rotary body itself (square)
    int layerIndex = -1;   // for LayerSelect / layer toggles in the selector column
};

struct Section
{
    std::string title;
    Rect bounds;
    bool perLayer = false;  // controls are instantiated for the selected layer
    std::vector<Control> controls;
};

struct Layout
{
    Rect header;            // brand plate + preset bar + learn + lamps
    Rect brandPlate;
    Rect presetBar;
    Rect learnButton;
    Rect midiLamp;
    Rect voiceMeter;
    Rect layerColumn;
    std::vector<Section> sections;
};

/** The panel layout (computed once). */
const Layout& getLayout();

/** Diameter of the rotary body for a control type. */
int knobDiameter (ControlType type) noexcept;

/** Full parameter id of a control in a section (adds "u_" / "l_" for per-layer sections). */
std::string parameterIdFor (const Section& s, const Control& c, int layer);

/** JSON export (used by Tools/DumpLayout and the HTML preview). `values` = plain parameter array or nullptr (defaults). */
std::string toJson (const float* values = nullptr);

} // namespace oshtro::layout
