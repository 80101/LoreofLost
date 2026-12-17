/** @file
 * @brief （概要）現在の目標パネルと目的地方向の矢印、登場・退場・フェードの状態と描画。
 */
#pragma once
#include "../../system/core/CommonTypes.h"
#include "../../gameplay/session/FieldCampaignState.h"
#include "../../system/imgui/imgui.h"
#include <d3d11.h>
#include <array>

/** @brief （概要）探索の現在目標を金枠パネルと方向矢印で示す。ゲームの進行状態自体は変更しない。 */
class FieldObjectiveHud
{
public:
    /** @brief （概要）画面内に表示する目標。守備敵と建造物を交互に攻略する。 */
    enum class Goal { TowerGuardian, Tower, NexusGuardian, Nexus, Complete };
    /** @brief （概要）フィールド設定で即時調整・保存する表示値。位置とサイズは画面ピクセル基準。 */
    struct Settings
    {
        bool panel=true; ///< @brief （概要）左上の目標文章を表示するか。
        bool arrow=true; ///< @brief （概要）目的地の矢印を表示するか。
        float x=24,y=24; ///< @brief （概要）目標パネルの左上位置。
        float panelScale=1; ///< @brief （概要）パネルと文字の表示倍率。
        float textX=79,textY=42; ///< @brief （概要）枠内の文章位置。Xは文字の左端、Yは文字の上下中央。パネル倍率1倍でのピクセル値。
        float textSize=28; ///< @brief （概要）見出しを省いた一段表示の文字サイズ。実際の描画時はパネル倍率も掛ける。
        bool autoFitText=true; ///< @brief （概要）長い目標文章をパネル幅に収めるため、自動で縮小するか。
        float arrowSize=28; ///< @brief （概要）矢印の中心から先端までの大きさ。
        float outsidePulseScale=1.28f; ///< @brief （概要）画面外へ出た時の矢印の最大拡大倍率。1なら拡縮しない。
        float outsidePulseSeconds=0.55f; ///< @brief （概要）画面外へ出た時に拡大して元へ戻るまでの秒数。
        float outsideGlow=1.0f; ///< @brief （概要）画面外へ出た時に追加する金色の光の強さ。0なら追加の光を描かない。
        float holdSeconds=3; ///< @brief （概要）目的地が連続して画面内にある時、矢印を消し始めるまでの秒数。
        float fadeSeconds=1; ///< @brief （概要）矢印を完全に消すまでの秒数。
        float orbitSeconds=6,orbitBrightness=1; ///< @brief （概要）枠を一周する秒数と光の明るさ倍率。
        float enterSeconds=0.35f,leaveSeconds=0.35f; ///< @brief （概要）目標パネルの登場と退場に使う秒数。
    } settings;
    /** @brief （概要）攻略状況から目標を選ぶ。一時的な敵選択やカーソル位置には依存しない。 */
    static Goal SelectGoal(const FieldCampaignState& campaign);
    /** @brief （概要）目標の表示名をUTF-8で返す。 */
    static const char* GoalText(Goal goal);
    /** @brief （概要）ユーザー設定を読み込み、不正値は初期値・有効範囲へ戻す。 */
    void Load();
    /** @brief （概要）復帰時に画面内の表示時間をリセットし、案内を再表示する。 */
    void Reset();
    /** @brief （概要）画面内判定、フェード、矢印の滑らかな移動を更新する。描画回数では時間を進めない。
     * @param dt （引数）経過秒数。
     * @param goal （引数）現在の攻略目標。
     * @param anchor （引数）対象の頭上または建造物上端のワールド座標。
     * @param viewProjection （引数）実際の描画と同じビュー×射影行列。
     * @param screenSize （引数）ゲーム画面の幅と高さ。
     * @param visible （引数）遭遇演出・暗転・クリア中ではfalse。 */
    void Update(float dt,Goal goal,const Vector3& anchor,const Matrix4x4& viewProjection,const Vector2& screenSize,bool visible);
    /** @brief （概要）NewFrame後のHUDコールバックで金枠と矢印を描く。
     * @param frame （引数）既存ミニマップの金枠。9分割で角の質感を保って横長に描く。
     * @param arrow （引数）下向きの金色矢印画像。画面外では目的地方向へ回転する。
     * @param miniMin （引数）矢印を重ねないミニマップの左上。画面内座標。
     * @param miniMax （引数）ミニマップの右下。非表示ならminiMinと同じ値を渡す。 */
    void Draw(ID3D11ShaderResourceView* frame,ID3D11ShaderResourceView* arrow,const Vector2& miniMin,const Vector2& miniMax) const;
    /** @brief （概要）目標UIの調整、保存、初期値ボタンと表示状態を描く。 */
    void DrawSettings();
    /** @brief （概要）最後の目標の退場が終わったか返す。パネル非表示時は演出待ちを発生させない。 */
    bool IsCompletionAnimationFinished() const { return !settings.panel || (m_phase==Phase::Hidden && m_pendingGoal==Goal::Complete); }
private:
    /** @brief （概要）目標を表示、達成、退場、登場の順で見せる。目標そのものの進行処理は行わない。 */
    enum class Phase { Hidden, Enter, Visible, Achieved, Leave };
    Phase m_phase=Phase::Hidden; ///< @brief （概要）現在の演出段階。
    Goal m_pendingGoal=Goal::Complete; ///< @brief （概要）演出中も更新される最新の攻略目標。
    float m_phaseTime=0,m_orbitTime=0; ///< @brief （概要）演出段階と枠の光を秒数で進める。
    /** @brief （概要）目標の達成と次の登場を順番に進め、途中の変化は最新の目標へまとめる。 */
    void AdvancePresentation(float dt,Goal goal);
    /** @brief （概要）読み込みと編集に共通の値域検査。 */
    void Sanitize();
    /** @brief （概要）画面サイズを考慮してパネルの左上と右下を求める。 */
    void PanelRect(Vector2& low,Vector2& high) const;
    /** @brief （概要）画面内の矢印がパネルやミニマップに重なる場合だけ非表示にする。
     * @details （詳細）矢印を横へ逃がさず、目標の真上への追従を保つ。画面外の矢印は従来の回避処理を使う。 */
    bool HideInsideArrow(const Vector2& miniMin,const Vector2& miniMax) const;
    Goal m_goal=Goal::Complete; ///< @brief （概要）前回の目標。変更時に表示時間をリセットするために保持する。
    Vector2 m_screen{1280,720},m_arrowPosition{}; ///< @brief （概要）画面サイズと滑らかに追従する矢印の画面内座標。
    Vector2 m_projectedTarget{}; ///< @brief （概要）HUD回避で矢印をずらした場合も、元の対象へ向けるための投影位置。
    float m_angle=0; ///< @brief （概要）画面上の矢印の角度。右が0、下がπ/2。
    float m_insideSeconds=0,m_alpha=1; ///< @brief （概要）連続して画面内にある秒数と、矢印の不透明度。
    float m_outsidePulse=0; ///< @brief （概要）画面外へ切り替わった際の拡縮演出の残り秒数。
    float m_changeSeconds=0; ///< @brief （概要）目標変更時にパネルを強調する残り秒数。
    bool m_visible=false,m_inside=false; ///< @brief （概要）HUD全体の表示許可と、余裕を持った画面内判定の結果。
    bool m_positionReady=false,m_saveFailed=false; ///< @brief （概要）矢印座標が初期化済みか、設定保存が失敗したか。
};
