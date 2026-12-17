/** @file
 * @brief （概要）実行環境と開発環境の資源・設定パスを検証するテスト。
 */
#include "../system/platform/RuntimePaths.h"
#include <cassert>
#include <iostream>

static std::string Read(const std::filesystem::path& path) {
    std::ifstream input(path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
int main() {
    const auto folder = std::filesystem::current_path() / "bld" /
        (L"設定 保存テスト " + std::to_wstring(GetCurrentProcessId()));
    assert(std::filesystem::create_directory(folder));
    RuntimePaths::userData = folder;
    const auto destination = RuntimePaths::Settings("settings.json");
    { std::ofstream original(destination); original << "original"; }
    {
        std::ofstream failed(RuntimePaths::TemporarySettings(destination));
        failed << "incomplete";
        failed.setstate(std::ios::badbit);
        assert(!RuntimePaths::CommitSettings(failed, destination));
        assert(Read(destination) == "original");
    }
    {
        std::ofstream complete(RuntimePaths::TemporarySettings(destination));
        complete << "replacement";
        assert(RuntimePaths::CommitSettings(complete, destination));
        assert(Read(destination) == "replacement");
        assert(!std::filesystem::exists(RuntimePaths::TemporarySettings(destination)));
    }
    std::filesystem::remove(destination);
    std::filesystem::remove(folder);
    std::cout << "PASS: Unicode save path, atomic replacement, failed write preserves settings\n";
}
