// =============================================================================
//  OSHTRO — PresetManager.h
//
//  Factory + user presets with categories. Framework-free (std::filesystem),
//  so it is fully unit-tested without JUCE. A preset stores the COMPLETE
//  instrument state (every parameter of both layers and all global sections)
//  as human-readable text:
//
//      OSHTRO-PRESET 1
//      name=Blade Brass
//      category=Brass
//      u_lpf_cutoff=640
//      ...
//
//  Unknown ids are ignored and missing ids fall back to defaults, so presets
//  stay loadable when parameters are added in future versions.
//  NOTE: file I/O must only be called from the message thread.
// =============================================================================
#pragma once

#include "../Parameters/ParameterDefs.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace oshtro
{

struct PresetData
{
    std::string name;
    std::string category;
    std::array<float, kNumParams> values {};
};

struct PresetInfo
{
    std::string name;
    std::string category;
    bool isFactory = false;
    std::filesystem::path file;   // empty for factory presets
};

class PresetManager
{
public:
    static constexpr const char* kExtension = ".oshtro";

    explicit PresetManager (std::filesystem::path userPresetDirectory);

    /** Rebuild the list (factory first, then user presets), sorted by category then name. */
    void rescan();

    const std::vector<PresetInfo>& getPresets() const noexcept { return presets; }
    std::vector<std::string> getCategories() const;
    int indexOf (const std::string& name, const std::string& category) const;
    int nextIndex (int current) const noexcept;
    int previousIndex (int current) const noexcept;

    bool load (int index, PresetData& out) const;
    bool save (const std::string& name, const std::string& category, const float* values, std::string& error);
    bool rename (int index, const std::string& newName, std::string& error);
    bool remove (int index, std::string& error);

    const std::filesystem::path& getUserDirectory() const noexcept { return userDir; }

    // ---- (de)serialisation, also used for the plugin state blob
    static std::string serialise (const std::string& name, const std::string& category, const float* values);
    static bool parse (const std::string& text, PresetData& out);
    static std::string sanitiseFileName (const std::string& name);

    /** Factory bank (compiled in). */
    static const std::vector<PresetData>& factoryPresets();
    /** Unknown ids referenced by the factory bank (must be empty — checked by the unit tests). */
    static std::vector<std::string> factoryValidationErrors();

private:
    std::filesystem::path userDir;
    std::vector<PresetInfo> presets;
};

} // namespace oshtro
