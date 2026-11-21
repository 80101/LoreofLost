/** @file
 * @brief （概要）本番HUDと開発画面の描画フレーム、コールバックとImGui基盤の寿命。
 */
#pragma once
#include <d3d11.h>
#include <functional>
/** @brief （概要）本番UIの描画登録とImGui全体の寿命・描画順を管理する。 */
class UiRuntime {
public:
    /** @brief （概要）本番UIと開発用UIが共用する描画基盤を初期化する。
     * @param device （引数）描画装置。
     * @param context （引数）描画コンテキスト。 */
    static void Init(ID3D11Device* device,ID3D11DeviceContext* context);
    /** @brief （概要）カーソルを解放して描画基盤を終了する。 */
    static void DisposeUI();
    /** @brief （概要）本番UI→開発UI→描画確定の順に実行する。 */
    static void Render();
    /** @brief （概要）Releaseでも使う本番UIの描画を登録する。
     * @param draw （引数）NewFrame後に呼ぶ処理。
     * @details （詳細）登録順が表示順になる。シーンのthisを捕捉する場合は、破棄・保持前にClearSceneCallbacksで解除する。 */
    static void RegisterHUD(std::function<void(void)> draw);
    /** @brief （概要）シーン破棄・保持前に本番と開発の登録を一緒に解除する。 */
    static void ClearSceneCallbacks();
    /** @brief （概要）タイトル用のカーソルとウィンドウ前後関係を予約する。
     * @param title （引数）タイトル・リザルト用ならtrue。 */
    static void SetTitleScreen(bool title);
    /** @brief （概要）入力解放を解除し、次の描画でゲーム画面を前へ出す。 */
    static void BringGameToFront();
    /** @brief （概要）UIがマウス入力を受け取るか取得する。
     * @return （戻り値）UIが入力を捕捉しているか。 */
    static bool WantCaptureMouse();
    /** @brief （概要）UIがキー入力を受け取るか取得する。
     * @return （戻り値）UIが入力を捕捉しているか。 */
    static bool WantCaptureKeyboard();
    /** @brief （概要）UIがキーまたはマウスを受け取るか取得する。
     * @return （戻り値）いずれかを捕捉しているか。 */
    static bool IsInputCaptured();
};
