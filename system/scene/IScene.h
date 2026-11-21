/** @file
 * @brief （概要）シーンの更新・描画・初期化・終了と画面提示通知の契約。
 */
#pragma once
#include <cstdint>

class MouseCursor;

/** @brief （概要）シーン管理から呼ばれる寿命・時間進行・描画の共通窓口。 */
class IScene {
public:
	IScene() = default;
	virtual ~IScene() = default;
    /** @brief （概要）シーンの入力と時間進行を更新する。
     * @param delta （引数）フレームの経過時間。単位はマイクロ秒。 */
	virtual void update(uint64_t delta) = 0;
    /** @brief （概要）シーンを描画する。
     * @param delta （引数）フレームの経過時間。単位はマイクロ秒。停止中は呼び出し側で0にする場合がある。 */
	virtual void draw(uint64_t delta) = 0;
	virtual void init() = 0;
	virtual void dispose() = 0;
	/** @brief （概要）このシーンの描画をPresentで画面へ提示した後に通知する。 */
	virtual void OnFramePresented() {}
	/** @brief （概要）Escapeをゲーム内メニューが処理するシーンか。
	 * @return （戻り値）このシーンでメニューを扱う場合true。 */
	virtual bool UsesGameMenu() const {return false;}
	/** @brief （概要）シーンを破棄せず一時停止する時、外部に登録した処理を解除する。 */
	virtual void OnSuspend() {}
	/** @brief （概要）保持したシーンを再び有効にする。 */
	virtual void OnResume() {}

	virtual void SetMouseCursor(MouseCursor* cursor){}
};
