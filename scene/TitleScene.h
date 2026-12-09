/** @file
 * @brief （概要）タイトルのページ遷移・敵選択と背景キャラクターの管理。
 */
#pragma once
#include "../ui/menu/TitleIconSpin.h"

#include <cstdint>
#include "../system/scene/SceneClassFactory.h"
#include "../system/scene/IScene.h"
#include "../system/rendering/CSprite.h"
#include "../ui/cursor/MouseCursor.h"
#include "../system/rendering/Camera.h"
#include "../ui/menu/GameMenuUi.h"
#include "../system/animation/CAnimationObject.h"
#include "../system/rendering/CStaticMeshRenderer.h"
#include "../system/rendering/CVertexBuffer.h"
#include "../system/rendering/CShader.h"

/** @brief （概要）共有プレイヤーモデルが静かに待機する森のタイトル画面。
 * @details （詳細）専用の再生状態と演出だけを動かし、戦闘・敵AI・経路探索は実行しない。 */
class TitleScene : public IScene
{
public:
    explicit TitleScene() = default;
    ~TitleScene() override = default;

    /** @brief （概要）待機モーション・カメラ・ボタンの強調と、予約したメニュー操作を更新する。
     * @param deltatime （引数）前フレームからのマイクロ秒。 */
    void update(uint64_t deltatime) override;
    /** @brief （概要）森、足元の地面・影・岩、共有プレイヤーモデルを順に描く。 */
    void draw(uint64_t deltatime) override;
    /** @brief （概要）タイトル用素材を準備し、ゲーム画面内のメニューHUDを登録する。 */
    void init() override;
    /** @brief （概要）タイトル・敵選択の最初の画面提示を待って通常カーソルだけを復帰する。 */
    void OnFramePresented() override;
    /** @brief （概要）HUDを解除し、共有モデルを保持したままタイトル専用資源を解放する。 */
    void dispose() override;

    // マウスカーソルを取得
    void SetMouseCursor(MouseCursor* cursor) override
    {
        m_mouseCursor = cursor;
    }

private:
    enum class Page { Menu, Help, Settings, EnemySelection, PracticeChoice }; ///< @brief （概要）敵選択・抽選・結果確認は同じページに表示する。
    enum class Action { None, Start, Help, Settings, Exit, RollOpponent, SkipDraw, ConfirmOpponent, Practice }; ///< @brief （概要）HUDで選んだ操作を次の更新へ渡す。
    enum class DrawState { None, Spinning, Result }; ///< @brief （概要）手動選択・抽選中・抽選結果の表示状態。
    DrawState m_drawState=DrawState::None;
    int m_enemyChoice=-1; ///< @brief （概要）今回確定した項目。-1は未選択、0～2は個性、3はランダム。保存しない。
    int m_enemyFocus=-1; ///< @brief （概要）左右キーの移動先。確定した選択とは分け、Enterを押すまで相手を変えない。
    static constexpr float EnemyDrawDuration=1.8f; ///< @brief （概要）カードの点灯を減速して抽選結果へ到達する秒数。
    int m_drawResult=-1; ///< @brief （概要）手動選択または抽選済みのタイプ。負値は未選択・未抽選。スキップや表示更新では変更しない。
    float m_drawTime=0; ///< @brief （概要）抽選画面を表示してからの秒数。停止後の発光にも使用する。
    bool m_drawPresented=false; ///< @brief （概要）初回描画前の時間と入力を抽選演出へ持ち込まないためのフラグ。
    int m_descriptionKey=-999; ///< @brief （概要）表示中の説明を識別するタイプ番号。未選択と抽選中は負値で区別する。
    float m_descriptionFade=0; ///< @brief （概要）説明を変更してから約0.16秒で上げる文字の不透明度。
    float m_selectionIntroTime=0; ///< @brief （概要）カードの順次登場の経過秒数。
    double m_selectionEffectTime=0; ///< @brief （概要）選択確定後の経過秒数。長時間の定期再生でも精度を落としにくくする。
    bool m_selectionPresented=false; ///< @brief （概要）選択画面を初めて描く前の読み込み時間を演出へ加算しないためのフラグ。
    int m_selectionEffectKey=-999; ///< @brief （概要）最後に確定演出を開始したタイプ。ホバーだけでは変更しない。
    /** @brief （概要）ゲーム本編と分けて保存するタイトル専用設定。 */
    struct Settings
    {
        bool cameraMotion=true,particles=true,mist=true; ///< @brief （概要）カメラの動き・光の粒・霧の有効状態。
        float brightness=0.9f,mistOpacity=0.32f; ///< @brief （概要）背景の明るさと霧の濃さ。
        float buttonGlow=1; ///< @brief （概要）選択したボタンの金枠の発光倍率。0で発光を消す。
        float buttonLightSpeed=1; ///< @brief （概要）内側を流れる光の速度倍率。1倍なら約1.15秒で通過する。
        float buttonLightOpacity=1; ///< @brief （概要）流れる光の濃さの倍率。0で帯だけを非表示にする。
        float buttonLightPause=1.85f; ///< @brief （概要）光が流れ終わってから、次に流れ始めるまでの待機秒数。
        bool leaves=true,iconFloat=true,iconSpin=true; ///< @brief （概要）葉・弓矢の浮遊・クリック回転を個別に有効化する。
        int leafCount=16; ///< @brief （概要）葉の枚数。0～64に制限し、調整による無制限な描画増加を防ぐ。
        float leafSize=1,leafOpacity=1; ///< @brief （概要）既存のサイズ・個体別透明度へ掛ける倍率。
        float leafFallSeconds=12; ///< @brief （概要）基準落下時間。個体差として0～5秒を加える。
        float leafDrift=0.075f; ///< @brief （概要）落下中に横へ流れる距離。画面幅に対する比率。
        float leafSwayAmplitude=18,leafSwayPeriod=6; ///< @brief （概要）揺れ幅は基準画面のpx。周期は落下12秒の葉の秒数で、個体の落下時間に比例する。
        float leafRotationSpeed=1; ///< @brief （概要）葉の画面内回転速度倍率。負値で方向を反転する。
        float iconFloatAmplitude=4,iconFloatPeriod=3.4906585f; ///< @brief （概要）浮遊振幅は基準画面のpx、周期は秒。旧角速度1.8rad/sに対応する初期値。
        float iconSpinSeconds=0.8f; ///< @brief （概要）表裏の一回転に必要な秒数。正値に制限する。
        int iconSpinCount=1; ///< @brief （概要）1クリックの回転回数。1～10の整数とし、最後は正面で停止する。全体時間は一回転時間×回数。
        float iconSpinEasing=1; ///< @brief （概要）加減速の強度。0は等速、1は設定した加速・減速区間を完全に適用する。
        float iconSpinAcceleration=0.4f,iconSpinDeceleration=0.4f; ///< @brief （概要）開始の加速・終了の減速の秒数。合計が全体時間を超える場合は同比率で縮める。
    } m_settings;
    Page m_page=Page::Menu;
    Action m_action=Action::None;
    int m_selected=0,m_hovered=-1; ///< @brief （概要）キーボード選択とマウスホバーのボタン番号。
    std::array<float,4> m_highlights{}; ///< @brief （概要）秒数基準で補間するボタンの強調度。
    std::array<float,4> m_buttonEffectTime{}; ///< @brief （概要）選択開始からの秒数。内側を流れる光を最初に一度、その後は間隔を空けて再生する。
    std::array<bool,4> m_buttonWasSelected{}; ///< @brief （概要）選択が始まった瞬間を検出し、流れる光の再生を先頭へ戻す。
    bool m_keyboardSelection=true; ///< @brief （概要）最後に操作した入力。キーボード選択と静止したマウス位置が競合するのを防ぐ。
    bool m_menuInteracted=false; ///< @brief （概要）マウス移動・ボタンクリック・上下キーで実際に操作した後だけ選択演出を許可する。
    bool m_menuInputWasActive=false; ///< @brief （概要）メニューを前面で描いた前回の入力状態。初回・再フォーカス時のマウス移動差分を除外する。
    float m_time=0,m_startFade=-1; ///< @brief （概要）演出の経過秒数と開始暗転。負値は開始前。
    float m_cameraTime=0; ///< @brief （概要）カメラ演出だけの時間。説明・設定中は現在位置で止め、復帰時も飛ばさない。
    bool m_loadingPresented=false,m_firstHud=true,m_saveFailed=false; ///< @brief （概要）ロード案内表示済み、初回HUD、設定保存失敗の各状態。
    bool m_cursorRevealPending=false; ///< @brief （概要）古い対戦画面上で通常カーソルを表示しないための初回Present待ち。
    Camera m_camera;
    GameMenuUi m_gameMenuUi; ///< @brief （概要）操作説明と設定で共用する画像メニュー。
    std::unique_ptr<CSprite> m_background; ///< @brief （概要）文字・人物を含まない森の背景。
    CTexture m_logo,m_buttonFrame,m_groundTexture;
    CTexture m_logoIcon,m_leafTexture; ///< @brief （概要）固定ロゴと分けて動かす弓矢と、6種類の葉の画像。
    double m_titleEffectTime=0; ///< @brief （概要）初回表示後から進める浮遊・落葉の経過秒数。
    TitleIconAnimation::Spin m_iconSpin; ///< @brief （概要）現在姿勢から再開できる弓矢の回転時計。シーンの間は保持する。
    bool m_titleEffectsPresented=false; ///< @brief （概要）浮遊・落葉の初回表示が完了したか。
    CTexture m_selectionPanel,m_enemyCard,m_enemyIcons,m_selectedBadge; ///< @brief （概要）敵選択のパネル・カード・役割アイコン・選択中バッジ画像。
    CTexture m_selectionHeading,m_selectionDescription; ///< @brief （概要）見出しプレートと、攻略ヒントの区切りを持つ説明パネル。
    CAnimationMeshBlender* m_archer=nullptr; ///< @brief （概要）共有管理者が所有する、本編と同じプレイヤーモデル。
    CAnimationObject m_animation; ///< @brief （概要）タイトル専用の待機モーション再生位置。
    bool m_characterReady=false;
    float m_characterScale=1,m_groundOffset=0; ///< @brief （概要）身長を構図へ合わせる倍率と接地補正。
    CShader m_skinShader,m_groundShader,m_rockShader;
    CVertexBuffer<VERTEX_3D> m_ground,m_contactShadow;
    unsigned m_groundCount=0,m_shadowCount=0;
    CMaterial m_groundMaterial,m_shadowMaterial,m_rockMaterial;
    CStaticMesh m_rockMesh;
    CStaticMeshRenderer m_rockRenderer;
    Vector3 m_rockOrigin{},m_rockSize{1,1,1}; ///< @brief （概要）既存の岩を寸法指定で接地させる基準。
    MouseCursor* m_mouseCursor=nullptr;
    /** @brief （概要）足元の地面・簡易影・既存の岩を初回だけ用意する。 */
    void InitializeStage();
    /** @brief （概要）NewFrame後にロゴ・金枠ボタン・操作説明と設定を描く。 */
    void DrawMenu();
    /** @brief （概要）木の枝付近から落ちる葉を、メニューより奥に描く。
     * @param scale （引数）画面サイズに合わせた表示倍率。 */
    void DrawTitleLeaves(float scale);
    /** @brief （概要）固定ロゴと浮遊する弓矢を重ね、弓矢へのクリックを回転予約に変える。
     * @param scale （引数）画面サイズに合わせた表示倍率。
     * @param interactive （引数）前面のメニューでクリックを受け付けてよいか。 */
    void DrawTitleLogo(float scale,bool interactive);
    /** @brief （概要）既存のタイトル演出調整をF2の開発用設定へ表示する。 */
    void DrawDeveloperSettings();
    /** @brief （概要）4枚のカードで選択・抽選・結果確認を行い、金枠のボタンで進む。
     * @param scale （引数）画面サイズに合わせた表示倍率。
     * @param foreground （引数）ゲーム画面が入力を受け取れる状態か。 */
    void DrawOpponentSelection(float scale,bool foreground);
    /** @brief （概要）敵選択画面を未選択から開き、前回のカード・抽選・演出状態を引き継がない。
     * @details （詳細）同じ敵との再戦用の記録と、保存済みのAI調整値には触れない。 */
    void OpenEnemySelection();
    /** @brief （概要）保存済みのタイトル演出設定を読み込む。 */
    void LoadSettings();
    /** @brief （概要）タイトル演出設定をユーザーデータへ保存する。 */
    void SaveSettings();
};
