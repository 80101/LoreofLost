#pragma once

#include <d3d11.h>
#include <vector>
#include <functional>
#include "../Application.h"

#include "imGui/imgui.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"

class DebugUI {

    static std::vector<std::function<void(void)>> m_debugfunction;
    static std::vector<std::function<void(void)>> m_hudFunctions;
public:

    static void Init(ID3D11Device* device, ID3D11DeviceContext* context);

    // デバッグ表示関数の登録
    static void RedistDebugFunction(std::function<void(void)> f);

    // シーン固有のデバッグ表示を全て解除
    static void ClearDebugFunctions();

    static void RegisterHUD(std::function<void(void)> draw);
    /** @brief （概要）現在のシーンに対応する設定項目の見出しを切り替える。 */
    static void SetFieldSettings(bool field);

    /** @brief （概要）設定画面の配置を復元し、F1でゲームとの前後関係を切り替える。
     * @details （詳細）設定画面の位置・サイズはimgui.iniへ保存する。 */
    static void Render();

    static void DisposeUI();
    /** @brief （概要）前面のウィンドウに合わせて、カーソル表示とゲーム内への制限を更新する。 */
    static void UpdateCursorMode();
    /** @brief （概要）Escapeによる手動のカーソル解放を切り替える。 */
    static void ToggleCursorRelease();
    /** @brief （概要）ゲーム独自のカーソルを描画する状態か調べる。
     * @return （戻り値）ゲームが前面で、カーソルを制限している場合はtrue。 */
    static bool IsGameMouseActive();

    static bool WantCaptureMouse();
    static bool WantCaptureKeyboard();
    static bool IsInputCaptured();
};

