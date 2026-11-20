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
    /** @brief （概要）完了した1フレームのCPU側経過時間。単位はミリ秒。
     * @details （詳細）描画はメインPresentを除く命令発行・ImGui処理。GPUの実行時間とは異なる。
     * frameMsは開始から次の開始まで、otherMsはメッセージ処理など各区間外の残り時間。 */
    struct FrameTiming
    {
        double updateMs=0,drawMs=0,presentMs=0,limitWaitMs=0,otherMs=0,frameMs=0;
        double limitPlannedMs=0,limitOvershootMs=0; ///< @brief （概要）ソフト側待機の予定と、実待機が予定を超えた時間。合計時間へは加算しない。
        bool limitEnabled=true; ///< @brief （概要）このフレームで実際に使用した制限状態。ON/OFFの集計混在を防ぐ。
    };
    /** @brief （概要）前フレームの全区間が確定した時点で計測を記録する。
     * @param timing （引数）同一フレームに対応した処理時間と実際のフレーム間隔。 */
    static void RecordFrameTiming(const FrameTiming& timing);
    /** @brief （概要）次フレームから使用するソフト側65fps制限の状態を取得する。
     * @return （戻り値）制限有効ならtrue。Presentの同期状態は変更しない。 */
    static bool IsFrameLimitEnabled();

    static void Init(ID3D11Device* device, ID3D11DeviceContext* context);

    // デバッグ表示関数の登録
    static void RedistDebugFunction(std::function<void(void)> f);

    // シーン固有のデバッグ表示を全て解除
    static void ClearDebugFunctions();

    static void RegisterHUD(std::function<void(void)> draw);
    /** @brief （概要）現在のシーンに対応する設定項目の見出しを切り替える。 */
    static void SetFieldSettings(bool field);
    /** @brief （概要）タイトルでは調整用の別窓を隠し、OSカーソルを表示して移動制限を解除する。 */
    static void SetTitleScreen(bool title);
    /** @brief （概要）次の描画時にゲーム画面を前面にし、設定画面を背面へ戻す。 */
    static void BringGameToFront();

    /** @brief （概要）設定画面の配置を復元し、F1でゲームとの前後関係を切り替える。
     * @details （詳細）設定画面の位置・サイズはimgui.iniへ保存する。 */
    static void Render();

    static void DisposeUI();
    /** @brief （概要）前面のウィンドウに合わせて、カーソル表示とゲーム内への制限を更新する。 */
    static void UpdateCursorMode();
    /** @brief （概要）Escapeによる手動のカーソル解放を切り替える。 */
    static void ToggleCursorRelease();
    /** @brief （概要）試合中メニューではOSカーソルを表示し、ゲーム画像カーソルと移動制限を解除する。
     * @param open （引数）メニューを開いているか。 */
    static void SetGameMenuOpen(bool open);
    /** @brief （概要）ゲーム独自のカーソルを描画する状態か調べる。
     * @return （戻り値）ゲームが前面で、カーソルを制限している場合はtrue。 */
    static bool IsGameMouseActive();
    /** @brief （概要）決着演出・ロード中のゲーム画面で両カーソルを隠す。
     * @param hidden （引数）両方を隠す場合にtrue。別アプリの操作には影響しない。 */
    static void SetCursorsHidden(bool hidden);
    /** @brief （概要）画像カーソルの描画を止める状態か取得する。
     * @return （戻り値）決着演出などで非表示を指定している場合はtrue。 */
    static bool AreCursorsHidden();

    static bool WantCaptureMouse();
    static bool WantCaptureKeyboard();
    static bool IsInputCaptured();
};

