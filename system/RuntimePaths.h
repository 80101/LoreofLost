#pragma once
#include <Windows.h>
#include <ShlObj.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace RuntimePaths {
inline std::filesystem::path root;
inline std::filesystem::path userData;
inline bool smokeTest = false;
inline std::filesystem::path Settings(const char* name) { return userData / name; }
inline std::filesystem::path TemporarySettings(const std::filesystem::path& destination) {
    auto temporary = destination;
    temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    return temporary;
}
inline bool CommitSettings(std::ofstream& stream, const std::filesystem::path& destination) {
    stream.flush();
    const bool written = stream.good();
    stream.close();
    const auto temporary = TemporarySettings(destination);
    if (written && !stream.fail() && MoveFileExW(temporary.c_str(), destination.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    std::error_code ignored;
    std::filesystem::remove(temporary, ignored);
    return false;
}

inline void Initialize(bool validation = false) {
    smokeTest = validation;
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (!length || length >= buffer.size()) throw std::runtime_error("Cannot locate executable.");
    buffer.resize(length);
    root = std::filesystem::path(buffer).parent_path();
    for (int i = 0; i < 5; ++i) {
        if (std::filesystem::is_regular_file(root / "assets/texture/Title.png") &&
            std::filesystem::is_regular_file(root / "shader/unlitTextureVS.hlsl")) break;
        if (i == 4 || root == root.parent_path())
            throw std::runtime_error("Game data not found. Extract the complete ZIP before starting.");
        root = root.parent_path();
    }
    // Anchor existing relative asset paths to the installation, not the launcher.
    std::filesystem::current_path(root);
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &local)))
        throw std::runtime_error("Cannot locate the user settings folder.");
    userData = std::filesystem::path(local) / "LoreofLost";
    CoTaskMemFree(local);
    if (validation) userData /= "Validation";
    std::filesystem::create_directories(userData);
    for (const char* name : {"spacing_match_settings.json", "player_model_settings.json"}) {
        const auto destination = Settings(name);
        if (!std::filesystem::exists(destination))
            /** @details （詳細）同梱の初期設定はsettingsへ集約する。既存のユーザー設定は上書きしない。 */
            std::filesystem::copy_file(root / "assets/SaveDate/settings" / name, destination);
    }
}

inline void VerifyInstallation() {
    std::ifstream manifest(root / "runtime-files.txt");
    if (!manifest) throw std::runtime_error("runtime-files.txt is missing.");
    std::string line;
    while (std::getline(manifest, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const std::filesystem::path relative(std::u8string(
            reinterpret_cast<const char8_t*>(line.data()), line.size()));
        if (relative.is_absolute() || line.find("..") != std::string::npos ||
            !std::filesystem::is_regular_file(root / relative))
            throw std::runtime_error("Missing or invalid package file: " + line);
    }
    const auto probe = Settings("write-check.tmp");
    { std::ofstream output(probe); if (!(output << "ok")) throw std::runtime_error("Settings folder is not writable."); }
    std::filesystem::remove(probe);
}
}
