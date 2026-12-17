// =============================================================================
//  OSHTRO — MidiCCMap.cpp
// =============================================================================
#include "MidiCCMap.h"

#include <sstream>

namespace oshtro
{

MidiCCMap::MidiCCMap()
{
    for (auto& a : ccToParam) a.store (-1);
    setDefaults();
}

bool MidiCCMap::isReserved (int cc) noexcept
{
    // 0/32 bank select, 1 mod wheel, 64 sustain, 120-127 channel mode messages
    return cc < 0 || cc > 127 || cc == 0 || cc == 32 || cc == 1 || cc == 64 || cc >= 120;
}

void MidiCCMap::clearAll() noexcept
{
    for (auto& a : ccToParam) a.store (-1);
}

void MidiCCMap::setDefaults() noexcept
{
    clearAll();
    assign (7,  gIndex (GP::MasterVolume));
    assign (74, gIndex (GP::Brilliance));
    assign (71, gIndex (GP::Resonance));
    assign (5,  gIndex (GP::GlideTime));
    assign (8,  gIndex (GP::LayerBalance));
    assign (76, gIndex (GP::LfoRate));
    assign (77, gIndex (GP::LfoPitch));
    assign (78, gIndex (GP::LfoDelay));
    assign (93, gIndex (GP::FxDepth));
}

bool MidiCCMap::assign (int cc, int paramIndex) noexcept
{
    if (isReserved (cc) || paramIndex < 0 || paramIndex >= kNumParams) return false;
    clearParameter (paramIndex);
    ccToParam[(size_t) cc].store (paramIndex);
    return true;
}

void MidiCCMap::clearParameter (int paramIndex) noexcept
{
    for (auto& a : ccToParam)
        if (a.load() == paramIndex) a.store (-1);
}

int MidiCCMap::getParameterForCC (int cc) const noexcept
{
    return (cc < 0 || cc > 127) ? -1 : ccToParam[(size_t) cc].load();
}

int MidiCCMap::getCCForParameter (int paramIndex) const noexcept
{
    for (int cc = 0; cc < 128; ++cc)
        if (ccToParam[(size_t) cc].load() == paramIndex) return cc;
    return -1;
}

int MidiCCMap::handleController (int cc) noexcept
{
    if (cc < 0 || cc > 127) return -1;
    const int armed = learnTarget.load();
    if (armed >= 0 && ! isReserved (cc))
    {
        int expected = armed;
        if (learnTarget.compare_exchange_strong (expected, -1))
            assign (cc, armed);
    }
    return ccToParam[(size_t) cc].load();
}

std::string MidiCCMap::serialise() const
{
    std::ostringstream os;
    const auto& defs = parameterDefs();
    bool first = true;
    for (int cc = 0; cc < 128; ++cc)
    {
        const int p = ccToParam[(size_t) cc].load();
        if (p < 0) continue;
        if (! first) os << ';';
        os << cc << '=' << defs[(size_t) p].id;
        first = false;
    }
    return os.str();
}

bool MidiCCMap::deserialise (const std::string& text)
{
    clearAll();
    std::istringstream is (text);
    std::string item;
    bool ok = true;
    while (std::getline (is, item, ';'))
    {
        const auto eq = item.find ('=');
        if (eq == std::string::npos) { ok = false; continue; }
        int cc = -1;
        try { cc = std::stoi (item.substr (0, eq)); } catch (...) { ok = false; continue; }
        const int p = findParameter (item.substr (eq + 1));
        if (p < 0 || ! assign (cc, p)) ok = false;
    }
    return ok;
}

} // namespace oshtro
