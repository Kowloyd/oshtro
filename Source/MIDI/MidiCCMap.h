// =============================================================================
//  OSHTRO — MidiCCMap.h
//
//  MIDI CC -> parameter mapping with MIDI Learn. Lock-free: the GUI arms a
//  learn target, the audio thread resolves incoming controllers. The map is
//  serialised into the plugin state so assignments survive sessions.
// =============================================================================
#pragma once

#include "../Parameters/ParameterDefs.h"

#include <array>
#include <atomic>
#include <string>

namespace oshtro
{

class MidiCCMap
{
public:
    MidiCCMap();

    /** Musically sensible defaults (CC7 volume, CC74 brilliance, CC71 resonance, ...). */
    void setDefaults() noexcept;
    void clearAll() noexcept;

    /** Assign `cc` to `paramIndex` (one CC per parameter; previous CC of that parameter is cleared). */
    bool assign (int cc, int paramIndex) noexcept;
    void clearParameter (int paramIndex) noexcept;
    int getParameterForCC (int cc) const noexcept;
    int getCCForParameter (int paramIndex) const noexcept;

    // ---- MIDI Learn (GUI thread arms, audio thread completes)
    void armLearn (int paramIndex) noexcept { learnTarget.store (paramIndex); }
    void cancelLearn() noexcept { learnTarget.store (-1); }
    int getLearnTarget() const noexcept { return learnTarget.load(); }

    /**
     * Audio thread: resolve a controller. If learn is armed and the CC is learnable,
     * the CC is bound to the armed parameter first. Returns the parameter index or -1.
     */
    int handleController (int cc) noexcept;

    /** CCs reserved for performance functions (mod wheel, sustain, mode messages ...). */
    static bool isReserved (int cc) noexcept;

    std::string serialise() const;
    bool deserialise (const std::string& text);

private:
    std::array<std::atomic<int>, 128> ccToParam;
    std::atomic<int> learnTarget { -1 };
};

} // namespace oshtro
