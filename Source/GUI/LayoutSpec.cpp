// =============================================================================
//  OSHTRO — LayoutSpec.cpp
// =============================================================================
#include "LayoutSpec.h"

#include "../Parameters/ParameterDefs.h"

#include <sstream>

namespace oshtro::layout
{
namespace
{
constexpr int kTitleHeight = 18;
constexpr int kLabelHeight = 12;
constexpr int kSectionGap = 6;

struct Item { const char* param; ControlType type; const char* label; };
struct SectionSpec { const char* title; bool perLayer; std::vector<Item> items; };

int choiceCount (const SectionSpec& spec, const Item& it)
{
    const std::string id = spec.perLayer ? std::string ("u_") + it.param : std::string (it.param);
    const int idx = findParameter (id);
    return idx < 0 ? 0 : parameterDefs()[(size_t) idx].numChoices();
}

float weightOf (const SectionSpec& spec, const Item& it)
{
    switch (it.type)
    {
        case ControlType::KnobLarge:    return 1.4f;
        case ControlType::KnobMedium:   return 1.0f;
        case ControlType::KnobSmall:    return 0.86f;
        case ControlType::Selector:     { const int n = choiceCount (spec, it); return n >= 6 ? 1.75f : (n >= 3 ? 1.3f : 1.1f); }
        case ControlType::ToggleButton: return 0.9f;
        case ControlType::LayerSelect:  return 1.0f;
    }
    return 1.0f;
}

/** Space a control needs above / below its body for printed legends. */
int legendAbove (ControlType t) { return t == ControlType::KnobLarge ? 17 : (t == ControlType::KnobMedium ? 15 : (t == ControlType::Selector ? 16 : 9)); }
int legendBelow (ControlType t) { return t == ControlType::KnobLarge ? 15 : (t == ControlType::KnobMedium ? 13 : (t == ControlType::Selector ? 4 : 8)); }

/** Lay out a row of sections between x0..x1, distributing width by control weights. Labels share one baseline per row. */
void layoutRow (std::vector<Section>& out, const std::vector<SectionSpec>& specs, int x0, int x1, int y, int h)
{
    float totalWeight = 0.0f;
    int maxAbove = 0, maxBody = 0, maxBelow = 0;
    for (const auto& s : specs)
        for (const auto& it : s.items)
        {
            totalWeight += weightOf (s, it);
            const int d = knobDiameter (it.type);
            if (d + legendAbove (it.type) + legendBelow (it.type) > maxAbove + maxBody + maxBelow)
            {
                maxAbove = legendAbove (it.type); maxBody = d; maxBelow = legendBelow (it.type);
            }
        }

    // shared vertical geometry of the row: [legend above][body][legend below][label]
    const int areaTop = y + kTitleHeight;
    const int areaH = h - kTitleHeight - 2;
    const int groupH = maxAbove + maxBody + maxBelow + kLabelHeight;
    const int groupTop = areaTop + (areaH - groupH) / 2;
    const int centreY = groupTop + maxAbove + maxBody / 2;
    const int labelY = groupTop + maxAbove + maxBody + maxBelow;

    const int available = (x1 - x0) - kSectionGap * (static_cast<int> (specs.size()) - 1);
    float x = static_cast<float> (x0);

    for (size_t si = 0; si < specs.size(); ++si)
    {
        const auto& spec = specs[si];
        float sw = 0.0f;
        for (const auto& it : spec.items) sw += weightOf (spec, it);
        const float width = static_cast<float> (available) * sw / totalWeight;

        Section s;
        s.title = spec.title;
        s.perLayer = spec.perLayer;
        s.bounds = { static_cast<int> (x + 0.5f), y, static_cast<int> (width + 0.5f), h };
        if (si + 1 == specs.size()) s.bounds.w = x1 - s.bounds.x;

        const float inner = static_cast<float> (s.bounds.w - 8);
        float cx = static_cast<float> (s.bounds.x + 4);
        for (const auto& it : spec.items)
        {
            const float cw = inner * weightOf (spec, it) / sw;
            Control c;
            c.param = it.param;
            c.type = it.type;
            c.label = it.label;
            c.bounds = { static_cast<int> (cx + 0.5f), areaTop, static_cast<int> (cw + 0.5f), labelY + kLabelHeight - areaTop };
            const int d = knobDiameter (it.type);
            c.knob = { c.bounds.centreX() - d / 2, centreY - d / 2, d, d };
            s.controls.push_back (c);
            cx += cw;
        }
        out.push_back (s);
        x += width + static_cast<float> (kSectionGap);
    }
}

Layout build()
{
    Layout L;
    const int left = 38, right = kWidth - 38;

    // ---- header
    L.header      = { left, 8, right - left, 58 };
    L.brandPlate  = { left + 4, 12, 250, 50 };
    L.presetBar   = { 316, 18, 460, 38 };
    L.learnButton = { 848, 22, 56, 30 };
    L.voiceMeter  = { 914, 20, 94, 34 };
    L.midiLamp    = { 1022, 25, 24, 24 };

    // ---- MPE switch in the header (untitled section: a single toggle)
    {
        Section s;
        s.title = "";
        s.bounds = { 784, 18, 58, 38 };
        Control c;
        c.param = "mpe";
        c.type = ControlType::ToggleButton;
        c.label = "MPE";
        c.bounds = s.bounds;
        c.knob = { 788, 22, 50, 30 };
        s.controls.push_back (c);
        L.sections.push_back (s);
    }

    // ---- layer selector column (navigation + layer ON switches)
    L.layerColumn = { left, 74, 88, 372 };
    {
        Section s;
        s.title = "LAYER";
        s.bounds = L.layerColumn;
        const int cx = L.layerColumn.centreX();
        auto addButton = [&] (const char* param, ControlType t, const char* label, int y, int layer)
        {
            Control c;
            c.param = param;
            c.type = t;
            c.label = label;
            c.layerIndex = layer;
            c.bounds = { L.layerColumn.x + 4, y, L.layerColumn.w - 8, 76 };
            c.knob = t == ControlType::LayerSelect ? Rect { cx - 32, y + 4, 64, 44 } : Rect { cx - 20, y + 10, 40, 24 };
            s.controls.push_back (c);
        };
        addButton ("",     ControlType::LayerSelect,  "UPPER  I",  96, 0);
        addButton ("u_on", ControlType::ToggleButton, "I  ON",    170, 0);
        addButton ("",     ControlType::LayerSelect,  "LOWER  II", 262, 1);
        addButton ("l_on", ControlType::ToggleButton, "II  ON",   336, 1);
        L.sections.push_back (s);
    }

    using T = ControlType;
    const int lx0 = left + 96, lx1 = right;

    layoutRow (L.sections, {
        { "OSCILLATOR", true, { { "feet", T::Selector, "FEET" }, { "tune", T::KnobMedium, "TUNE" }, { "fine", T::KnobSmall, "FINE" },
                                { "drift", T::KnobSmall, "DRIFT" }, { "pw", T::KnobMedium, "PW" },
                                { "pwm_rate", T::KnobSmall, "PWM RATE" }, { "pwm_depth", T::KnobSmall, "PWM DEPTH" } } },
        { "WAVE MIXER", true, { { "saw", T::KnobMedium, "SAW" }, { "square", T::KnobMedium, "SQUARE" }, { "pulse", T::KnobMedium, "PULSE" },
                                { "tri", T::KnobMedium, "TRIANGLE" }, { "sine", T::KnobMedium, "SINE" }, { "sub", T::KnobMedium, "SUB" },
                                { "noise", T::KnobMedium, "NOISE" } } } },
        lx0, lx1, 74, 122);

    layoutRow (L.sections, {
        { "FILTERS", true, { { "hpf_cutoff", T::KnobLarge, "HPF" }, { "hpf_res", T::KnobSmall, "RES H" },
                             { "lpf_cutoff", T::KnobLarge, "LPF" }, { "lpf_res", T::KnobSmall, "RES L" },
                             { "key_track", T::KnobSmall, "KEY TRK" } } },
        { "FILTER ENVELOPE", true, { { "feg_il", T::KnobMedium, "IL" }, { "feg_al", T::KnobMedium, "AL" },
                                     { "feg_attack", T::KnobMedium, "ATTACK" }, { "feg_decay", T::KnobMedium, "DECAY" },
                                     { "feg_sustain", T::KnobMedium, "SUSTAIN" }, { "feg_release", T::KnobMedium, "RELEASE" },
                                     { "feg_amount", T::KnobMedium, "AMOUNT" } } } },
        lx0, lx1, 200, 122);

    layoutRow (L.sections, {
        { "PITCH ENVELOPE", true, { { "peg_amount", T::KnobMedium, "AMOUNT" }, { "peg_attack", T::KnobSmall, "ATTACK" },
                                    { "peg_decay", T::KnobSmall, "DECAY" }, { "peg_sustain", T::KnobSmall, "SUSTAIN" },
                                    { "peg_release", T::KnobSmall, "RELEASE" } } },
        { "AMP ENVELOPE", true, { { "aeg_attack", T::KnobMedium, "ATTACK" }, { "aeg_decay", T::KnobMedium, "DECAY" },
                                  { "aeg_sustain", T::KnobMedium, "SUSTAIN" }, { "aeg_release", T::KnobMedium, "RELEASE" } } },
        { "TOUCH RESPONSE", true, { { "vel_brilliance", T::KnobSmall, "INIT BRIL" }, { "vel_level", T::KnobSmall, "INIT LVL" },
                                    { "at_brilliance", T::KnobSmall, "AFTER BRIL" }, { "at_level", T::KnobSmall, "AFTER LVL" } } } },
        lx0, lx1, 326, 120);

    // ---- global rows
    layoutRow (L.sections, {
        { "LFO", false, { { "lfo_wave", T::Selector, "WAVE" }, { "lfo_rate", T::KnobMedium, "RATE" }, { "lfo_delay", T::KnobSmall, "DELAY" },
                          { "lfo_depth", T::KnobSmall, "DEPTH" }, { "lfo_pitch", T::KnobSmall, "PITCH" },
                          { "lfo_filter", T::KnobSmall, "FILTER" }, { "lfo_amp", T::KnobSmall, "AMP" }, { "lfo_sync", T::Selector, "SYNC" } } },
        { "RING MODULATOR", false, { { "ring_amount", T::KnobSmall, "AMOUNT" }, { "ring_freq", T::KnobMedium, "FREQ" },
                                     { "ring_balance", T::KnobSmall, "BALANCE" }, { "ring_mix", T::KnobMedium, "MIX" },
                                     { "ring_attack", T::KnobSmall, "ATTACK" }, { "ring_decay", T::KnobSmall, "DECAY" } } },
        { "CHORUS / TREMOLO", false, { { "fx_mode", T::Selector, "MODE" }, { "fx_rate", T::KnobSmall, "SPEED" },
                                       { "fx_depth", T::KnobSmall, "DEPTH" } } },
        { "KEYBOARD CONTROL", false, { { "kbd_brill_low", T::KnobSmall, "BRIL LO" }, { "kbd_brill_high", T::KnobSmall, "BRIL HI" },
                                       { "kbd_level_low", T::KnobSmall, "LVL LO" }, { "kbd_level_high", T::KnobSmall, "LVL HI" } } } },
        left, right, 456, 144);

    layoutRow (L.sections, {
        { "PERFORMANCE", false, { { "voice_mode", T::Selector, "MODE" }, { "voices", T::KnobSmall, "VOICES" },
                                  { "unison_detune", T::KnobSmall, "UNI DET" }, { "glide_time", T::KnobMedium, "GLIDE" },
                                  { "glide_mode", T::Selector, "GLIDE MODE" }, { "bend_range", T::KnobSmall, "BEND" },
                                  { "at_vibrato", T::KnobSmall, "AT VIB" }, { "mw_vibrato", T::KnobSmall, "MW VIB" } } },
        { "LAYER MIXER", false, { { "u_volume", T::KnobMedium, "I VOL" }, { "u_pan", T::KnobSmall, "I PAN" },
                                  { "l_volume", T::KnobMedium, "II VOL" }, { "l_pan", T::KnobSmall, "II PAN" },
                                  { "balance", T::KnobSmall, "BALANCE" }, { "detune", T::KnobSmall, "DETUNE" } } },
        { "OUTPUT", false, { { "brilliance", T::KnobLarge, "BRILLIANCE" }, { "resonance", T::KnobLarge, "RESONANCE" },
                             { "quality", T::Selector, "QUALITY" }, { "master_vol", T::KnobLarge, "MASTER" } } } },
        left, right, 606, 146);

    return L;
}

void appendRect (std::ostringstream& os, const Rect& r)
{
    os << "{\"x\":" << r.x << ",\"y\":" << r.y << ",\"w\":" << r.w << ",\"h\":" << r.h << '}';
}

const char* typeName (ControlType t)
{
    switch (t)
    {
        case ControlType::KnobLarge: return "knobL";
        case ControlType::KnobMedium: return "knobM";
        case ControlType::KnobSmall: return "knobS";
        case ControlType::Selector: return "selector";
        case ControlType::ToggleButton: return "toggle";
        case ControlType::LayerSelect: return "layerSelect";
    }
    return "?";
}

std::string escape (const std::string& s)
{
    std::string o;
    for (char c : s)
    {
        if (c == '"' || c == '\\') o += '\\';
        o += c;
    }
    return o;
}
} // namespace

int knobDiameter (ControlType type) noexcept
{
    switch (type)
    {
        case ControlType::KnobLarge:  return 56;
        case ControlType::KnobMedium: return 42;
        case ControlType::KnobSmall:  return 34;
        case ControlType::Selector:   return 38;
        default:                      return 40;
    }
}

const Layout& getLayout()
{
    static const Layout layout = build();
    return layout;
}

std::string parameterIdFor (const Section& s, const Control& c, int layer)
{
    if (c.param.empty()) return {};
    if (! s.perLayer) return c.param;
    return std::string (layer == 0 ? "u_" : "l_") + c.param;
}

std::string toJson (const float* values)
{
    const auto& L = getLayout();
    const auto& defs = parameterDefs();
    std::ostringstream os;
    os << "{\"width\":" << kWidth << ",\"height\":" << kHeight << ",\"header\":";
    appendRect (os, L.header);
    os << ",\"brandPlate\":"; appendRect (os, L.brandPlate);
    os << ",\"presetBar\":"; appendRect (os, L.presetBar);
    os << ",\"learnButton\":"; appendRect (os, L.learnButton);
    os << ",\"voiceMeter\":"; appendRect (os, L.voiceMeter);
    os << ",\"midiLamp\":"; appendRect (os, L.midiLamp);
    os << ",\"sections\":[";
    for (size_t i = 0; i < L.sections.size(); ++i)
    {
        const auto& s = L.sections[i];
        if (i) os << ',';
        os << "{\"title\":\"" << escape (s.title) << "\",\"perLayer\":" << (s.perLayer ? "true" : "false") << ",\"bounds\":";
        appendRect (os, s.bounds);
        os << ",\"controls\":[";
        for (size_t j = 0; j < s.controls.size(); ++j)
        {
            const auto& c = s.controls[j];
            if (j) os << ',';
            const std::string id = parameterIdFor (s, c, 0);
            const int idx = id.empty() ? -1 : findParameter (id);
            os << "{\"param\":\"" << escape (id) << "\",\"type\":\"" << typeName (c.type) << "\",\"label\":\""
               << escape (c.label) << "\",\"layer\":" << c.layerIndex << ",\"bounds\":";
            appendRect (os, c.bounds);
            os << ",\"knob\":";
            appendRect (os, c.knob);
            if (idx >= 0)
            {
                const auto& d = defs[(size_t) idx];
                os << ",\"name\":\"" << escape (d.name) << "\",\"min\":" << d.minValue << ",\"max\":" << d.maxValue
                   << ",\"def\":" << d.defaultValue << ",\"bipolar\":" << (d.showsBipolarScale() ? "true" : "false");
                // value for each layer (globals repeat the same value)
                os << ",\"norm\":[";
                for (int layer = 0; layer < 2; ++layer)
                {
                    const int k = findParameter (parameterIdFor (s, c, layer));
                    const float v = values != nullptr ? values[k] : defs[(size_t) k].defaultValue;
                    os << (layer ? "," : "") << defs[(size_t) k].toNormalised (v);
                }
                os << "],\"value\":[";
                for (int layer = 0; layer < 2; ++layer)
                {
                    const int k = findParameter (parameterIdFor (s, c, layer));
                    const float v = values != nullptr ? values[k] : defs[(size_t) k].defaultValue;
                    os << (layer ? "," : "") << '"' << escape (formatValue (defs[(size_t) k], v)) << '"';
                }
                os << "],\"choices\":[";
                for (size_t k = 0; k < d.choices.size(); ++k)
                    os << (k ? "," : "") << '"' << escape (d.choices[k]) << '"';
                os << ']';
            }
            os << '}';
        }
        os << "]}";
    }
    os << "]}";
    return os.str();
}

} // namespace oshtro::layout
