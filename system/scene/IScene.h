#pragma once
#include <cstdint>

class MouseCursor;

// シーンインタフェース
class IScene {
public:
	IScene() = default;
	virtual ~IScene() = default;
	virtual void update(uint64_t delta) = 0;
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
