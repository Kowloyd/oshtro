// =============================================================================
//  OSHTRO — ParameterDefs.cpp
// =============================================================================
#include "ParameterDefs.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace oshtro
{
namespace
{
std::vector<std::string> splitChoices (const char* list)
{
    std::vector<std::string> out;
    std::string current;
    for (const char* c = list; *c != 0; ++c)
    {
        if (*c == '|') { out.push_back (current); current.clear(); }
        else current += *c;
    }
    if (! current.empty()) out.push_back (current);
    return out;
}

std::string upper (std::string s)
{
    for (auto& c : s) c = static_cast<char> (std::toupper (static_cast<unsigned char> (c)));
    return s;
}

/** Short knob label: drop the envelope / module prefix that the section title already shows. */
std::string makeShortName (const std::string& name)
{
    static const char* prefixes[] = { "FEG ", "PEG ", "AEG ", "LFO ", "Ring ", "Chorus ", "Key " };
    std::string s = name;
    for (auto* p : prefixes)
    {
        const std::string ps (p);
        if (s.rfind (ps, 0) == 0) { s = s.substr (ps.size()); break; }
    }
    return upper (s);
}

std::vector<ParamDef> buildDefs()
{
    std::vector<ParamDef> defs;
    defs.reserve (kNumParams);

    int local = 0;
#define OSHTRO_GLOBAL_DEF(e, id, name, section, kind, mn, mx, df, centre, step, unit, choices)                          \
    defs.push_back (ParamDef { id, name, makeShortName (name), section, ParamKind::kind, mn, mx, df, centre, step,     \
                               ParamUnit::unit, splitChoices (choices), -1, local++ });
    OSHTRO_GLOBAL_PARAMS (OSHTRO_GLOBAL_DEF)
#undef OSHTRO_GLOBAL_DEF

    for (int l = 0; l < kNumLayers; ++l)
    {
        const std::string prefix = layerPrefix (static_cast<Layer> (l));
        const std::string namePrefix = l == 0 ? "Upper " : "Lower ";
        local = 0;
#define OSHTRO_LAYER_DEF(e, id, name, section, kind, mn, mx, df, centre, step, unit, choices)                           \
        defs.push_back (ParamDef { prefix + id, namePrefix + name, makeShortName (name), section, ParamKind::kind, mn, \
                                   mx, df, centre, step, ParamUnit::unit, splitChoices (choices), l, local++ });
        OSHTRO_LAYER_PARAMS (OSHTRO_LAYER_DEF)
#undef OSHTRO_LAYER_DEF
    }
    return defs;
}

std::string trim (const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace (static_cast<unsigned char> (s[a]))) ++a;
    while (b > a && std::isspace (static_cast<unsigned char> (s[b - 1]))) --b;
    return s.substr (a, b - a);
}

std::string lower (std::string s)
{
    for (auto& c : s) c = static_cast<char> (std::tolower (static_cast<unsigned char> (c)));
    return s;
}
} // namespace

// -----------------------------------------------------------------------------------------------------------------------
const char* layerPrefix (Layer layer) noexcept { return layer == Layer::Upper ? "u_" : "l_"; }

const std::vector<ParamDef>& parameterDefs()
{
    static const std::vector<ParamDef> defs = buildDefs();
    return defs;
}

int findParameter (const std::string& id)
{
    static const std::unordered_map<std::string, int> lookup = []
    {
        std::unordered_map<std::string, int> m;
        const auto& d = parameterDefs();
        for (int i = 0; i < static_cast<int> (d.size()); ++i) m[d[(size_t) i].id] = i;
        return m;
    }();
    auto it = lookup.find (id);
    return it == lookup.end() ? -1 : it->second;
}

std::array<float, kNumParams> defaultParameterValues()
{
    std::array<float, kNumParams> v {};
    const auto& d = parameterDefs();
    for (size_t i = 0; i < d.size(); ++i) v[i] = d[i].defaultValue;
    return v;
}

// -----------------------------------------------------------------------------------------------------------------------
float ParamDef::skew() const noexcept
{
    const float range = maxValue - minValue;
    if (skewCentre <= minValue || skewCentre >= maxValue || range <= 0.0f) return 1.0f;
    const float proportion = (skewCentre - minValue) / range;
    if (std::abs (proportion - 0.5f) < 1.0e-4f) return 1.0f;
    return std::log (0.5f) / std::log (proportion);
}

float ParamDef::toNormalised (float plain) const noexcept
{
    const float range = maxValue - minValue;
    if (range <= 0.0f) return 0.0f;
    float proportion = std::clamp ((snap (plain) - minValue) / range, 0.0f, 1.0f);
    const float s = skew();
    if (s != 1.0f && proportion > 0.0f) proportion = std::exp (std::log (proportion) * s);
    return proportion;
}

float ParamDef::fromNormalised (float norm) const noexcept
{
    float proportion = std::clamp (norm, 0.0f, 1.0f);
    const float s = skew();
    if (s != 1.0f && proportion > 0.0f) proportion = std::exp (std::log (proportion) / s);
    return snap (minValue + (maxValue - minValue) * proportion);
}

float ParamDef::snap (float plain) const noexcept
{
    float v = std::clamp (plain, minValue, maxValue);
    if (step > 0.0f) v = minValue + step * std::round ((v - minValue) / step);
    return std::clamp (v, minValue, maxValue);
}

// -----------------------------------------------------------------------------------------------------------------------
std::string formatValue (const ParamDef& def, float plain, int maxChars)
{
    char buf[64];
    const float v = def.snap (plain);

    if (def.kind == ParamKind::Choice || def.kind == ParamKind::Toggle)
    {
        const int idx = std::clamp (static_cast<int> (std::lround (v - def.minValue)), 0, std::max (0, def.numChoices() - 1));
        return def.choices.empty() ? std::to_string (idx) : def.choices[(size_t) idx];
    }

    switch (def.unit)
    {
        case ParamUnit::Hz:
            if (v >= 1000.0f) std::snprintf (buf, sizeof (buf), "%.2f kHz", v / 1000.0f);
            else if (v >= 100.0f) std::snprintf (buf, sizeof (buf), "%.0f Hz", v);
            else if (v >= 10.0f) std::snprintf (buf, sizeof (buf), "%.1f Hz", v);
            else std::snprintf (buf, sizeof (buf), "%.2f Hz", v);
            break;
        case ParamUnit::Seconds:
            if (def.id.find ("ring_decay") != std::string::npos && v >= def.maxValue - 1.0e-3f)
                std::snprintf (buf, sizeof (buf), "HOLD");
            else if (v < 1.0f) std::snprintf (buf, sizeof (buf), "%.0f ms", v * 1000.0f);
            else std::snprintf (buf, sizeof (buf), "%.2f s", v);
            break;
        case ParamUnit::Semitones:
            if (def.step >= 1.0f) std::snprintf (buf, sizeof (buf), "%+d st", static_cast<int> (std::lround (v)));
            else std::snprintf (buf, sizeof (buf), "%+.1f st", v);
            if (def.minValue >= 0.0f) std::snprintf (buf, sizeof (buf), "%d st", static_cast<int> (std::lround (v)));
            break;
        case ParamUnit::Cents:
            std::snprintf (buf, sizeof (buf), def.minValue < 0.0f ? "%+.1f ct" : "%.1f ct", v);
            break;
        case ParamUnit::Decibels:
            if (v <= def.minValue + 1.0e-3f) std::snprintf (buf, sizeof (buf), "-inf dB");
            else std::snprintf (buf, sizeof (buf), "%.1f dB", v);
            break;
        case ParamUnit::Percent:
            if (def.maxValue <= 1.0f) std::snprintf (buf, sizeof (buf), "%.0f %%", v * 100.0f);
            else std::snprintf (buf, sizeof (buf), "%.0f %%", v);
            break;
        case ParamUnit::Octaves:
            std::snprintf (buf, sizeof (buf), "%+.2f oct", v);
            break;
        case ParamUnit::None:
        default:
            if (def.step >= 1.0f) std::snprintf (buf, sizeof (buf), "%d", static_cast<int> (std::lround (v)));
            else if (def.isBipolar()) std::snprintf (buf, sizeof (buf), "%+.2f", v);
            else std::snprintf (buf, sizeof (buf), "%.2f", v);
            break;
    }

    std::string s (buf);
    if (maxChars > 0 && static_cast<int> (s.size()) > maxChars) s.resize ((size_t) maxChars);
    return s;
}

bool parseValue (const ParamDef& def, const std::string& textIn, float& outPlain)
{
    const std::string text = trim (textIn);
    if (text.empty()) return false;

    if (def.kind == ParamKind::Choice || def.kind == ParamKind::Toggle)
    {
        const std::string t = lower (text);
        for (size_t i = 0; i < def.choices.size(); ++i)
            if (lower (def.choices[i]) == t) { outPlain = def.minValue + static_cast<float> (i); return true; }
        if (def.kind == ParamKind::Toggle)
        {
            if (t == "on" || t == "1" || t == "true")  { outPlain = 1.0f; return true; }
            if (t == "off" || t == "0" || t == "false") { outPlain = 0.0f; return true; }
        }
    }

    if (lower (text) == "hold" && def.unit == ParamUnit::Seconds) { outPlain = def.maxValue; return true; }
    if (lower (text).find ("inf") != std::string::npos && def.unit == ParamUnit::Decibels) { outPlain = def.minValue; return true; }

    const char* begin = text.c_str();
    char* end = nullptr;
    double number = std::strtod (begin, &end);
    if (end == begin) return false;

    const std::string suffix = lower (trim (std::string (end)));
    double value = number;

    switch (def.unit)
    {
        case ParamUnit::Hz:
            if (! suffix.empty() && suffix[0] == 'k') value *= 1000.0;
            break;
        case ParamUnit::Seconds:
            if (suffix.rfind ("ms", 0) == 0) value /= 1000.0;
            break;
        case ParamUnit::Percent:
            if (def.maxValue <= 1.0f) value /= 100.0;   // user types "35" or "35 %"
            break;
        case ParamUnit::None:
            if (def.kind == ParamKind::Choice) value = std::round (value);
            break;
        default: break;
    }

    if (def.kind == ParamKind::Choice && def.unit == ParamUnit::None && ! def.choices.empty())
    {
        // numeric entry for choices is 1-based for humans ("2" => second choice)
        value = def.minValue + std::clamp (value - 1.0, 0.0, static_cast<double> (def.choices.size() - 1));
    }

    if (! std::isfinite (value)) return false;
    outPlain = def.snap (static_cast<float> (value));
    return true;
}

} // namespace oshtro
