/** @file
 * @brief （概要）アプリケーションの起動入口と、初期画面サイズなど起動に使う共通定義。
 */
#include "Application.h"
#include "main.h"
#include "system/platform/RuntimePaths.h"
#include <iostream>

int main(int argc, char** argv)
{
    const bool verify = argc > 1 && std::string(argv[1]) == "--verify-installation";
    const bool smoke = argc > 1 && std::string(argv[1]) == "--smoke-test";
    try {
        RuntimePaths::Initialize(smoke || verify);
        if (verify) {
            RuntimePaths::VerifyInstallation();
            std::cout << "PASS: installation files and writable user settings\n";
            return 0;
        }
        Application application(SCREEN_WIDTH, SCREEN_HEIGHT);
        application.Run();
        if (smoke) std::cout << "PASS: title, gameplay, return, restart and shutdown\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        if (!verify && !smoke)
            MessageBoxA(nullptr, error.what(), "LoreofLost - startup error", MB_OK | MB_ICONERROR);
        return 1;
    }
}
