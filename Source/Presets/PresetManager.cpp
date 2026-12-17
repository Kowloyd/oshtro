// =============================================================================
//  OSHTRO — PresetManager.cpp
// =============================================================================
#include "PresetManager.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

namespace oshtro
{
namespace fs = std::filesystem;

namespace
{
std::string trim (const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace (static_cast<unsigned char> (s[a]))) ++a;
    while (b > a && std::isspace (static_cast<unsigned char> (s[b - 1]))) --b;
    return s.substr (a, b - a);
}

std::string lowerCopy (std::string s)
{
    for (auto& c : s) c = static_cast<char> (std::tolower (static_cast<unsigned char> (c)));
    return s;
}

bool readFile (const fs::path& p, std::string& out)
{
    std::ifstream in (p, std::ios::binary);
    if (! in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}
} // namespace

PresetManager::PresetManager (fs::path userPresetDirectory) : userDir (std::move (userPresetDirectory))
{
    std::error_code ec;
    fs::create_directories (userDir, ec);
    rescan();
}

// -----------------------------------------------------------------------------------------------------------------------
std::string PresetManager::serialise (const std::string& name, const std::string& category, const float* values)
{
    std::ostringstream os;
    os << "OSHTRO-PRESET 1\n";
    os << "name=" << name << '\n';
    os << "category=" << category << '\n';
    os << std::setprecision (9);
    const auto& defs = parameterDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        os << defs[i].id << '=' << values[i] << '\n';
    return os.str();
}

bool PresetManager::parse (const std::string& text, PresetData& out)
{
    std::istringstream is (text);
    std::string line;
    if (! std::getline (is, line) || trim (line).rfind ("OSHTRO-PRESET", 0) != 0) return false;

    out.values = defaultParameterValues();
    out.name = "Untitled";
    out.category = "User";
    const auto& defs = parameterDefs();

    while (std::getline (is, line))
    {
        line = trim (line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find ('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim (line.substr (0, eq));
        const std::string value = trim (line.substr (eq + 1));
        if (key == "name") { out.name = value; continue; }
        if (key == "category") { out.category = value; continue; }
        const int idx = findParameter (key);
        if (idx < 0) continue;   // forward compatibility: ignore unknown parameters
        char* end = nullptr;
        const float v = std::strtof (value.c_str(), &end);
        if (end == value.c_str() || ! std::isfinite (v)) continue;
        out.values[(size_t) idx] = defs[(size_t) idx].snap (v);
    }
    return true;
}

std::string PresetManager::sanitiseFileName (const std::string& name)
{
    std::string s;
    for (char c : trim (name))
    {
        const auto u = static_cast<unsigned char> (c);
        if (std::isalnum (u) || c == ' ' || c == '-' || c == '_' || c == '.' || u >= 0x80) s += c;
        else s += '_';
    }
    while (! s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back();
    if (s.empty()) s = "Untitled";
    if (s.size() > 64) s.resize (64);
    return s;
}

// -----------------------------------------------------------------------------------------------------------------------
void PresetManager::rescan()
{
    presets.clear();
    for (const auto& f : factoryPresets())
        presets.push_back ({ f.name, f.category, true, {} });

    std::vector<PresetInfo> user;
    std::error_code ec;
    if (fs::is_directory (userDir, ec))
    {
        for (const auto& entry : fs::recursive_directory_iterator (userDir, ec))
        {
            if (! entry.is_regular_file() || entry.path().extension() != kExtension) continue;
            std::string text;
            PresetData data;
            if (readFile (entry.path(), text) && parse (text, data))
                user.push_back ({ data.name, data.category, false, entry.path() });
        }
    }

    auto byCategoryName = [] (const PresetInfo& a, const PresetInfo& b)
    {
        const auto ca = lowerCopy (a.category), cb = lowerCopy (b.category);
        if (ca != cb) return ca < cb;
        return lowerCopy (a.name) < lowerCopy (b.name);
    };
    std::stable_sort (presets.begin(), presets.end(), byCategoryName);
    std::sort (user.begin(), user.end(), byCategoryName);
    presets.insert (presets.end(), user.begin(), user.end());
}

std::vector<std::string> PresetManager::getCategories() const
{
    std::vector<std::string> cats;
    std::set<std::string> seen;
    for (const auto& p : presets)
        if (seen.insert (lowerCopy (p.category)).second) cats.push_back (p.category);
    return cats;
}

int PresetManager::indexOf (const std::string& name, const std::string& category) const
{
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].name == name && (category.empty() || presets[i].category == category))
            return static_cast<int> (i);
    return -1;
}

int PresetManager::nextIndex (int current) const noexcept
{
    if (presets.empty()) return -1;
    return (current + 1 + static_cast<int> (presets.size())) % static_cast<int> (presets.size());
}

int PresetManager::previousIndex (int current) const noexcept
{
    if (presets.empty()) return -1;
    if (current < 0) return static_cast<int> (presets.size()) - 1;
    return (current - 1 + static_cast<int> (presets.size())) % static_cast<int> (presets.size());
}

bool PresetManager::load (int index, PresetData& out) const
{
    if (index < 0 || index >= static_cast<int> (presets.size())) return false;
    const auto& info = presets[(size_t) index];
    if (info.isFactory)
    {
        for (const auto& f : factoryPresets())
            if (f.name == info.name && f.category == info.category) { out = f; return true; }
        return false;
    }
    std::string text;
    return readFile (info.file, text) && parse (text, out);
}

bool PresetManager::save (const std::string& nameIn, const std::string& categoryIn, const float* values, std::string& error)
{
    const std::string name = trim (nameIn), category = trim (categoryIn).empty() ? "User" : trim (categoryIn);
    if (name.empty()) { error = "Preset name is empty."; return false; }
    for (const auto& p : presets)
        if (p.isFactory && lowerCopy (p.name) == lowerCopy (name))
        { error = "A factory preset with this name exists. Choose another name."; return false; }

    std::error_code ec;
    fs::create_directories (userDir, ec);
    const fs::path file = userDir / (sanitiseFileName (name) + kExtension);
    std::ofstream out (file, std::ios::binary | std::ios::trunc);
    if (! out) { error = "Cannot write " + file.string(); return false; }
    out << serialise (name, category, values);
    out.close();
    if (! out) { error = "Write failed: " + file.string(); return false; }
    rescan();
    return true;
}

bool PresetManager::rename (int index, const std::string& newNameIn, std::string& error)
{
    if (index < 0 || index >= static_cast<int> (presets.size())) { error = "Invalid preset."; return false; }
    const auto info = presets[(size_t) index];
    if (info.isFactory) { error = "Factory presets cannot be renamed."; return false; }
    const std::string newName = trim (newNameIn);
    if (newName.empty()) { error = "Preset name is empty."; return false; }

    PresetData data;
    if (! load (index, data)) { error = "Cannot read preset."; return false; }

    const fs::path newFile = userDir / (sanitiseFileName (newName) + kExtension);
    std::ofstream out (newFile, std::ios::binary | std::ios::trunc);
    if (! out) { error = "Cannot write " + newFile.string(); return false; }
    out << serialise (newName, data.category, data.values.data());
    out.close();

    std::error_code ec;
    if (fs::absolute (newFile, ec) != fs::absolute (info.file, ec)) fs::remove (info.file, ec);
    rescan();
    return true;
}

bool PresetManager::remove (int index, std::string& error)
{
    if (index < 0 || index >= static_cast<int> (presets.size())) { error = "Invalid preset."; return false; }
    const auto info = presets[(size_t) index];
    if (info.isFactory) { error = "Factory presets cannot be deleted."; return false; }
    std::error_code ec;
    if (! fs::remove (info.file, ec)) { error = "Cannot delete " + info.file.string(); return false; }
    rescan();
    return true;
}

} // namespace oshtro
