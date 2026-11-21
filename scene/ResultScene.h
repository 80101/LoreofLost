/** @file
 * @brief （概要）確定した対戦結果の表示、再戦・敵の選び直し・タイトルへの遷移。
 */
#pragma once
#include "../system/scene/IScene.h"
#include "../system/rendering/CTexture.h"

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
    /** @brief （概要）操作可能なリザルトを画面へ提示してから、OSカーソルを表示する。 */
    void OnFramePresented() override;
private:
    /** @brief （概要）金枠の結果パネル、敵タイプ、再戦・選び直し・タイトルのボタンを描画する。 */
    void DrawHud();
    bool m_drawn=false; ///< @brief （概要）読み込み時間をフェードへ加算しないための描画済み状態。
    bool m_cursorReadyDrawn=false,m_cursorRevealed=false; ///< @brief （概要）操作可能なフレームの描画と、提示後のカーソル復帰を区別する。
    float m_time=0; ///< @brief （概要）画面表示後の経過秒数。
    float m_exitTime=-1; ///< @brief （概要）決定後の音量・画面の退場秒数。負値は待機中。
    bool m_bgmStarted=false,m_exitBlackDrawn=false,m_exitPresented=false; ///< @brief （概要）初回提示後のBGM開始と、暗転の描画・提示を分けて管理する。
    double m_lightTime=0; ///< @brief （概要）定期的な光に使用する経過秒数。初回描画前の読み込み時間を含めない。
    int m_action=0; ///< @brief （概要）次の更新で適用する操作。1は同じ敵と再戦、2はタイトル、3は敵選択。
    int m_selected=0; ///< @brief （概要）左右キーで選択している結果画面のボタン。
    CTexture m_forest,m_panel,m_table,m_victory,m_defeat,m_buttonFrame; ///< @brief （概要）背景・共通枠・比較表・勝敗装飾・ボタンの画像。
};
