/** @file
 * @brief （概要）ゲーム窓・メニュー・演出の状態に応じたOSカーソル表示とクリッピング。
 */
#pragma once
/** @brief （概要）ゲーム画面のOSカーソル・画像カーソル・移動制限を管理する。 */
class CursorController {
public:
    /** @brief （概要）起動時の既存カーソルフラグを初期化する。 */
    static void Initialize();
    /** @brief （概要）終了時の非表示指定を解除してOSカーソルを解放する。 */
    static void Shutdown();
    /** @brief （概要）ウィンドウの前後・停止状態にカーソルと制限を合わせる。 */
    static void UpdateCursorMode();
    /** @brief （概要）手動のカーソル解放を切り替える。 */
    static void ToggleCursorRelease();
    /** @brief （概要）手動解放の指定だけを変更し、反映時刻は呼び出し元に任せる。
     * @param released （引数）手動で解放するか。 */
    static void SetManualRelease(bool released);
    /** @brief （概要）タイトルモードと従来の入力フラグを設定する。
     * @param title （引数）タイトル・リザルトとして操作するか。 */
    static void SetTitleMode(bool title);
    /** @brief （概要）タイトルモードか取得する。
     * @return （戻り値）タイトル用のカーソル制御ならtrue。 */
    static bool IsTitleScreen();
    /** @brief （概要）試合中メニューによる解放状態を反映する。
     * @param open （引数）メニューが開いているか。 */
    static void SetGameMenuOpen(bool open);
    /** @brief （概要）画像カーソルで操作する状態か取得する。
     * @return （戻り値）ゲーム画面が前面でマウスを制限中ならtrue。 */
    static bool IsGameMouseActive();
    /** @brief （概要）決着やロード中の両カーソルの非表示指定を反映する。
     * @param hidden （引数）非表示にするか。 */
    static void SetCursorsHidden(bool hidden);
    /** @brief （概要）非表示指定を取得する。
     * @return （戻り値）両カーソルの非表示指定中ならtrue。 */
    static bool AreCursorsHidden();
};
