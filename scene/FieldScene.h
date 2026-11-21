/** @file
 * @brief （概要）探索フィールドの状態・素材の寿命と、保持・復帰の入口。
 */
#pragma once
#include "../system/scene/SceneClassFactory.h"
#include "../system/rendering/Camera.h"
#include "../system/core/CommonTypes.h"
#include "../gameplay/session/FieldCampaignState.h"
#include "../system/animation/CAnimationMeshBlender.h"
#include "../system/animation/CAnimationObject.h"
#include "../system/animation/CAnimationData.h"
#include "../system/resources/SharedCharacterAssets.h"
#include "../system/rendering/CStaticMeshRenderer.h"
#include "../system/collision/MapCollision.h"
#include "../system/navigation/NavigationGrid.h"
#include "../gameplay/ai/FieldGuardianAi.h"
#include "../ui/field/FieldObjectiveHud.h"
#include "../system/rendering/ProjectileTrailRenderer.h"
#include "../system/rendering/CTexture.h"
#include "../gameplay/environment/FieldBackdrop.h"
#include "../ui/world/MoveIndicator.h"
#include "../ui/battle/RangeIndicator.h"
#include "../ui/world/HPBar.h"
#include <array>
#include <vector>
#include <map>
#include <chrono>

/** @brief （概要）守護敵と建造物を順に攻略する探索シーン。 */
class FieldScene final : public IScene
{
public:
    void init() override;
    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void dispose() override;
    /** @brief （概要）対戦中はフィールドのImGui登録を解除して保持する。 */
    void OnSuspend() override;
    /** @brief （概要）対戦結果を反映し、一時状態を消してフィールドを再開する。 */
    void OnResume() override;

private:
    /** @brief （概要）守備AIと範囲表示を既存の形式で保存する。 */
    void SaveFieldGuardianSettings();
    /** @brief （概要）背景とミニマップの保存値を従来の範囲へ補正して読む。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     */
    void LoadFieldVisualSettings();
    /** @brief （概要）ミニマップ画像と透明余白の切り出し情報を読み込む。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     */
    void LoadFieldMiniMapAssets();
    /** @brief （概要）射程・守備AI・HPゲージの保存値を従来の優先順で読む。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     */
    void LoadFieldCombatDisplaySettings();
    /** @brief （概要）配置・マップ倍率・HP表示寸法を旧形式との互換性を保って読む。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     */
    void LoadFieldPlacementSettings();
    /** @brief （概要）復帰時に身体サイズの変更を確認し、変化した場合だけ再構築する。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     */
    void RefreshFieldModelSettings();
    /** @brief （概要）通常攻撃の準備・確定・発射・後スキを元の順序で進める。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     * @param dt （引数）このフレームの経過秒数。
     */
    void AdvanceFieldAttacks(float dt);
    /** @brief （概要）確認済み経路を移動し、安全性の失敗時は安全位置へ戻す。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     * @param dt （引数）このフレームの経過秒数。
     * @param attackMovementLocked （引数）フレーム開始時に攻撃で移動が拘束されていたか。
     */
    void MoveFieldPlayer(float dt, bool attackMovementLocked);
    /** @brief （概要）発射済みの追尾矢を進め、建造物ダメージと遭遇命中を記録する。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     * @param dt （引数）このフレームの経過秒数。
     * @param state （引数）このフレームで使う探索進行状態。
     */
    void UpdateFieldShots(float dt, FieldCampaignState& state);
    /** @brief （概要）配置予定点・コリジョン・グリッド・経路・守備範囲を元の順に描く。
     * @details （詳細）元の位置・順序で呼び、状態の所有者はFieldSceneのままにする。
     */
    void DrawFieldDiagnostics();
    /** @brief （概要）ミニマップの表示と配置を保存する。 */
    void SaveFieldMiniMapSettings();
    /** @brief （概要）背景の明るさ・影・霧を保存する。 */
    void SaveFieldBackdropSettings();
    /** @brief （概要）HPゲージの位置と大きさを保存する。 */
    void SaveFieldGaugeSettings();
    /** @brief （概要）フィールド専用の射程を保存する。 */
    void SaveFieldRangeSettings();
    /** @brief （概要）配置・倍率・HP表示を保存し、成功時だけ再読込を予約する。 */
    void SaveFieldPlacementSettings();

    static constexpr float kTowerModelHeight=95.0f; ///< @brief （概要）タワーの表示高さ。HPバーと目標矢印でも共通の基準を使う。
    static constexpr float kNexusModelHeight=90.0f; ///< @brief （概要）ネクサスの表示高さ。モデルと案内の位置がずれないよう共有する。
    /** @brief （概要）フィールドの通常攻撃の矢。 */
    struct Shot
    {
        Vector3 position{};       ///< @brief （概要）現在位置。
        Vector3 direction{};      ///< @brief （概要）発射方向。
        int target = -1;          ///< @brief （概要）守護敵または建造物の番号。
        bool fromPlayer = false;  ///< @brief （概要）プレイヤーが発射したか。
        float life = 0.0f;        ///< @brief （概要）残り飛行時間。
        float firstFrameTime = -1.0f; ///< @brief （概要）発射フレーム内で実際に飛んだ秒数。
        uint64_t order = 0;       ///< @brief （概要）矢の軌道を識別する番号。
    };
    /** @brief （概要）対戦と同じ攻撃前・攻撃確定・後スキの進行状態。 */
    enum class AttackPhase { Ready, Prepare, Commit, Recovery };
    /** @brief （概要）攻撃開始時に確定した時間と対象を保持する。 */
    struct FieldAttack
    {
        AttackPhase phase = AttackPhase::Ready; ///< @brief （概要）現在の攻撃段階。
        int target = -1;                        ///< @brief （概要）攻撃開始時の対象番号。
        float remaining = 0.0f;                 ///< @brief （概要）今の段階の残り秒数。
        float prepare = 0.0f;                   ///< @brief （概要）攻撃前の確定秒数。
        float commit = 0.0f;                    ///< @brief （概要）攻撃確定から発射までの秒数。
        float recovery = 0.0f;                  ///< @brief （概要）発射後の後スキ秒数。
    };
    /** @brief （概要）対戦設定から読み込む攻撃周期と3段階の割合。 */
    struct AttackTiming
    {
        float cycle = 0.60f;          ///< @brief （概要）一連の攻撃に使う秒数。
        float prepare = 0.30f;        ///< @brief （概要）攻撃前の割合。
        float commit = 0.20f;         ///< @brief （概要）攻撃確定の割合。
        float recovery = 0.50f;       ///< @brief （概要）後スキの割合。
    };
    Camera m_camera;
    FieldObjectiveHud m_objectiveHud; ///< @brief （概要）左上の現在目標と、画面内外に応じた金色の目的地矢印。
    CTexture m_objectiveArrowTexture; ///< @brief （概要）目標の方向を示す透過済み金色矢印の画像。
    /** @brief （概要）攻略目標を選び、実際のカメラ行列で頭上位置と表示時間を更新する。 */
    void UpdateObjectiveHud(float dt);
    /** @brief （概要）ミニマップの領域を避けて目標HUDを描画する。NewFrame後に呼び出す。 */
    void DrawObjectiveHud();
    FieldBackdrop m_backdrop; ///< @brief （概要）探索フィールド専用の暗い森・外周の影・霧。対戦中も保持する。
    FieldBackdrop::Settings m_backdropSettings; ///< @brief （概要）即時反映・保存する森と影と霧の調整値。
    bool m_backdropSaveAttempted = false; ///< @brief （概要）背景設定の保存結果を表示するか。
    bool m_backdropSaveFailed = false; ///< @brief （概要）背景設定の保存が失敗したか。
    std::array<CTexture, 7> m_miniMapTextures; ///< @brief （概要）統一した地図・金枠・役割別アイコン・カメラ枠の画像。
    std::array<Vector4, 7> m_miniMapSpriteUV{}; ///< @brief （概要）各画像で使う領域。透明な外側の余白を除く左上UVと右下UV。
    bool m_showMiniMap = true; ///< @brief （概要）フィールドのミニマップを表示するか。
    float m_miniMapSize = 240.0f; ///< @brief （概要）ミニマップ一辺の表示ピクセル数。
    float m_miniMapRight = 16.0f; ///< @brief （概要）画面右端からの余白。
    float m_miniMapBottom = 16.0f; ///< @brief （概要）画面下端からの余白。
    float m_miniMapCameraWidthScale = 1.0f; ///< @brief （概要）自動計算したカメラ枠の横幅に掛ける表示倍率。
    float m_miniMapCameraHeightScale = 1.0f; ///< @brief （概要）自動計算したカメラ枠の縦幅に掛ける表示倍率。
    bool m_miniMapDragging = false; ///< @brief （概要）ミニマップ上で開始したカメラドラッグを保持する。
    bool m_miniMapSaveFailed = false; ///< @brief （概要）ミニマップの表示設定の保存結果。
    Vector2 m_miniMapLocalMin{}; ///< @brief （概要）背景画像を生成した表示用モデルのローカルXZ最小値。
    Vector2 m_miniMapLocalMax{}; ///< @brief （概要）背景画像を生成した表示用モデルのローカルXZ最大値。
    Vector3 m_cameraFocus{}; ///< @brief （概要）カメラが見ているフィールド位置。
    Vector3 m_cameraTarget{}; ///< @brief （概要）入力が指定した目標注視位置。Yはフィールドの固定基準高さ。
    float m_cameraBaseHeight = 54.0f; ///< @brief （概要）床の最低・最高高度の中間から決め、マップ読み込み後は変えない注視点の高さ。
    float m_cameraMinimumZoom = 0.1f; ///< @brief （概要）床の最高地点より安全余裕を確保できる、フィールド専用の最小ズーム倍率。
    bool m_cameraFollowingTarget = false; ///< @brief （概要）ミニマップの目標へ滑らかに追従中か。ボタンを離した後も到着まで継続する。
    Vector3 m_cameraMin{}; ///< @brief （概要）カメラの移動可能範囲の最小値。
    Vector3 m_cameraMax{}; ///< @brief （概要）カメラの移動可能範囲の最大値。
    MoveIndicator m_clickIndicator{this}; ///< @brief （概要）地面をクリックした位置の表示。
    Rangeindicator m_rangeIndicator{this}; ///< @brief （概要）Aキーで表示する1対1と同じ射程画像。
    float m_playerAttackRange = 185.0f; ///< @brief （概要）フィールドのプレイヤー通常攻撃射程。
    float m_enemyAttackRange = 185.0f; ///< @brief （概要）フィールドの守護敵通常攻撃射程。
    bool m_rangeSaveFailed = false; ///< @brief （概要）射程設定の保存に失敗したか。
    std::array<std::unique_ptr<HPBar>, 5> m_healthBars; ///< @brief （概要）自分・守護敵2体・建造物2つの頭上HP表示。
    /** @brief （概要）各外枠に対するゲージの位置。Xは画面の右、Yは上方向。
     * @details （詳細）自分・タワー前の敵・ネクサス前の敵・タワー・ネクサスの順。対戦側とは別に保存する。 */
    std::array<Vector2, 5> m_gaugeOffsets = {{
        Vector2(-0.25f, 3.3f), Vector2(-0.25f, 3.3f), Vector2(-0.25f, 3.3f),
        Vector2(-0.25f, 3.3f), Vector2(-0.25f, 3.3f)}};
    bool m_gaugeSaveFailed = false; ///< @brief （概要）ゲージ位置の保存失敗をImGuiに表示するための状態。
    /** @brief （概要）各ゲージの横幅・縦幅倍率。対象の並びはm_gaugeOffsetsと共通。 */
    std::array<Vector2, 5> m_gaugeScales = {{Vector2(0.9f, 0.38f), Vector2(0.9f, 0.38f),
        Vector2(0.9f, 0.38f), Vector2(0.9f, 0.38f), Vector2(0.9f, 0.38f)}};
    std::array<int, 2> m_guardianPreviewHp{500,500}; ///< @brief （概要）遭遇直前に表示する守護敵のHP。
    float m_characterBarHeight = 12.0f; ///< @brief （概要）モデルの頭上からHPバーまでの距離。
    float m_structureBarHeight = 20.0f; ///< @brief （概要）建造物の上端からHPバーまでの距離。
    float m_characterBarWidth = 90.0f; ///< @brief （概要）キャラクターのHPバーの横幅。
    float m_characterBarSizeY = 20.0f; ///< @brief （概要）キャラクターのHPバーの縦幅。
    float m_structureBarWidth = 110.0f; ///< @brief （概要）建造物のHPバーの横幅。
    float m_structureBarSizeY = 20.0f; ///< @brief （概要）建造物のHPバーの縦幅。
    float m_encounterHold = -1.0f; ///< @brief （概要）先制HPの減少演出を見せる残り時間。
    float m_nexusEndHold = -1.0f; ///< @brief （概要）ネクサスのHP破砕演出を見せる残り時間。
    CStaticMesh m_mapMesh;                       ///< @brief （概要）探索用の旧MOBAフィールド。
    CStaticMeshRenderer m_mapRenderer;           ///< @brief （概要）旧フィールドの描画担当。
    CStaticMesh m_arrowMesh;                      ///< @brief （概要）対戦の通常攻撃と同じ矢モデル。
    CStaticMeshRenderer m_arrowRenderer;          ///< @brief （概要）矢モデルの描画担当。
    ProjectileTrailRenderer m_arrowTrail;         ///< @brief （概要）対戦と同じ陣営色の矢と軌道。
    uint64_t m_nextShotOrder = 0;                  ///< @brief （概要）矢ごとに異なる識別番号。
    std::array<CStaticMesh, 2> m_structureMeshes; ///< @brief （概要）塔とネクサスの既存モデル。
    std::array<CStaticMeshRenderer, 2> m_structureRenderers; ///< @brief （概要）建造物の描画担当。
    std::array<float, 2> m_structureScale{};     ///< @brief （概要）建造物をフィールドの高さに合わせる倍率。
    std::array<float, 2> m_structureYOffset{};   ///< @brief （概要）建造物底面を床に合わせる補正。
    MapCollision m_floorCollision;               ///< @brief （概要）探索用の床当たり判定。
    MapCollision m_wallCollision;                ///< @brief （概要）探索用の壁当たり判定。
    NavigationGrid m_navigationGrid;              ///< @brief （概要）床・壁から生成する歩行グリッド。
    /** @brief （概要）直近の移動指示の計測値。時間はミリ秒、回数はその指示内での合計。
     * @details （詳細）探索と短縮は別々に計測する。床判定時間はそれらの内訳なので合算しない。 */
    struct NavigationMetrics
    {
        double totalMs=0,searchMs=0,smoothingMs=0,groundMs=0,peakGroundMs=0;
        uint64_t clearanceHits=0,pointHits=0; ///< @brief （概要）安全領域と任意位置の確認結果を再利用した回数。
        uint64_t expandedNodes=0,nodeChecks=0,nodeCacheHits=0,segmentChecks=0,edgeCacheHits=0,floorQueries=0,searches=0;
    };
    NavigationMetrics m_navigationMetrics{};
    double m_navigationPeakMs=0; ///< @brief （概要）シーンを保持している間の移動指示処理の最大時間。
    bool m_measuringNavigation=false; ///< @brief （概要）クリックまたは再探索の計測中か。通常の歩行は計測値へ混ぜない。
    /** @brief （概要）1フレームで探索を終えず、次のフレームに続きを引き継ぐ作業状態。 */
    struct NavigationJob
    {
        enum class Phase { Idle, Lead, Goal, Seeds, AuxSearch, AuxTrace, Search, Edge, Trace, Reverse, Smooth, Fallback, Refine, JoinScan, Connect, Commit };
        Phase phase=Phase::Idle;
        bool structure=false;
        bool joinViaWaypoint=false; ///< @brief （概要）歩行中の次の経由点で新経路に合流するか。
        int target=-1; ///< @brief （概要）直接指定した敵・建造物の番号。途中で対象が変われば採用しない。
        Vector3 start{},goal{},anchor{},connectStart{},rayDirection{},rayLast{};
        uint64_t gridRevision=0,floorRevision=0,wallRevision=0,epoch=0;
        float radius=0,height=0,rayLength=0,rayDistance=0,rayLow=0,rayHigh=0;
        int candidateCount=0,candidateIndex=0,seed=0,current=-1,next=-1,trace=-1,refinements=0;
        int leadRestarts=0; ///< @brief （概要）先行区間の確認中に位置が変わった場合の再確認回数。
        bool leading=false,leadBlocked=false; ///< @brief （概要）先行経路を使用中か、その先で障害物を見つけたか。
        bool extensionWaiting=false; ///< @brief （概要）先行延長の検査結果を待っているか。
        Vector3 extensionStart{}; ///< @brief （概要）先行区間を延長する際の検査開始位置。
        std::array<Node*,8> candidates{};
        std::vector<float> cost;
        std::vector<int> parent;
        std::vector<uint64_t> seen; ///< @brief （概要）世代番号で探索済みを管理し、クリックのたびに全配列を初期化しない。
        using Entry=std::pair<float,int>;
        std::vector<Entry> open; ///< @brief （概要）再利用するヒープ領域。新しいクリックで中身だけを消す。
        std::vector<Node*> neighbors;
        size_t neighborIndex=0,reverseIndex=0,smoothIndex=0,smoothCandidate=0,connectIndex=0;
        size_t joinCursor=0,joinBest=0,connectFallback=0;
        float joinDistance=0; ///< @brief （概要）完成経路への接続で、古い始点へ引き返さないための近接候補距離。
        std::vector<Vector3> raw,reversed,smooth;
        bool waiting=false;
        /** @brief （概要）通常接続に失敗した時だけ使用する、4単位間隔・半径40単位の局所探索。
         * @details （詳細）親を保存し、壁を避けた折れ線を本経路の先頭へ引き継ぐ。新クリックで全状態を初期化する。 */
        static constexpr int auxWidth=21,auxCount=auxWidth*auxWidth;
        std::array<int,auxCount> auxParent{},auxQueue{};
        std::array<float,auxCount> auxCost{};
        int auxHead=0,auxTail=0,auxCurrent=-1,auxNeighbor=-1,auxPending=-1,auxTrace=-1;
        bool auxUsed=false;
        std::vector<Vector3> auxPath;
        /** @brief （概要）長い区間の安全確認も、1点ずつ中断・再開する。 */
        struct Probe
        {
            Vector3 start{},end{},previous{};
            int count=0,cursor=0;
            bool active=false,safe=false;
            int cacheNode=-1,cacheDirection=0;
        } probe,extensionProbe; ///< @brief （概要）探索用と先行延長用の検査進捗を別々に保持する。
    };
    NavigationJob m_navigationJob;
    /** @brief （概要）開始位置接続の通常確認・補助探索・成功・範囲内失敗・中断を区別する。 */
    enum class ConnectionStatus { Normal, Auxiliary, Connected, Exhausted, Cancelled };
    ConnectionStatus m_connectionStatus=ConnectionStatus::Normal; ///< @brief （概要）最新指示の開始位置接続の結果。
    uint64_t m_connectionAttempts=0,m_connectionSuccesses=0,m_auxExpanded=0,m_auxChecks=0,m_auxCancellations=0; ///< @brief （概要）接続検査の件数。中断だけはシーン保持中の累計、他は最新の指示単位。
    double m_auxSearchMs=0; ///< @brief （概要）補助探索・接続折れ線復元の実処理時間。フレーム間の待機を含まない。
    uint64_t m_reusedNavigationRequests=0; ///< @brief （概要）ほぼ同じ連打で探索を再利用した回数。
    double m_navigationWaitMs=0,m_navigationLongestWaitMs=0; ///< @brief （概要）計算待ちの連続時間と最大時間。
    std::chrono::steady_clock::time_point m_clickReactionStart; ///< @brief （概要）最新クリックを受け付けた実時間。フレーム間の待ちも計測する。
    bool m_clickReactionPending=false,m_routeMatchesClick=false; ///< @brief （概要）新しい指示の経路で実際に歩き始めるまで測定を続ける。
    double m_clickReactionLastMs=0,m_clickReactionPeakMs=0; ///< @brief （概要）クリックから実移動までの直近時間と最大時間。
    std::vector<unsigned char> m_clearanceCache; ///< @brief （概要）中心の周囲まで身体が通れると確認した領域。壁際は詳細判定を使う。
    std::map<std::pair<float,float>,Vector3> m_safePointCache; ///< @brief （概要）任意のXZ座標で成功した全身検査。丸めず保存し、地形・身体変更で破棄する。
    float m_navigationLastSliceMs=0,m_navigationPeakSliceMs=0;
    uint64_t m_navigationFrames=0; ///< @brief （概要）直近の探索に使ったフレーム数。
    std::vector<unsigned char> m_safeNodeCache; ///< @brief （概要）ノード中心の安全性。0は未確認、1は安全、2は不可。
    std::vector<Vector3> m_groundedNodeCache; ///< @brief （概要）安全判定した中心位置の正確な床の高さ。
    std::vector<std::array<unsigned char,9>> m_safeEdgeCache; ///< @brief （概要）ノードから周囲8方向と自身への通過可否。未確認は0。
    uint64_t m_cachedGridRevision=~uint64_t(0),m_cachedFloorRevision=~uint64_t(0),m_cachedWallRevision=~uint64_t(0);
    float m_cachedBodyRadius=-1,m_cachedBodyHeight=-1;
    bool m_buildingStaticNavigation=false,m_staticNavigationReady=false;
    double m_staticNavigationBuildMs=0; ///< @brief （概要）ロード中に固定地形の通行情報を準備した時間。
    std::string m_navigationCacheStatus; ///< @brief （概要）ファイルから復元したか、条件不一致などで再生成したか。
    double m_navigationCacheIoMs=0; ///< @brief （概要）条件計算・キャッシュ読み込みと保存に使った時間。
    std::vector<bool> m_terrainWalkable;          ///< @brief （概要）建造物登録前の地形だけの歩行可否。
    std::vector<Vector3> m_path;                  ///< @brief （概要）現在の移動経路。
    std::vector<Vector3> m_searchPath;            ///< @brief （概要）短縮する前のA*探索結果。
    std::array<std::vector<Vector3>, 2> m_enemyPaths; ///< @brief （概要）守護敵が移動する場合の経路。
    std::size_t m_pathIndex = 0;                   ///< @brief （概要）次に向かう経路点。
    size_t m_pathShortcutFrom=0,m_pathShortcutTo=0; ///< @brief （概要）移動中に確認済みの次の短縮区間。0→0は未設定。
    size_t m_pathOptimizationIndex=~size_t(0); ///< @brief （概要）同じ経由点の短縮を再検査し続けないための記録。
    /** @brief （概要）経路の安全確認が有効な地形・歩行可否・身体サイズを記録する。 */
    struct TraversalStamp
    {
        uint64_t grid=0,floor=0,wall=0;
        float radius=0,height=0;
        bool valid=false;
    };
    /** @brief （概要）安全確認済みの線分。XZでこの線分から外れた場合は省略判定を使わない。 */
    struct CertifiedSegment
    {
        TraversalStamp stamp;
        Vector3 start{},end{};
    };
    /** @brief （概要）守備敵ごとの経路計算と行動状態。プレイヤーの探索作業を共有せず、入力による取り消しも受けない。 */
    struct GuardianRuntime
    {
        enum class Phase { Idle, Seeds, Search, Connect, Trace, Finish, Failed };
        FieldGuardianAi::Machine machine; ///< @brief （概要）遷移条件を一か所で管理するステートマシン。
        Phase phase=Phase::Idle; ///< @brief （概要）複数フレームに分ける経路探索の進行段階。
        NavigationJob::Probe probe; ///< @brief （概要）始点・終点の接続を4単位ずつ安全確認する作業。
        TraversalStamp jobStamp,routeStamp; ///< @brief （概要）探索中と採用済み経路それぞれの地形・身体条件。
        Vector3 start{},goal{},lastGoal{}; ///< @brief （概要）探索開始位置、今回の目的地、前回追跡した対象位置。
        std::vector<float> cost; ///< @brief （概要）開始位置から各ノードへの最短距離。
        std::vector<int> parent; ///< @brief （概要）経路復元用の親ノード。
        std::vector<uint64_t> seen; ///< @brief （概要）世代番号で配列全体の毎回初期化を避ける。
        std::vector<NavigationJob::Entry> open; ///< @brief （概要）A*の未探索ノードを保持するヒープ。
        std::vector<Vector3> reversed; ///< @brief （概要）終点から逆順にたどる復元作業。
        uint64_t epoch=0,requests=0,failures=0,expanded=0; ///< @brief （概要）探索世代と診断用累計。
        int seed=0,pending=-1,trace=-1; ///< @brief （概要）開始接続候補と復元中のノード番号。
        size_t pathIndex=0; ///< @brief （概要）採用済み経路で次に進む点。
        float retryRemaining=0; ///< @brief （概要）次の経路更新・再試行までの残り時間。
        double sliceMs=0,peakSliceMs=0; ///< @brief （概要）直近と最大の探索実処理時間。
        bool waiting=false,returning=false,moving=false; ///< @brief （概要）接続検査待ち、帰還経路か、今回実際に移動したか。
        bool leashReached=false; ///< @brief （概要）範囲設定変更などで次の一歩が守備範囲を出る場合、次回の遷移判断へ知らせる。
    };
    std::array<GuardianRuntime,2> m_guardianAi; ///< @brief （概要）タワー・ネクサスの守備AI。
    std::array<FieldGuardianAi::Settings,2> m_guardianSettings; ///< @brief （概要）各守備敵の調整・保存値。
    std::array<Vector3,2> m_guardianHomes; ///< @brief （概要）移動しても変えない、配置設定から決まる待機場所。
    bool m_guardianSaveFailed=false; ///< @brief （概要）AI設定の保存失敗を表示するか。
    TraversalStamp m_routeStamp; ///< @brief （概要）採用した経路の全隣接区間を確認した際の条件。
    CertifiedSegment m_movementSegment; ///< @brief （概要）現在進んでいる接続・先行・隣接・短縮区間の保証。
    CertifiedSegment m_standingPoint; ///< @brief （概要）最後に安全を確認した停止位置。始点と終点が同じ線分として記録する。
    bool m_usedCertifiedPath=false; ///< @brief （概要）直近フレームは確認済みの区間・停止点を利用したか。
    uint64_t m_certifiedMovementFrames=0; ///< @brief （概要）安全確認の結果を再利用できたフレーム数。
    bool m_hasSafePlayerPosition=false; ///< @brief （概要）地形更新で保証が失効しても、以前の安全位置が保存されているか。
    bool m_restoredSafePosition=false,m_safeRecoveryFailed=false;
    uint64_t m_safePositionRestores=0,m_positionRechecks=0;
    bool m_mapReady = false;                     ///< @brief （概要）旧マップが読み込めたか。
    Matrix4x4 m_mapWorld = Matrix4x4::Identity;  ///< @brief （概要）旧マップを探索サイズに合わせる変換。
    float m_mapScale = 1.0f;                    ///< @brief （概要）地形と床・壁コリジョンに共通で適用する倍率。
    float m_editMapScale = 1.0f;                ///< @brief （概要）次回の反映に向けて編集中の倍率。
    CAnimationMeshBlender& m_archerMesh = SharedCharacterAssets::Instance().ArcherMesh(); ///< @brief （概要）シーン間で共有する弓使いモデル。
    std::array<CAnimationObject, 3> m_characters; ///< @brief （概要）自分と守護敵二人の再生位置。
    const aiAnimation* m_idleClip = nullptr;
    const aiAnimation* m_runClip = nullptr;
    const aiAnimation* m_attackClip = nullptr;    ///< @brief （概要）探索中の通常射撃モーション。
    const aiAnimation* m_recoilClip = nullptr;    ///< @brief （概要）対戦と同じ発射後の反動モーション。
    std::array<FieldAttack, 3> m_attacks{};       ///< @brief （概要）自分と守護敵二人の攻撃段階。
    std::array<AttackTiming, 2> m_attackTimings{{AttackTiming{}, AttackTiming{1.05f}}}; ///< @brief （概要）自分・守護敵の攻撃時間。
    std::array<const aiAnimation*, 3> m_playingClips{}; ///< @brief （概要）各キャラクターの現在のモーション。
    float m_attackEntryBlend = 0.12f;            ///< @brief （概要）通常攻撃に入る補間秒数。
    float m_attackExitBlend = 0.16f;             ///< @brief （概要）通常攻撃から戻る補間秒数。
    float m_locomotionBlend = 0.16f;             ///< @brief （概要）待機と移動の補間秒数。
    bool m_archerReady = false;
    float m_playerYaw = 0.0f;                    ///< @brief （概要）移動・射撃で更新したプレイヤーの向き。
    float m_playerTargetYaw = 0.0f;              ///< @brief （概要）プレイヤーが滑らかに向きを変える先。
    std::array<float, 2> m_guardianYaw{};          ///< @brief （概要）各守護敵の現在の表示方向。
    std::array<float, 2> m_guardianTargetYaw{};    ///< @brief （概要）各守護敵が向く方向。攻撃中は開始時の値を保持する。
    float m_archerScale = 1.0f;
    float m_loadedModelScaleMultiplier = 1.0f; ///< @brief （概要）グリッド構築時に反映したキャラクターの倍率。
    float m_archerGroundOffset = 0.0f;
    float m_bodyHeight = 65.0f; ///< @brief （概要）モデルの表示サイズから求めたカプセル全高。
    float m_bodyRadius = 13.0f; ///< @brief （概要）プレイヤーと守護敵のカプセル半径。
    Vector3 m_player{-420.0f, 0.0f, 0.0f};
    Vector3 m_playerStart{-420.0f, 0.0f, 0.0f}; ///< @brief （概要）フィールド開始・敗北時に戻る位置。
    std::array<Vector3, 2> m_guardians{Vector3(-160,0,0), Vector3(280,0,0)};
    std::array<Vector3, 2> m_structures{Vector3(0,0,0), Vector3(450,0,0)};
    Vector3 m_editPlayerStart{};                 ///< @brief （概要）保存前のプレイヤー開始位置。
    std::array<Vector3, 2> m_editGuardians{};    ///< @brief （概要）保存前の守護敵の位置。
    std::array<Vector3, 2> m_editStructures{};   ///< @brief （概要）保存前の建造物の位置。
    bool m_fieldSaveFailed = false;              ///< @brief （概要）配置設定の保存が失敗したか。
    std::vector<Shot> m_shots;
    float m_healProgress = 0.0f;
    bool m_attackMoveArmed = false;                ///< @brief （概要）Aキーで次の左クリックを攻撃移動にする。
    bool m_attackMoveActive = false; ///< @brief （概要）地面指定の攻撃移動中か。
    Vector3 m_attackMoveClickPosition{}; ///< @brief （概要）攻撃移動で対象を選ぶ基準のクリック地点。
    int m_orderedTarget = -1;                     ///< @brief （概要）クリックで指定した攻撃対象。
    int m_hoverTarget = -1;                       ///< @brief （概要）マウスが重なっている攻撃可能な対象。
    int m_selectedTarget = -1;                    ///< @brief （概要）直近のクリックで強調する対象。
    float m_selectedOutlineRemaining = 0.0f;     ///< @brief （概要）太い赤いアウトラインの残り表示秒数。
    int m_target = -1;
    float m_firstImpactTime = -1.0f;
    float m_encounterFade = -1.0f; ///< @brief （概要）遭遇確定後の暗転時間。負値は未開始。
    float m_returnFade = 0.0f; ///< @brief （概要）対戦後にフィールドを表示するまでの残り時間。
    bool m_playerHit = false;
    bool m_enemyHit = false;
    int m_encounterGuardian = -1;
    FieldCampaignState::FirstHit m_firstHit = FieldCampaignState::FirstHit::None;
    float m_time = 0.0f;
    Vector3 m_mouseWorld{};                       ///< @brief （概要）マウスが指すフィールド座標。
    Vector3 m_moveGoal{};                         ///< @brief （概要）右クリック移動の目的地。
    bool m_hasMoveGoal = false;                   ///< @brief （概要）移動指示を保持しているか。
    Vector3 m_requestedMoveGoal{}; ///< @brief （概要）補正後の停止位置と区別して保持する、元の移動目的地。
    int m_moveRetryCount=0; ///< @brief （概要）同じ指示での再探索回数。新しい指示か十分な前進でリセットする。
    Vector3 m_moveRetryOrigin{}; ///< @brief （概要）再探索後に十分前進したか確認する基準点。
    bool m_showGrid = false; ///< @brief （概要）通行可能なグリッドの表示。
    float m_gridDisplayRadius = 250.0f; ///< @brief （概要）プレイヤーからグリッドを表示する距離。
    bool m_showBlockedGrid = false; ///< @brief （概要）通行できないグリッドの表示。
    bool m_showCollision = false; ///< @brief （概要）床と壁のコリジョンの表示。
    bool m_showSearchPath = false; ///< @brief （概要）短縮前の探索経路の表示。
    bool m_showPath = false; ///< @brief （概要）実際に使用する移動経路の表示。
    /** @brief （概要）守備敵ごとに独立して保存する、確認用の範囲表示。AIの判断には使わない。 */
    struct GuardianRangeVisibility
    {
        bool vision=false; ///< @brief （概要）敵の現在位置を中心とする索敵距離を水色で表示するか。
        bool attack=false; ///< @brief （概要）敵の現在位置を中心とする通常攻撃射程を橙色で表示するか。
        bool leash=false; ///< @brief （概要）守っている建造物を中心とする守備範囲を赤色で表示するか。
    };
    std::array<GuardianRangeVisibility,2> m_guardianRangeVisibility; ///< @brief （概要）タワー・ネクサスの守備敵それぞれの表示設定。
    int m_selectedGuardian=0; ///< @brief （概要）プルダウンで選んだ調整・可視化対象。0はタワー、1はネクサス。攻略順や行動対象は変更しない。
    bool m_showCharacterCollision = false; ///< @brief （概要）プレイヤーと守護敵の判定を表示する。
    bool m_showPlacementPreview = false; ///< @brief （概要）編集中の配置予定位置を表示するか。初期値はOFF。
    bool m_showEnemyPath = false; ///< @brief （概要）守護敵の移動経路の表示。
    bool m_enemyAttackEnabled = false; ///< @brief （概要）探索中に守護敵が通常攻撃を行うか。初期値は無効。
    /** @brief （概要）フィールドの配置と確認用表示を調整する。 */
    void DrawFieldSettings();
    /** @brief （概要）視界・追跡制限を評価し、時間予算内の探索と確認済み経路上の歩行を進める。
     * @param dt （引数）フレームの経過秒数。 */
    void UpdateGuardians(float dt);
    /** @brief （概要）敵専用の探索を予約する。前回の経路は取り消すが、プレイヤーの探索は変更しない。 */
    void BeginGuardianRoute(size_t index,bool returning);
    /** @brief （概要）キャッシュ済み隣接区間を使い、敵のA*と接続検査を小さな単位で進める。 */
    void StepGuardianRoute(size_t index);
    /** @brief （概要）状態・パラメータ・保存操作・探索計測をフィールド設定に表示する。 */
    void DrawGuardianSettings();
    /** @brief （概要）守備AIの有効状態と敵ごとの設定をユーザー設定から読み込む。 */
    void LoadGuardianSettings();
    /** @brief （概要）配置予定位置の床と歩行グリッドの状態。 */
    enum class PlacementStatus { Valid, NoFloor, OutsideGrid, Blocked, StructureOverlap };
    /** @brief （概要）反映済みの地形で、編集中の配置位置と状態を調べる。
     * @param index （引数） プレイヤー0、守護敵1〜2、建造物3〜4。
     * @param position （引数） マーカー描画に使う位置を受け取る。
     * @return （戻り値）床と歩行グリッドの判定結果。 */
    PlacementStatus CheckPlacement(std::size_t index, Vector3& position);

    /** @brief （概要）進行状況から攻撃できる対象を選ぶ。 */
    int AvailableTarget() const;
    /** @brief （概要）射撃モーションを開始し、矢の生成を予約する。 */
    void StartAttack(bool player, int target);
    /** @brief （概要）対戦と同じ設定ファイルから通常攻撃の時間と補間を読み込む。 */
    void LoadAttackTiming();
    /** @brief （概要）攻撃段階と待機・移動に応じて両陣営のモーションを進める。 */
    void UpdateCharacterAnimations(float dt);
    /** @brief （概要）現在の床・壁・キャラクター半径と建造物から歩行グリッドを構築する。 */
    void RebuildNavigationGrid();
    /** @brief （概要）移動候補に床と歩行可能グリッドがある場合だけ、高さを床に合わせる。
     * @param position （引数）確認する座標。成功した場合だけY座標を更新する。
     * @return （戻り値）床の取得と身体半径を含む歩行判定に成功すればtrue。
     * @details （詳細）床なしを高さ0として扱わず、移動後と壁の押し戻し後に同じ条件を使う。 */
    bool TryGroundPlayerPosition(Vector3& position);
    /** @brief （概要）現在の地形・身体サイズの条件を記録して、安全確認済み区間を作る。
     * @details （詳細）この関数自体は安全確認を実行しない。検査済みの区間にだけ使う。 */
    CertifiedSegment MakeCertifiedSegment(const Vector3& start,const Vector3& end) const;
    /** @brief （概要）安全確認後に地形・歩行可否・身体サイズが変わっていないか確認する。 */
    bool IsTraversalCurrent(const TraversalStamp& stamp) const;
    /** @brief （概要）確認済みのXZ線分上にいるかを、浮動小数点の微小な誤差だけ許容して確認する。 */
    bool IsOnCertifiedSegment(const Vector3& position,const CertifiedSegment& segment) const;
    /**
     * @brief （概要）確認済み区間上の候補位置について、歩行可否と床を確認して接地する。
     * @param[in,out] position （引数）ワールド座標の移動候補。成功時だけYを床の高さへ更新し、XZは変更しない。
     * @param[in] segment （引数）通行確認済みの線分と、その確認時の地形・身体条件。
     * @return （戻り値）区間の保証が現在も有効で、候補が区間上の歩行可能な場所にあり、有限の床高さを取得できた場合はtrue。
     *         falseの場合はpositionを変更しない。
     * @details （詳細）座標と床高さの単位はマップと共通のワールド単位。壁との接触計算・押し戻しは行わない。
     *          グリッド・床・壁の更新番号、身体の半径または高さが変わった保証は受け付けない。
     */
    bool TryCertifiedFloor(Vector3& position,const CertifiedSegment& segment);
    /** @brief （概要）検査に成功した現在位置を、次に移動を拒否した場合の復帰先として保存する。
     * @details （詳細）呼び出す前に床と全身の安全性、または有効な区間の保証を確認しておく。 */
    void RecordSafePlayerPosition();
    /** @brief （概要）押し戻しを使わず、最後の安全位置へ戻す。
     * @return （戻り値）有効な復帰位置へ戻せた場合はtrue。
     * @details （詳細）地形・身体が変わっていれば復帰先を再検査する。その点が無効になった場合だけ開始地点も確認する。
     * どちらも無効なら位置や高さを新しく捏造せず、移動を停止する。 */
    bool RestoreSafePlayerPosition();
    /** @brief （概要）固定地形・グリッドの大きさ・身体サイズの変更でキャッシュを無効化する。
     * @details （詳細）建造物による通行可否の変更だけでは固定地形の結果を捨てず、利用時に動的な禁止を確認する。 */
    void RefreshNavigationCache();
    /** @brief （概要）固定地形のノード中心と全隣接区間をロード中に確認し、クリック時は計算済みの結果を使う。
     * @details （詳細）建造物の動的な通行禁止を重ねる前に実行する。地形か身体サイズが変われば再構築する。 */
    void PrecomputeStaticNavigation();
    /** @brief （概要）移動中に先行経路の続きを検査し、今の終点へ到着する前に次の安全区間を追加する。 */
    bool StepLeadExtension();
    /** @brief （概要）実際の床の高さと全身の判定を使い、直線区間を安全に進めるか確認する。
     * @param start （引数）実際に進み始める位置。
     * @param end （引数）次の移動先。
     * @return （戻り値）床なし・壁・歩行不可・斜めの角抜けがなければtrue。
     * @details （詳細）経路探索、短縮、実際の移動で同じ判定を使う。 */
    bool CanTraversePlayerSegment(const Vector3& start,const Vector3& end);
    /** @brief （概要）最新の移動指示を予約し、古い未完成の探索を取り消す。
     * @param goal （引数）クリックまたは建造物の位置。
     * @param structure （引数）建造物の射程内への最短経路ならtrue。
     * @param retry （引数）同じ指示の安全確認失敗後の再探索か。 */
    bool BeginNavigationJob(const Vector3& goal,bool structure,bool retry);
    /** @brief （概要）約1msの時間予算内で探索・接続確認・短縮を進める。単一の点判定は途中で中断しない。 */
    void UpdateNavigationJob();
    /** @brief （概要）探索状態を小さな処理単位だけ進め、次の中断位置を保存する。 */
    void StepNavigationJob();
    /** @brief （概要）長い安全確認の開始位置・進捗を保存する。
     * @param target （引数）先行延長など別の検査先を指定する。省略時は本経路用の進捗を使う。 */
    void BeginNavigationProbe(const Vector3& start,const Vector3& end,NavigationJob::Probe* target=nullptr);
    /** @brief （概要）床・全身・角抜けの確認を1サンプルだけ進める。
     * @param target （引数）進める検査。省略時は本経路用の進捗を使う。 */
    void StepNavigationProbe(NavigationJob::Probe* target=nullptr);
    /** @brief （概要）未完成の経路を取り消す。現在採用済みの経路は変更しない。 */
    void CancelNavigationJob();
    bool HasNavigationJob() const { return m_navigationJob.phase!=NavigationJob::Phase::Idle; }
    /** @brief （概要）発射時刻に矢を生成する。 */
    void Fire(bool player, int target, const Vector3& direction, float firstFrameTime);
    /** @brief （概要）対戦と同じレイ判定で、マウス下の守護敵・建造物を選ぶ。 */
    int PickTarget() const;
    /** @brief （概要）クリック先と8近傍への到達可否を調べ、移動先と経路を決める。
     * @param goal （引数）実際にクリックしたワールド位置。
     * @param retry （引数）内部の再探索ならtrue。元の指示の再探索回数を維持する。
     * @details （詳細）近傍にも到達できなければ、クリック方向の障害物の手前まで直進する。 */
    void SetMovePath(const Vector3& goal,bool retry=false);
    /** @brief （概要）建造物の射程内へ向かう、グリッド上で最短の経路を作る。
     * @param target （引数）攻撃する建造物の位置。
     * @param retry （引数）安全確認失敗後の再探索ならtrue。
     * @return （戻り値）探索の予約を受け付ければtrue。完成・到達不能の確定は後続フレームで行う。 */
    bool SetStructureAttackPath(const Vector3& target,bool retry=false);
    /** @brief （概要）現在のカメラからクリックした地形位置を求め、床のない場所も移動指示として受け付ける。
     * @param hit （引数）地形、または固定基準平面に投影した指示位置。
     * @return （戻り値）クリック方向の指示位置を求められればtrue。歩行可能かどうかは別途判定する。 */
    bool GetMouseGroundPosition(Vector3& hit) const;
    /** @brief （概要）画面端移動、スペース追従とホイールズームを反映する。 */
    void UpdateFieldCamera(float dt, bool uiCapturingInput);
    /** @brief （概要）画面内に収まるミニマップの表示矩形を求める。
     * @param minimum （引数）ゲーム画面内での左上座標。
     * @param maximum （引数）ゲーム画面内での右下座標。 */
    void GetMiniMapRect(Vector2& minimum, Vector2& maximum) const;
    /** @brief （概要）金枠の内側にある地図の表示・操作範囲を求める。
     * @param minimum （引数）地図の左上。
     * @param maximum （引数）地図の右下。 */
    void GetMiniMapContentRect(Vector2& minimum, Vector2& maximum) const;
    /** @brief （概要）マップの拡大率を含むワールド範囲からミニマップ座標へ変換する。
     * @param world （引数）ワールド座標。
     * @return （戻り値）ゲーム画面内のミニマップ座標。 */
    Vector2 WorldToMiniMap(const Vector3& world) const;
    /** @brief （概要）背景画像内の位置を、拡大率と配置を反映したワールド座標へ戻す。
     * @param uv （引数）画像左上が0、右下が1の正規化座標。
     * @return （戻り値）表示モデルと同じ変換を適用したワールド座標。 */
    Vector3 MiniMapToWorld(const Vector2& uv) const;
    /** @brief （概要）左ドラッグのカメラ移動と右クリックの移動指示を処理する。
     * @param blocked （引数）設定画面などがマウス操作を使用中か。
     * @return （戻り値）クリックやドラッグを受け取った場合はtrue。カーソルが重なっただけならfalse。 */
    bool UpdateMiniMapInput(bool blocked);
    /** @brief （概要）既存素材で地図・生存中の対象・実際のカメラ範囲を描画する。 */
    void DrawMiniMap();
    /** @brief （概要）遭遇時の被弾と暗転、対戦後のフェードインを画面に表示する。 */
    void DrawEncounterTransition();
    /** @brief （概要）探索中の操作案内と、途中で案内をやめるボタンを表示する。 */
    void DrawTutorialHud();
};

REGISTER_CLASS(FieldScene)
