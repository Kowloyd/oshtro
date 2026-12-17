// =============================================================================
//  OSHTRO — MidiAndPresetTests.cpp
//  MIDI CC map / MIDI Learn, preset system, complete state round trip.
// =============================================================================
#include "MIDI/MidiCCMap.h"
#include "Presets/PresetManager.h"
#include "TestUtilities.h"

#include <filesystem>
#include <random>

using namespace oshtro;
using namespace oshtro::test;
namespace fs = std::filesystem;

namespace
{
fs::path freshTempDir (const char* name)
{
    const fs::path dir = fs::temp_directory_path() / (std::string ("oshtro_test_") + name);
    std::error_code ec;
    fs::remove_all (dir, ec);
    fs::create_directories (dir, ec);
    return dir;
}

std::array<float, kNumParams> randomState (unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    std::array<float, kNumParams> v {};
    const auto& defs = parameterDefs();
    for (size_t i = 0; i < defs.size(); ++i) v[i] = defs[i].fromNormalised (u (rng));
    return v;
}
} // namespace

TEST_CASE ("MIDI", "CC map: defaults, MIDI Learn, reserved controllers, serialisation")
{
    MidiCCMap map;
    CHECK (map.getParameterForCC (74) == gIndex (GP::Brilliance) && map.getParameterForCC (7) == gIndex (GP::MasterVolume),
           "defaults: CC74 -> %s, CC7 -> %s", parameterDefs()[(size_t) map.getParameterForCC (74)].id.c_str(),
           parameterDefs()[(size_t) map.getParameterForCC (7)].id.c_str());

    const int target = findParameter ("l_lpf_cutoff");
    map.armLearn (target);
    const int ignored = map.handleController (64);              // sustain pedal is reserved
    const int learned = map.handleController (21);
    CHECK (ignored == -1 && map.getLearnTarget() == -1 && learned == target && map.getCCForParameter (target) == 21,
           "learn: CC64 ignored (reserved), CC21 bound to %s, learn disarmed", parameterDefs()[(size_t) target].id.c_str());

    map.armLearn (target);
    map.handleController (22);
    CHECK (map.getParameterForCC (21) == -1 && map.getParameterForCC (22) == target, "re-learn moves the parameter from CC21 to CC22");

    const std::string blob = map.serialise();
    MidiCCMap restored;
    restored.clearAll();
    const bool ok = restored.deserialise (blob);
    int mismatches = 0;
    for (int cc = 0; cc < 128; ++cc) mismatches += restored.getParameterForCC (cc) != map.getParameterForCC (cc) ? 1 : 0;
    CHECK (ok && mismatches == 0, "serialise/deserialise: '%s' (%d mismatches)", blob.substr (0, 60).c_str(), mismatches);

    // CC value -> parameter value conversion uses the parameter's own (skewed) range
    const auto& d = parameterDefs()[(size_t) target];
    CHECK (std::abs (d.fromNormalised (64.0f / 127.0f) - 1000.0f) < 50.0f, "CC value 64 on LPF cutoff = %.0f Hz (knob centre)",
           d.fromNormalised (64.0f / 127.0f));
}

TEST_CASE ("Presets", "Factory bank is valid and complete")
{
    const auto errors = PresetManager::factoryValidationErrors();
    for (const auto& e : errors) log ("%s", e.c_str());
    CHECK (errors.empty(), "unknown ids referenced by factory presets: %d", (int) errors.size());
    const auto& bank = PresetManager::factoryPresets();
    CHECK (bank.size() >= 10, "%d factory presets", (int) bank.size());

    PresetManager pm (freshTempDir ("factory"));
    const auto cats = pm.getCategories();
    std::string list;
    for (const auto& c : cats) list += c + " ";
    CHECK (cats.size() >= 6, "%d categories: %s", (int) cats.size(), list.c_str());
}

TEST_CASE ("Presets", "Save, load, rename, delete, browse (user presets)")
{
    const auto dir = freshTempDir ("user");
    PresetManager pm (dir);
    const size_t factoryCount = pm.getPresets().size();
    const auto state = randomState (42);
    std::string err;

    CHECK (pm.save ("My Brass", "Brass", state.data(), err), "save 'My Brass' -> %s", err.empty() ? "ok" : err.c_str());
    CHECK (pm.save ("Night Pad", "Pads", randomState (7).data(), err), "save 'Night Pad' -> %s", err.empty() ? "ok" : err.c_str());
    std::string errFactory;
    const bool refusedSave = ! pm.save ("Blade Brass", "Brass", state.data(), errFactory);
    CHECK (refusedSave, "saving over a factory name is refused: \"%s\"", errFactory.c_str());
    CHECK (pm.getPresets().size() == factoryCount + 2, "list: %d factory + 2 user presets", (int) factoryCount);

    const int idx = pm.indexOf ("My Brass", "Brass");
    PresetData loaded;
    const bool ok = idx >= 0 && pm.load (idx, loaded);
    int diffs = 0;
    for (int i = 0; i < kNumParams; ++i) diffs += loaded.values[(size_t) i] != state[(size_t) i] ? 1 : 0;
    CHECK (ok && diffs == 0 && loaded.category == "Brass", "load restores all %d parameters exactly (%d differences)", kNumParams, diffs);

    err.clear();
    const bool renamedOk = pm.rename (idx, "My Brass II", err);
    CHECK (renamedOk && pm.indexOf ("My Brass II", "") >= 0 && pm.indexOf ("My Brass", "") < 0,
           "rename -> 'My Brass II' %s", err.empty() ? "ok" : err.c_str());
    PresetData renamed;
    pm.load (pm.indexOf ("My Brass II", ""), renamed);
    CHECK (renamed.values == state, "renamed preset keeps its sound");

    const int factoryIdx = pm.indexOf ("Init", "Init");
    std::string errRename, errRemove;
    const bool refused = ! pm.rename (factoryIdx, "X", errRename) && ! pm.remove (factoryIdx, errRemove);
    CHECK (refused, "factory presets are read-only (\"%s\" / \"%s\")", errRename.c_str(), errRemove.c_str());

    const bool removed = pm.remove (pm.indexOf ("My Brass II", ""), err);
    const int remaining = static_cast<int> (pm.getPresets().size());
    CHECK (removed && remaining == static_cast<int> (factoryCount) + 1, "delete -> %d presets remain (%d factory + 1 user)",
           remaining, (int) factoryCount);

    // browsing wraps around
    const int n = static_cast<int> (pm.getPresets().size());
    CHECK (pm.nextIndex (n - 1) == 0 && pm.previousIndex (0) == n - 1, "next/previous wrap around the %d presets", n);

    // persistence across instances (rescan from disk)
    PresetManager pm2 (dir);
    CHECK (pm2.indexOf ("Night Pad", "Pads") >= 0, "a new PresetManager finds the saved user preset on disk");
}

TEST_CASE ("Presets", "Complete instrument state round trip; forward/backward compatibility")
{
    int worst = 0;
    for (unsigned seed = 1; seed <= 20; ++seed)
    {
        const auto state = randomState (seed);
        PresetData back;
        PresetManager::parse (PresetManager::serialise ("S", "C", state.data()), back);
        int diffs = 0;
        for (int i = 0; i < kNumParams; ++i) diffs += back.values[(size_t) i] != state[(size_t) i] ? 1 : 0;
        worst = std::max (worst, diffs);
    }
    CHECK (worst == 0, "20 random complete states (both layers + globals) restored bit-exactly (worst: %d differences)", worst);

    PresetData p;
    const bool ok = PresetManager::parse ("OSHTRO-PRESET 1\nname=Old\ncategory=X\nu_lpf_cutoff=500\nfuture_param=3\n", p);
    CHECK (ok && p.values[(size_t) findParameter ("u_lpf_cutoff")] == 500.0f
           && p.values[(size_t) findParameter ("l_lpf_cutoff")] == parameterDefs()[(size_t) findParameter ("l_lpf_cutoff")].defaultValue,
           "unknown ids ignored, missing ids take defaults");
    PresetData bad;
    CHECK (! PresetManager::parse ("not a preset", bad), "foreign files are rejected");

    // a restored state sounds identical
    const auto state = randomState (99);
    PresetData back;
    PresetManager::parse (PresetManager::serialise ("S", "C", state.data()), back);
    Patch a; a.values = state;
    Patch b; b.values = back.values;
    a.set ("master_vol", -6); b.set ("master_vol", -6);
    const auto ra = render (a, noteScript (60, 0.8f, 0.3), 0.5);
    const auto rb = render (b, noteScript (60, 0.8f, 0.3), 0.5);
    CHECK (rmsDifference (ra.left, rb.left) == 0.0, "audio of original vs restored state: difference %.2e", rmsDifference (ra.left, rb.left));
}
