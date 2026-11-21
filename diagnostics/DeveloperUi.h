/** @file
 * @brief （概要）開発用設定窓の前後関係・配置保存とフレーム時間計測。
 */
#pragma once
#include <functional>
#include <vector>
/** @brief （概要）開発用の設定画面・計測履歴・独立ウィンドウだけを管理する。 */
class DeveloperUi {
    static std::vector<std::function<void(void)>> m_debugfunction;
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

    /** @brief （概要）設定窓の配置と前後関係を起動時の状態にする。 */
    static void Initialize();
    /** @brief （概要）シーンの開発用描画を登録する。
     * @param draw （引数）設定画面内で呼ぶ処理。 */
    static void RegisterDraw(std::function<void(void)> draw);
    /** @brief （概要）シーンの開発用描画を解除する。見出しの解除順はUI基盤が管理する。 */
    static void ClearCallbacks();
    /** @brief （概要）フィールド用見出しを指定する。
     * @param field （引数）フィールド設定ならtrue。 */
    static void SetFieldSettings(bool field);
    /** @brief （概要）F1の前後切替を本番HUDより先に処理する。
     * @param title （引数）タイトル用モードか。 */
    static void BeginFrame(bool title);
    /** @brief （概要）Debugだけに設定画面を表示する。
     * @param title （引数）タイトル用モードか。 */
    static void DrawSettings(bool title);
    /** @brief （概要）独立ウィンドウ作成後に前後切替を確定する。
     * @param title （引数）タイトル用モードか。 */
    static void ApplyFrontRequest(bool title);
    /** @brief （概要）次にゲーム画面を前へ出すよう予約する。 */
    static void RequestGameFront();
    /** @brief （概要）終了済みUIへウィンドウ操作を予約しないようにする。 */
    static void CancelFrontRequest();
    /** @brief （概要）確定したフレーム時間を集計する。
     * @param timing （引数）同一フレームの実測時間。 */
    static void RecordFrameTiming(const FrameTiming& timing);
    /** @brief （概要）次フレームのソフト制限を取得する。
     * @return （戻り値）制限を使うならtrue。初期OFF・保存しない。 */
    static bool IsFrameLimitEnabled();
};
