#pragma once
#include "../system/IScene.h"

/** @brief （概要）確定した対戦結果を表示し、再戦またはタイトルへの移動を選ぶ専用シーン。 */
class ResultScene : public IScene
{
public:
    /** @brief （概要）ゲーム用HUDを登録し、通常カーソルで選べる状態にする。 */
    void init() override;
    /** @brief （概要）HUDとカーソル状態を解除する。 */
    void dispose() override;
    /** @brief （概要）暗転と、描画中に予約された画面遷移を更新する。
     * @param delta （引数）前フレームからのマイクロ秒。 */
    void update(uint64_t delta) override;
    /** @brief （概要）最初の画面を描いたことを記録する。 */
    void draw(uint64_t delta) override { m_drawn=true; }
private:
    /** @brief （概要）金枠の結果パネル、敵タイプ、再戦・選び直し・タイトルのボタンを描画する。 */
    void DrawHud();
    bool m_drawn=false; ///< @brief （概要）読み込み時間をフェードへ加算しないための描画済み状態。
    float m_time=0; ///< @brief （概要）画面表示後の経過秒数。
    int m_action=0; ///< @brief （概要）次の更新で適用する操作。1は同じ敵と再戦、2はタイトル、3は敵選択。
};
