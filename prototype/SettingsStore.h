/** @file
 * @brief （概要）試作版スペーシング設定の保存・読込。本番のJSON設定とは別の実装。
 */
#pragma once

#include "SpacingSimulation.h"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace spacing {
struct SavedSettings {
    Settings combat;
    bool ranges = true, intentions = true, slow = false;
};
namespace settings_detail {
struct Number { const char* key; float* value; float min, max; };
struct Flag { const char* key; bool* value; };
inline auto Numbers(SavedSettings& saved) {
    auto& s = saved.combat;
    return std::array<Number, 15>{{
        {"territory_grace", &s.territoryGrace, .5f, 10},
        {"territory_damage_interval", &s.territoryDamageInterval, .25f, 5},
        {"range", &s.range, 130, 260}, {"speed", &s.speed, 160, 330},
        {"cycle", &s.cycle, .65f, 1.4f}, {"windup", &s.windup, .12f, .4f},
        {"reaction", &s.reaction, .08f, .45f}, {"commitment", &s.commitment, .2f, .8f},
        {"resource_interval", &s.resourceInterval, .5f, 30},
        {"poke_windup", &s.poke.windup, .05f, 2}, {"poke_recovery", &s.poke.recovery, 0, 3},
        {"poke_cooldown", &s.poke.cooldown, .5f, 10}, {"poke_range", &s.poke.range, 100, 600},
        {"poke_speed", &s.poke.speed, 100, 1800}, {"poke_radius", &s.poke.radius, 3, 45}
    }};
}
inline auto Flags(SavedSettings& saved) {
    return std::array<Flag, 7>{{
        {"territory_damage_enabled", &saved.combat.territoryDamageEnabled},
        {"poke_enabled", &saved.combat.pokeEnabled},
        {"telegraph_visible", &saved.combat.poke.telegraphVisible},
        {"projectile_visible", &saved.combat.poke.projectileVisible},
        {"show_ranges", &saved.ranges}, {"show_intentions", &saved.intentions}, {"slow", &saved.slow}
    }};
}
inline std::string Trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}
}

inline bool WriteSettings(std::ostream& out, SavedSettings saved) {
    out.imbue(std::locale::classic());
    out << "version=2\n" << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (const auto& item : settings_detail::Numbers(saved)) out << item.key << '=' << *item.value << '\n';
    for (const auto& item : settings_detail::Flags(saved)) out << item.key << '=' << (*item.value ? 1 : 0) << '\n';
    return static_cast<bool>(out);
}
inline bool ReadSettings(std::istream& in, SavedSettings& result) {
    SavedSettings candidate;
    const auto numbers = settings_detail::Numbers(candidate);
    const auto flags = settings_detail::Flags(candidate);
    std::set<std::string> seen;
    int version = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (line.size() > 256) return false;
        line = settings_detail::Trim(line);
        if (line.empty() || line.front() == '#') continue;
        const auto separator = line.find('=');
        if (separator == std::string::npos) return false;
        const auto key = settings_detail::Trim(line.substr(0, separator));
        const auto value = settings_detail::Trim(line.substr(separator + 1));
        if (key == "version") {
            if ((value != "1" && value != "2") || !seen.insert(key).second) return false;
            version = value == "1" ? 1 : 2;
        }
        for (const auto& item : numbers) if (key == item.key) {
            if (!seen.insert(key).second) return false;
            std::istringstream parser(value);
            parser.imbue(std::locale::classic());
            float number;
            if (!(parser >> number) || !std::isfinite(number) || number < item.min || number > item.max) return false;
            parser >> std::ws;
            if (!parser.eof()) return false;
            *item.value = number;
        }
        for (const auto& item : flags) if (key == item.key) {
            if (!seen.insert(key).second || (value != "0" && value != "1")) return false;
            *item.value = value == "1";
        }
    }
    // Never load a half-written file or partially update the live settings.
    if (in.bad() || version == 0) return false;
    if (version == 1) {
        // Preserve the user's previously saved tuning (including Q recovery).
        if (seen.contains("territory_grace") || seen.contains("territory_damage_interval") ||
            seen.contains("territory_damage_enabled") || seen.size() != 20) return false;
    } else if (seen.size() != numbers.size() + flags.size() + 1) return false;
    result = candidate;
    return true;
}
enum class SettingsLoad { Loaded, Missing, Invalid, Error };
inline SettingsLoad LoadSettings(const std::filesystem::path& path, SavedSettings& result) {
    std::error_code error;
    if (!std::filesystem::exists(path, error)) return error ? SettingsLoad::Error : SettingsLoad::Missing;
    std::ifstream in(path);
    if (!in) return SettingsLoad::Error;
    return ReadSettings(in, result) ? SettingsLoad::Loaded : SettingsLoad::Invalid;
}
inline bool SaveSettings(const std::filesystem::path& path, const SavedSettings& saved) {
    // Validate before replacing the previous settings, even for manually typed values.
    std::ostringstream serialized;
    if (!WriteSettings(serialized, saved)) return false;
    std::istringstream validation(serialized.str());
    SavedSettings validated;
    if (!ReadSettings(validation, validated)) return false;
    std::error_code error;
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
    auto temporary = path;
#ifdef _WIN32
    temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
#else
    temporary += ".tmp";
#endif
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << serialized.str();
        out.close();
        if (!out) { std::filesystem::remove(temporary, error); return false; }
    }
#ifdef _WIN32
    const bool replaced = MoveFileExW(temporary.c_str(), path.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::filesystem::rename(temporary, path, error);
    const bool replaced = !error;
#endif
    if (!replaced) std::filesystem::remove(temporary, error);
    return replaced;
}
}
