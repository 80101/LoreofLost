/** @file
 * @brief （概要）対戦の状態・素材の寿命と、更新・描画の入口。
 */
#pragma once
#include "../ui/menu/TutorialPanelLayout.h"
#include "../gameplay/battle/BattleWallClickCache.h"
#include "../settings/BattleSettings.h"
#include <memory>
#include <array>
#include <deque>
#include <cstdint>
#include <string>
#include "../system/scene/SceneClassFactory.h"
#include "../system/scene/IScene.h"
#include "../system/rendering/C3DShape.h"
#include "../system/rendering/Camera.h"
#include "../system/collision/Collision.h"
#include "../gameplay/objects/DamageTarget.h"
#include "../gameplay/characters/Player.h"
#include "../gameplay/environment/FieldBackdrop.h"
#include "../gameplay/environment/ArenaSkirt.h"
#include "../gameplay/environment/BattleGarden.h"
#include "../gameplay/world/Wall.h"
#include "../gameplay/characters/Enemy.h"
#include "../gameplay/projectiles/Projectile.h"
#include "../ui/battle/RangeIndicator.h"
#include "../ui/world/MoveIndicator.h"
#include "../gameplay/world/Structure.h"
#include "../gameplay/characters/BossEnemy.h"
#include "../gameplay/projectiles/EnemyProjectile.h"
#include "../gameplay/projectiles/BossProjectile.h"
#include "../ui/world/HPBar.h"
#include "../ui/cursor/MouseCursor.h"
#include "../gameplay/effects/HitStop.h"
#include "../gameplay/effects/CameraShake.h"
#include "../ui/effects/DamageNumber.h"
#include "../system/rendering/particles/ParticleManager.h"
#include "../system/collision/MapCollision.h"
#include "../system/navigation/NavigationGrid.h"
#include "../system/navigation/AStar.h"
#include "../system/audio/Sound.h"
#include "../ui/menu/GameMenuUi.h"
#include "../gameplay/tutorial/BattlePracticeState.h"
#include "../gameplay/ai/AiStateMachine.h"
#include "../settings/ArenaMapSettings.h"
#include "../gameplay/ai/AiUtility.h"
#include "../gameplay/ai/evaluation/AiDecisionDiagnostics.h"
#include "../gameplay/ai/evaluation/AiSituationEvaluator.h"
#include "../gameplay/ai/evaluation/AiPersonalitySelector.h"
#include "../system/rendering/ProjectileTrailRenderer.h"
#include "../gameplay/battle/CombatFeedback.h"
#include "../gameplay/battle/SpacingSuccessFeedback.h"
#include "../gameplay/battle/BattleEndingTimeline.h"
#include "../gameplay/battle/BattleCountdownTimeline.h"
#include "../ui/common/UiSoftTexture.h"
#include "../system/rendering/ShadowMap.h"
#include "../system/animation/CAnimationData.h"
#include "../system/animation/CAnimationMeshBlender.h"
#include "../system/animation/CAnimationObject.h"
#include "../system/resources/SharedCharacterAssets.h"
#include "../system/rendering/CTexture.h"
#include "../system/rendering/CVertexBuffer.h"
#include "../system/rendering/CIndexBuffer.h"
#include "../system/rendering/CMaterial.h"
#include "../system/rendering/CStaticMesh.h"
#include "../system/rendering/CStaticMeshRenderer.h"
#include "../system/math/Transform.h"
#include "../system/rendering/CRenderTarget.h"
#include "../system/rendering/CPostProcess.h"
#include <vector>

class MatchResource : public DamageTarget
{
public:
	void Place(const Vector3& position)
	{
		m_position = position;
		m_sphere.center = position;
		m_sphere.radius = 22.0f;
	}
	void Reset() { m_active = false; m_generation = 0; }
	void Spawn() { m_active = true; ++m_generation; }
	void Damage(int) override { m_active = false; }
	bool IsDead() const override { return !m_active; }
	const GM31::GE::Collision::BoundingSphere& GetWorldBoundingSphere() const override { return m_sphere; }
	Vector3 getPos() const override { return m_position; }
	SRT getSRT() const override { SRT value{}; value.pos = m_position; return value; }
	int GetGeneration() const override { return m_generation; }
private:
	Vector3 m_position;
	GM31::GE::Collision::BoundingSphere m_sphere{};
	bool m_active = false;
	int m_generation = 0;
};

/**
 * @brief （概要）射程、資源、Q、勝敗判定を扱う一対一の対戦シーン。
 * @details （詳細）旧WallSceneの対戦処理を移し、探索用FieldSceneと役割を分ける。
 */
class BattleScene : public IScene 
{
public:
	static constexpr int ENEMYMAX = 50;

	explicit BattleScene();
	void update(uint64_t deltatime) override;
	void draw(uint64_t deltatime) override;
	void init() override;
	void dispose() override;
	bool UsesGameMenu() const override {return true;}

	player* getplayer() {
		return m_player.get();
	}

	Vector3 GetMouseWorldPos(); // マウス(スクリーン座標)からワールド座標を求める

	//void CreateProjectile(); // プレイヤー攻撃生成その１：プレイヤーの位置に生成、動かない
	void CreateProjectile(DamageTarget* target); // プレイヤー攻撃生成その２：敵をクリック出来てたら敵への追尾
	void CreateBossProjectile(const Vector3& startPos, const Vector3& targetPos, float speed, bool stun);  // ボス敵攻撃生成 プレイヤーの方向に発射 少し追

	GM31::GE::Collision::Ray GetMouseRay(); // // スクリーン座標からワールド空間のレイを生成
	enemy* PickEnemy(); // 敵がマウスと重なってるか判定
	DamageTarget* PickTarget(); // 攻撃可能オブジェクトがマウスと重なってるか判定

    /** @brief （概要）地面への直接移動指示を適用する。確定済みの攻撃は発射まで維持する。
     * @param click （引数）ワールド座標の入力位置。目的地補正と経路探索へ順に渡す。 */
    void ApplyGroundMoveCommand(const Vector3& click);
	void MovePlayerWithPath(const Vector3& goal); // A*経路探索でプレイヤー移動
	std::vector<Vector3> SmoothPath(const std::vector<Vector3>& path, const float& radius); // 移動経路をスムーズに
	void MoveEnemyWithPath(enemy* e); // A*経路探索でエネミー移動

	Vector3 ResolveMoveGoal(const Vector3& clickPos); // ゴールノードが壁の中にある時
	/** @brief （概要）比較・取り消し用として、最適化前の補正処理を保持する。 */
	Vector3 ResolveMoveGoalLegacy(const Vector3& clickPos);
	/** @brief （概要）固定地形と身体条件が変わった場合だけ、クリック前に安全接続を再生成する。 */
	void PrepareWallClickCache();
	/** @brief （概要）実座標の床・歩行可否・球接触を確認し、同一条件の結果を再利用する。 */
	bool WallClickSafePoint(BattleMoveGoal::Point point);
	/** @brief （概要）最大5ワールド単位の間隔で区間を安全確認する。 */
	bool WallClickCanMove(BattleMoveGoal::Point from,BattleMoveGoal::Point to);


	/** @brief （概要）既存の型名を保ち、設定定義を専用ファイルから参照する。 */
	using OverlayLineId = BattleConfiguration::OverlayLineId;
	using OverlayLine = BattleConfiguration::OverlayLine;
	using AttackPhaseRatio = BattleConfiguration::AttackPhaseRatio;
	using SpacingMatchSettings = BattleConfiguration::SpacingMatchSettings;
	using enum BattleConfiguration::OverlayLineId;
	struct PokeState
	{
		bool aiming = false; // プレイヤーのQ長押し中。移動でき、モーションと攻撃硬直は始めない。
		bool windingUp = false; ///< @brief （概要）Q発射前の動作中か。照準を出すだけのaimingとは分け、移動・通常攻撃をロックする。
		bool windupFresh = false; ///< @brief （概要）発動直後の更新を識別するフラグ。更新時に解除し、ため時間は同じステップから消費する。
		float windupTimer = 0.0f; ///< @brief （概要）発射までの残り戦闘秒数。スローと一時停止の影響を受ける。
		float windupDuration = 0.0f; ///< @brief （概要）Q開始時に確定した発射前動作の総戦闘秒数。動作進捗の分母に使う。
		float releaseTiming = 1.0f; ///< @brief （概要）開始時に保持したアニメーション内の発射割合（0～1）。表示と発射時刻の対応に使う。
		float recoveryTimer = 0.0f; ///< @brief （概要）発射後に残る行動ロックの戦闘秒数。再使用待ちとは別。
		float recoveryDuration = 0.0f; ///< @brief （概要）発射時に確定した反動の総戦闘秒数。反動モーションの進捗計算用。
		float cooldownTimer = 0.0f; ///< @brief （概要）次のQを使えるまでの残り戦闘秒数。反動中でなくても0になるまで再使用できない。
		/** @brief （概要）Q開始時に確定した待ち時間。表示中の設定変更でも割合を保つ。 */
		float cooldownDuration = 0.0f;
		float releaseOffset = 0.0f; ///< @brief （概要）今回の戦闘ステップ開始から発射までの秒数。発射後の残り時間だけ弾を進めるために使う。
		float activeRecovery = 0.0f; ///< @brief （概要）Q開始時に固定した発射後の反動秒数。途中の設定変更を開始済みQへ混ぜない。
		Vector3 start; ///< @brief （概要）発射位置のワールド座標。方向の始点で、地面クリックの位置ではない。
		Vector3 direction; ///< @brief （概要）発動時に固定したQのワールド方向。発射後に標的を追尾しない。
		int castId = 0; ///< @brief （概要）この個体がQを開始した連番。AIが同じ予告へ何度も回避判断しないために観測する。
	};
	struct PokeShot
	{
		Vector3 position; ///< @brief （概要）このステップで命中判定を始めるQのワールド位置。判定後は移動先へ更新する。
		/** @brief （概要）このフレームでQが移動した区間の始点。 */
		Vector3 previousPosition;
		Vector3 direction; ///< @brief （概要）発射時の直進方向。標的の現在位置から再計算しない。
		float remaining = 0.0f; ///< @brief （概要）Qが進める残り距離。単位はワールド距離で、秒数ではない。
		bool fromPlayer = false; ///< @brief （概要）プレイヤー発射ならtrue、敵発射ならfalse。判定対象・色・取得者を分ける。
        float speed = 0.0f; ///< @brief （概要）発射時に確定したQの速さ。単位はワールド距離／戦闘秒。
        float softLightRemainder=0; ///< @brief （概要）Qの残光サンプルの余り秒。飛翔・命中判定には使用しない。
        float radius = 0.0f; ///< @brief （概要）掃引接触判定で使うQの半径。単位はワールド距離。
        int damage = 1; ///< @brief （概要）人物へ命中した時のHP減少量。勝利資源の取得回数とは別。
        float frameBegin = 0.0f; ///< @brief （概要）このステップ開始から弾が有効になるまでの戦闘秒数。前ステップから飛んでいれば0。
        double launchedAt = 0.0; ///< @brief （概要）発射時の累積戦闘時刻（秒）。接触時刻が同じ場合の処理順に使う。
        uint64_t order = 0; ///< @brief （概要）発射順を一意に示す番号。命中順の決定とQ空振りの追跡に使う。
        bool hitCharacter = false; ///< @brief （概要）このQが相手キャラクターに命中済みならtrue。
        int hitResourceGeneration = -1; ///< @brief （概要）命中済みの資源の識別番号。同じ資源への重複命中を防ぐ。
    };
	using MatchIntent = AiStateMachine::State;
	// AIが「見た」情報。履歴を残し、aiReactionで指定した遅延を反映して行動を決める。
	struct AIObservation
	{
		float time = 0.0f; ///< @brief （概要）観測を取得したAIの累積戦闘時刻（秒）。反応遅延を適用する履歴の基準。
		Vector3 playerPosition; ///< @brief （概要）観測時点のプレイヤー位置。判断時点の最新位置とは限らない。
		float playerAttackCooldown = 0.0f; ///< @brief （概要）観測時点の通常攻撃待ち時間。単位は戦闘秒。
		bool playerAttackWindup = false; ///< @brief （概要）観測時点でプレイヤーが通常攻撃の準備中だったか。
		Vector3 pokeDirection; ///< @brief （概要）観測したプレイヤーQの発射予定方向。
		float pokeWindup = 0.0f; ///< @brief （概要）観測したQの発射までの残り戦闘秒数。0は準備していない状態。
		float pokeRecovery = 0.0f; ///< @brief （概要）観測したQ発射後の反動の残り戦闘秒数。
		int pokeId = 0; ///< @brief （概要）観測したQ開始番号。過去に回避した同じQへの再反応を防ぐ。
		Vector3 resourcePosition; ///< @brief （概要）観測時点の勝利資源のワールド位置。
		bool resourceActive = false; ///< @brief （概要）観測時点で勝利資源を取得できたか。
		float resourceTimer = 0.0f; ///< @brief （概要）観測時点の勝利資源の再出現までの戦闘秒数。
		int resourceGeneration = 0; ///< @brief （概要）観測した資源の世代。再出現後の別世代と混同しないための番号。
		bool playerTargetsResource = false; ///< @brief （概要）AIが観測した時点でプレイヤーが資源を攻撃対象にしている。
		float pokeCooldown = 0.0f; ///< @brief （概要）診断表示用に履歴へ保存する相手のQ再使用待ち時間。
	};
	// All impacts share one timeline, independent of their container/update order.
    struct CombatEvent
    {
        double time = 0.0; ///< @brief （概要）今回の戦闘ステップ開始から接触までの秒数。発射側のコンテナ順と無関係に整列する。
        double launchedAt = 0.0; ///< @brief （概要）発射時の累積戦闘時刻（秒）。同時接触時の比較に使う。
        uint64_t order = 0; ///< @brief （概要）発射の連番。同時刻・同発射時刻のイベント順を安定させる。
        bool fromPlayer = false; ///< @brief （概要）攻撃・取得の主体。trueはプレイヤー、falseは敵。
        bool resource = false; ///< @brief （概要）紫の勝利資源への命中か。花への命中はflower参照で区別する。
        int generation = 0; ///< @brief （概要）矢が記録した資源・花の世代。接触確定時に現在世代と照合する。
        int damage = 1; ///< @brief （概要）人物へのHP減少量。資源・花ではそれぞれの取得規則を使う。
        Vector3 direction = Vector3::Zero; ///< @brief （概要）接触演出に渡すワールド方向。
        bool territory = false; ///< @brief （概要）陣地の継続被害か。弾による接触と区別し、無敵の適用対象から外す。
        bool q = false; ///< @brief （概要）Qの命中結果か。通常矢と陣地ダメージはfalse。
        Vector3 contactPosition=Vector3::Zero; ///< @brief （概要）接触時刻のワールド座標。命中光を出す位置。
        HealingFlower* flower=nullptr; ///< @brief （概要）通常矢の回復花への命中。勝利条件用資源・人物への命中とは別に処理する。
    };
    struct TerritoryClock
    {
        double nextDamage = -1.0; ///< @brief （概要）次に陣地被害を与える累積戦闘時刻（秒）。負値は未開始。
        double interval = 1.0; ///< @brief （概要）陣地被害の間隔（戦闘秒）。描画FPSでは数えない。
        int damage = 1; ///< @brief （概要）1回の陣地被害で減らすHP。
    };
    std::vector<CombatEvent> m_combatEvents; ///< @brief （概要）このステップの接触候補。時刻順に並べてからHP・取得を確定する。
    TerritoryClock m_playerTerritoryClock, m_enemyTerritoryClock; ///< @brief （概要）両陣営それぞれの継続被害時計。侵入者ごとに開始・解除する。
    double m_combatTime = 0.0; ///< @brief （概要）対戦開始からの累積戦闘秒数。スロー・一時停止を反映する。
    uint64_t m_combatOrder = 0; ///< @brief （概要）この対戦の発射順の発番元。
    int m_matchWinner = 0; // 0: playing, 1: player, 2: AI
    int m_playerDamageDealt = 0, m_enemyDamageDealt = 0; ///< @brief （概要）リザルトへ渡す両陣営の確定済み与ダメージ（HP）。
    float m_combatStep = 0.0f; ///< @brief （概要）今回の移動・戦闘に共用する時間幅（戦闘秒）。
    Vector3 m_playerFrameStart, m_enemyFrameStart; ///< @brief （概要）ステップ開始時の両者のワールド位置。移動対象と弾の掃引判定に使う。
    /** @brief （概要）弾と移動対象の掃引接触を求め、時刻順にダメージ・取得・回復を確定する。
     * @param dt （引数）今回の戦闘秒数。弾・対象とも同じ時間区間を使う。 */
    void ResolveCombatFrame(float dt);
    /** @brief （概要）陣地内の滞在時間から、このステップ中の継続被害イベントを追加する。
     * @param dt （引数）今回の戦闘秒数。
     * @param boss （引数）敵個体への非所有参照。敵がいなければnullptr。 */
    void QueueTerritoryEvents(float dt, BossEnemy* boss);
    /** @brief （概要）通常攻撃が実際に発射された時刻と標的世代を持つ追尾矢を生成する。
     * @param fromPlayer （引数）プレイヤーからの発射ならtrue。
     * @param target （引数）プレイヤー矢の対象。敵矢はnullptrでプレイヤーを狙う。対象はシーンが所有する。
     * @param start （引数）ステップ終了位置基準の発射ワールド座標。移動分から発射時の位置へ補正する。
     * @param releaseOffset （引数）ステップ開始から発射までの戦闘秒数。 */
    void SpawnAutoShot(bool fromPlayer, DamageTarget* target, const Vector3& start, float releaseOffset);
    SpacingMatchSettings m_spacingSettings;
	/** @brief （概要）敵の行動を一時停止するデバッグ専用状態。起動時は解除し、設定ファイルには保存しない。 */
	bool m_debugEnemyStopped = false;
	Vector3 m_aiObservedVelocity=Vector3::Zero, m_aiLastObservedPosition=Vector3::Zero; ///< @brief （概要）遅延観測のみから求めた相手の速度と前回位置。
	float m_aiLastObservedTime=-1.0f; ///< @brief （概要）速度を更新した観測時刻。新しい試合では無効化する。
	PokeState m_playerPoke;
	PokeState m_enemyPoke;
	std::vector<PokeShot> m_pokeShots;
	CVertexBuffer<VERTEX_3D> m_qAimVertices;
	CIndexBuffer m_qAimIndices;
	CMaterial m_qAimMaterial;
	/** @brief （概要）資源の石台座をテクスチャなしの石色で描くマテリアル。 */
	CMaterial m_resourcePedestalMaterial;
	FieldBackdrop m_arenaBackdrop; ///< @brief （概要）アリーナの下へ広がる森と、専用輪郭に沿う影・霧。
	float m_appliedArenaSlopeHeight = -1.0f; ///< @brief （概要）直前に頂点へ反映した高低差。
	float m_appliedArenaSlopeWidth = -1.0f; ///< @brief （概要）直前に頂点へ反映した広さ。
	/** @brief （概要）変更があった時だけ斜面を更新し、森と装飾の接地を維持する。 */
	void UpdateArenaEnvironment();
	/** @brief （概要）最小ズーム設定をカメラへ適用し、必要な場合だけ距離を戻す。
	 * @details （詳細）設定画面の操作中や対戦開始前も反映し、現在の注視点は保持する。 */
	void ApplyCameraZoomLimit();
	ArenaSkirt m_arenaSkirt; ///< @brief （概要）床の外側だけに追加する、厚みと起伏のある側面。
	/** @brief （概要）外周の岩だけに使う灰褐色のマテリアル。 */
	CMaterial m_environmentRockMaterial;
	/** @brief （概要）石台座を地面に寝かせるための回転。 */
	Vector3 m_resourcePedestalRotation = Vector3::Zero;
	/** @brief （概要）回転後の台座の中心と底を原点にそろえるための移動量。 */
	Vector3 m_resourcePedestalLocalOffset = Vector3::Zero;
	CTexture m_qAimTexture;
	CTexture m_qAimFlowTexture; ///< @brief （概要）照準の内側へ重ねる青白い魔力の光。
	CVertexBuffer<VERTEX_3D> m_qAimFlowVertices; ///< @brief （概要）光画像の透明余白を除いた描画用頂点。
	bool m_qAimFlowReady=false; ///< @brief （概要）内側の光画像を読み込めたか。
	float m_qAimFlowPhase=0.0f; ///< @brief （概要）根元から先端へ流れる光の周期。0以上1未満。
	CTexture m_playerRangeOutline; ///< @brief （概要）プレイヤー射程の水色の透過輪郭画像。
	CTexture m_enemyRangeOutline; ///< @brief （概要）敵射程の赤橙色の透過破線画像。
	CTexture m_rangeFillTexture; ///< @brief （概要）攻撃指示時に一瞬だけ使う円形の塗り画像。
	CVertexBuffer<VERTEX_3D> m_enemyRangeHighlight; ///< @brief （概要）敵画像のプレイヤー方向だけを重ねる扇形頂点。
	bool m_playerRangeReady=false, m_enemyRangeReady=false, m_rangeFillReady=false; ///< @brief （概要）各画像の読み込み成功状態。
	float m_playerRangeFlash=0; ///< @brief （概要）攻撃指示時に射程内を表示する残り秒数。
	float m_playerRangeFlashDuration=0.4f; ///< @brief （概要）現在の塗り演出を始めた時点の表示時間。
	std::array<float,2> m_rangeRotationAngles{}; ///< @brief （概要）秒数基準で更新する両者の輪郭の回転角。単位はラジアン。
	/** @brief （概要）画像の射程、攻撃指示の塗り、敵射程内の方向強調を地面上に描く。 */
	void DrawAttackRanges();
	bool m_qAimReady = false;
	MatchResource m_resource;
    BattleGarden m_garden; ///< @brief （概要）1対1の花2株と短い壁。練習中は無効、保存済み設定は変更しない。
    float m_flowerAiTimer=0.f; ///< @brief （概要）花の候補・経路を確認するまでのシミュレーション秒。毎フレーム探索しない。
    HealingFlower* m_enemyFlowerGoal=nullptr; ///< @brief （概要）敵が回復を狙う花。満開消失時は通常判断へ戻す。
    /** @brief （概要）回復が必要な敵だけ、到達できる花を間欠探索して既存攻撃段階へ接続する。 */
    bool UpdateEnemyHealingPlan(BossEnemy& boss,float seconds);
	float m_resourceTimer = 2.5f;
	/** @brief （概要）今回の資源待機開始時の秒数。途中の設定変更で円が跳ばないよう保持する。 */
	float m_resourceWaitDuration = 2.5f;
	float m_resourceVisualAge = 0.0f;
	bool m_hoverResource = false;
	float m_resourceSelectedTimer = 0.0f;
	int m_playerResources = 0;
	int m_enemyResources = 0;
	double m_playerTerritoryTimer = 0.0;
	double m_enemyTerritoryTimer = 0.0;
	bool m_spacingMatchEnded = false;
	bool m_matchResultReady = false; // 勝敗確定後、死亡モーションが終わってから結果を表示する。
	Vector3 m_playerLethalHitDirection = Vector3::Zero;
	Vector3 m_enemyLethalHitDirection = Vector3::Zero;
	bool m_matchStarted = false;
	float m_matchOverlayTime = 0.0f;
	BattleEndingTimeline m_battleEnding; ///< @brief （概要）死亡モーションと並行して進む勝敗演出と暗転待ち。
	bool m_battleEndingBlackDrawn=false; ///< @brief （概要）今回描画したフレームが完全な暗転か。
	std::array<CTexture,2> m_battleEndingBanners; ///< @brief （概要）勝利・敗北の順で保持する決着演出専用バナー。
	std::array<UiSoftTexture,2> m_battleEndingSoft; ///< @brief （概要）読み込み時だけ作る、にじみから鮮明へ移る表示用画像。
	/** @brief （概要）決着バナーの登場・余韻・退場と暗転を描く。 */
	void DrawBattleEnding();
	/** @brief （概要）決着・登場・文字の段階で単発音を鳴らし、暗転中は余韻を減衰させる。 */
	void UpdateBattleEndingAudio();
	/** @brief （概要）秒読みの金枠・点灯・開戦プレートを同じ時計で描く。 */
	void DrawBattleCountdown();
	/** @brief （概要）現在の数字・開戦に対応する音を重複なく再生する。 */
	void PlayBattleCountdownCue();
	/** @brief （概要）開始・終了の画面提示を確認し、演出の待ち条件を解除する。 */
	void OnFramePresented() override;
	/** @brief （概要）タイトル・フィールドからの対戦で、暗転解除と開始カウントを順番に進める段階。 */
	enum class CampaignIntroPhase { WaitForDraw, FadeIn, Clear, Countdown };
	CampaignIntroPhase m_campaignIntroPhase = CampaignIntroPhase::WaitForDraw; ///< @brief （概要）現在の開始演出の段階。
	float m_campaignIntroTime = 0.0f; ///< @brief （概要）現在の開始演出の段階で経過した秒数。
	bool m_campaignIntroDrawn = false; ///< @brief （概要）読み込み後の黒い画面を実際に提示したか。
	bool m_campaignClearPresented=false; ///< @brief （概要）暗転が完全に明けた画面を実際に提示したか。
	BattleCountdownTimeline m_countdown; ///< @brief （概要）3秒後の開戦と退場までの時間を一元管理する。
	std::array<CTexture,2> m_countdownTextures; ///< @brief （概要）秒読みの円形装飾・開戦プレート。再戦でも保持する。
	float m_campaignReturnFade = -1.0f; ///< @brief （概要）探索に戻る前の暗転時間。負値は未開始。
	AiStateMachine m_aiStateMachine;
	AiUtility::Result m_aiUtilityResult; ///< @brief （概要）旧判断方式で最後に計算した通常行動の点数。
	bool m_aiUtilityHasResult = false; ///< @brief （概要）旧判断方式で採点済みか。診断用の共通点とは区別する。
	int m_aiLastDodgedPoke = 0; ///< @brief （概要）同じQに何度も反応しないために記録するQ識別番号。
	std::deque<AIObservation> m_aiObservations;
	Vector3 m_aiDestination;
	float m_aiTime = 0.0f;
	// 短時間は同じ意図を保ち、毎フレーム目的地が揺れるのを防ぐ。
	float m_aiIntentRemaining = 0.0f;
	std::string m_aiReason;
	std::string m_spacingSettingsStatus;
	void UpdateSpacingMatch(float dt);
	/** @brief （概要）観測した状況から旧判断方式の4種類で行動し、共通評価を診断用に記録する。 */
	void UpdateEnemyAI(BossEnemy* boss, float dt);
	/** @brief （概要）診断の仮候補に歩行可能性検査を適用する。
	 * @param input （引数）候補を作る判断材料。
	 * @return （戻り値）歩行不能な目的地を除外した候補。
	 */
	AiDecisionDiagnostics::Candidates BuildAiCandidates(const AiDecisionDiagnostics::Input& input);
	/** @brief （概要）旧方式の実際の状態と参考用の共通評価を同じ観測から記録する。 */
	struct AiDiagnosticFrame
	{
		AiDecisionDiagnostics::Input input;
		AiDecisionDiagnostics::Candidates candidates;
		AiSituationEvaluator::Result situation; ///< @brief （概要）個性倍率を使わない共通評価。最高点と実際の維持候補を区別して記録する。
		AiUtility::Result legacyScores; ///< @brief （概要）実際の旧AIがこの観測で再採点した点数。共通評価と尺度は異なる。
		bool legacyScoresCurrent = false; ///< @brief （概要）この観測時に旧AIが通常行動を採点した場合のみtrue。
		MatchIntent actualState = MatchIntent::Defend;
		Vector3 actualDestination = Vector3::Zero;
		std::string phase, reason;
		bool synthetic = false; ///< @brief （概要）固定場面の参考入力ならtrue。実試合の行動と混同しないために使う。
	};
	/** @brief （概要）旧判断の記録と参考用の共通評価を作る。記録処理は操作指示を変更しない。
	 * @param input （引数）行動選択の直前に集めた判断材料。
	 * @param phase （引数）AIが処理した分岐の説明。
	 * @param evaluated （引数）この入力から通常行動の採点を行ったか。
	 */
	void CaptureAiDiagnostics(const AiDecisionDiagnostics::Input& input, const char* phase, bool evaluated);
	/** @brief （概要）判断材料・候補・比較用記録を対戦設定へ表示する。 */
	void DrawAiDiagnostics();
#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
    /** @brief （概要）F3で開閉する読み取り専用の敵AI監視パネル。対戦設定の登録・保存から独立する。 */
    void DrawAiMonitor();
    bool m_aiMonitorVisible=false; ///< @brief （概要）このシーンの表示状態。初期OFFで、保存値へ書き込まない。
    bool m_aiMonitorPositioned=false; ///< @brief （概要）左上への初期配置を実行済みか。再表示時の手動配置を保つ。
    std::string m_aiMonitorLastAction; ///< @brief （概要）表示中に最後に観測した実行目的。AIの行動選択には使わない。
    double m_aiMonitorChangedAt=0; ///< @brief （概要）見出し強調の開始実時刻（ImGuiの秒）。戦闘時計と分離する。
    std::deque<std::string> m_aiMonitorChanges; ///< @brief （概要）表示中の直近3件の行動変更。再戦時に破棄する。
#endif
	std::deque<AiDiagnosticFrame> m_aiDiagnosticHistory; ///< @brief （概要）再戦ごとに消す直近64件の判断記録。
	AiDiagnosticFrame m_aiDiagnosticPinned; ///< @brief （概要）ユーザーが比較用に固定した一件。再戦しても保持する。
	AiDiagnosticFrame m_aiDiagnosticViewed; ///< @brief （概要）履歴が流れても値が変わらない閲覧中の記録。
	bool m_aiDiagnosticHasPinned = false;
	int m_aiDiagnosticScenario = 0; ///< @brief （概要）0は実際の記録、1～5は診断専用固定入力。
	int m_aiDiagnosticHistoryIndex = -1; ///< @brief （概要）-1なら最新を追い、非負なら固定した過去記録を表示する。
	void DrawSpacingMatch();
	void DrawPlayerQAimTelegraph();
	void DrawAttackTargetMarkers();
	void DrawAttackTargetMarker(const Vector3& center, const Vector3& extent, uint32_t color, float extraPadding = 0.0f);
	void DrawMatchHUD();
	void DrawMatchOverlay();
    /** @brief （概要）実際の移動・命中に応じた練習の段階と補助AIを更新する。
     * @param dt （引数）一時停止を除く経過秒数。 */
    void UpdateBattlePractice(float dt);
    /** @brief （概要）課題開始時に練習用配置・HP・弾・待ち時間を初期化する。本番設定は書き換えない。 */
    void PrepareBattlePracticeStep();
    /** @brief （概要）課題・移動目標・成功・スキップと再練習を表示する。 */
    void DrawBattlePractice();
    /** @brief （概要）未完了の移動・陣地課題へ、床に沿う金色リングと矢印・文字を表示する。
     * @param label （引数）移動・敵陣への侵入・境界外への帰還に対応する案内文字。 */
    void DrawPracticeMoveGoal(const char* label);
    TutorialPanelLayout m_practicePanelLayout; ///< @brief （概要）課題ごとに説明パネルの配置と切り替え待ちを保持する。
    TutorialPanelLayout::Rect m_practiceGoalBounds; ///< @brief （概要）現在のカメラで投影した案内全体の画面内範囲。原点はビューポート左上。
    bool m_practiceGoalBoundsValid=false;
    std::array<CTexture,3> m_practiceGoalTextures; ///< @brief （概要）移動地点のリング・下向き矢印・文字プレート。課題中に読み込まず初期化時に用意する。
    std::array<Vector3,81> m_practiceGoalGround{}; ///< @brief （概要）8×8分割画像の床上頂点。目標・床変更時だけ高さを取得する。
    Vector3 m_practiceCachedGoal=Vector3::Zero;
    uint64_t m_practiceGroundRevision=~uint64_t(0); ///< @brief （概要）床キャッシュの版。カメラ移動だけなら高さを再取得しない。
    float m_practiceGoalAge=0; ///< @brief （概要）課題開始後の演出秒数。一時停止中は進めない。
    BattlePracticeState m_practice;
    BattlePracticeState::Step m_practicePrepared=BattlePracticeState::Step::Inactive;
    int m_practicePreparedSuccesses=0; ///< @brief （概要）配置済みの成功回数。1回目の成功表示終了後だけ同じ課題を再配置し、成功数は保持する。
    Vector3 m_practiceMoveGoal=Vector3::Zero,m_practiceShotTarget=Vector3::Zero;
    float m_practiceShotTimer=2.f;
    bool m_practiceExit=false,m_practiceRetry=false,m_practiceSuccessPlayed=false;
	/** @brief （概要）操作方式に対応した非操作型の画面下ガイドを描く。 */
	void DrawControlGuide();
	/** @brief （概要）現在の操作方式のガイド配置を調整・保存する。 */
	void DebugControlGuide();
	/** @brief （概要）勝利・敗北の演出設定を個別に調整・保存する。 */
	void DebugBattleEnding();
	/** @brief （概要）秒読み・開戦の配置と強調を調整し、対戦設定へ保存する。 */
	void DebugBattleCountdown();
	/** @brief （概要）成功演出を分類別に調整し、既存の対戦設定JSONへ保存する。 */
	void DebugSpacingSuccess();
	/** @brief （概要）無敵・高速反撃を独立して調整・保存する。 */
	void DebugSpacingBonus();
	std::array<CTexture,3> m_controlGuideTextures; ///< @brief （概要）キー、左右マウス、暗幕の共有画像。
	CTexture m_arenaFrame;
	std::array<CTexture,4> m_overheadStatusTextures; ///< @brief （概要）頭上の金枠・紫資源・通常攻撃・Qの画像。
	/** @brief （概要）両者のHPバー上へ資源と通常攻撃・Qの待ち時間を一列に描く。 */
	void DrawOverheadStatus();
	/** @brief （概要）命中光・吸い込み・空振りの短い反応を画面へ描く。 */
	void DrawCombatFeedback();
    /** @brief （概要）開花の光だけを既存の成長時計・設定で3D描画する。取得時の回復光・HPは変更しない。 */
    void DrawFlowerBloomLight();
	/** @brief （概要）戦闘の成否を変えず、演出の寿命だけを秒単位で進める。
	 * @param seconds （引数）今回の更新で経過した秒数。 */
	void UpdateCombatFeedback(float seconds);
	/** @brief （概要）成立した結果に対応する一時画像を登録する。
	 * @param kind （引数）0は通常命中、1はQ命中、2は資源片、3はQ空振り、4は通常矢防御、5はQ防御。
	 * @param position （引数）演出を開始するワールド座標。
	 * @param direction （引数）弾の進行方向。
	 * @param fromPlayer （引数）攻撃者または資源取得者がプレイヤーならtrue。 */
	void AddCombatFeedback(int kind,const Vector3& position,const Vector3& direction,bool fromPlayer);
	/** @brief （概要）無敵で防いだ接触をダメージ反応と分離して通知する。
	 * @param q （引数）Qならtrue、通常矢ならfalse。
	 * @param position （引数）実際の掃引判定で得た接触位置。
	 * @param direction （引数）接触時の弾の進行方向。反射処理には使わない。 */
	void AddGuardFeedback(bool q,const Vector3& position,const Vector3& direction);
	/** @brief （概要）短時間表示する戦闘演出の開始位置と寿命。 */
	struct FeedbackSprite {
		int kind=0; ///< @brief （概要）命中・資源取得・空振りの演出種別。
		Vector3 position=Vector3::Zero,direction=Vector3::Zero; ///< @brief （概要）開始位置と進行方向。
		bool fromPlayer=false; ///< @brief （概要）資源片が向かう取得者の陣営。
		float age=0,lifetime=0.3f; ///< @brief （概要）経過秒数と表示を終える秒数。
		int variant=0; ///< @brief （概要）資源片の広がりと回転を分ける番号。
	};
	std::array<CTexture,3> m_combatFeedbackTextures; ///< @brief （概要）金白の命中光、氷の命中光、紫の欠片。
	std::vector<FeedbackSprite> m_feedbackSprites; ///< @brief （概要）一時的に表示中の演出。追加数に上限を設ける。
    /** @brief （概要）取得済みの花から取得者へ飛ぶ回復光。花の再成長やHP確定とは独立して保持する。 */
    struct HealingFeedback {
        Vector3 origin=Vector3::Zero; ///< @brief （概要）取得時の花の中心。つぼみに戻っても変化させない。
        bool fromPlayer=false; ///< @brief （概要）光の行き先。falseなら敵へ送る。
        int healed=0; ///< @brief （概要）実際に増えたHP。0なら身体の回復光・回復数字は出さない。
        float age=0; ///< @brief （概要）一時停止を除く実経過秒。0.5秒で到着、0.76秒で消える。
    };
    std::vector<HealingFeedback> m_healingFeedback; ///< @brief （概要）同時に最大8件。再戦・決着時に破棄する。
    /** @brief （概要）HPを変更せず、成立済みの花取得の光だけを登録する。
     * @param origin （引数）取得した花のワールド中心。
     * @param fromPlayer （引数）取得者がプレイヤーならtrue。
     * @param healed （引数）最大HPで制限した実回復量。 */
    void AddHealingFeedback(const Vector3& origin,bool fromPlayer,int healed);
	CombatFeedback::QOutcomes m_qOutcomes; ///< @brief （概要）Qごとの有効な命中結果。接触済みフラグとは別に保持する。
	CombatFeedback::GuardSoundGate m_guardSoundGate; ///< @brief （概要）無敵防御専用の実時間SE制限。成功演出の再生間隔とは別。
	SpacingSuccessFeedback m_spacingSuccess; ///< @brief （概要）間合い成功の実時間時計と連続制限。練習・保存値から独立する。
	std::array<float,2> m_hitFeedback{}; ///< @brief （概要）自分・敵の被弾強調の残り秒数。
	std::array<std::array<float,5>,2> m_resourceFeedback{}; ///< @brief （概要）自分・敵それぞれ、新しく取得した資源の強調時間。
	float m_qUnavailableFeedback=0,m_qMissFeedback=0; ///< @brief （概要）プレイヤーのQ準備中通知と空振り通知の残り秒数。
	CTexture m_attackTargetMarker;
	void DebugSpacingMatch();
	/** @brief （概要）AIごとの適用待ちプリセット。-1は未選択。適用するまで判断には影響しない。 */
	std::array<int, 4> m_resourcePresetSelections{-1, -1, -1, -1};
	GM31::GE::Collision::BoundingCapsule PlayerHitCapsule() const;
	GM31::GE::Collision::BoundingCapsule EnemyHitCapsule(const enemy& target) const;
	bool LoadSpacingSettings();
	bool SaveSpacingSettings() const;

	void DebugDrawOption(); // imgui描画ON/OFF描画切り替え
	void DebugPlayerModelSettings();
	void ApplyArcherModelScale();
	bool LoadPlayerModelSettings();
	bool SavePlayerModelSettings() const;

	// マウスカーソルを取得
	void SetMouseCursor(MouseCursor* cursor) override
	{
		m_mouseCursor = cursor;
	}

private:
    /** @brief （概要）敵と資源のホバー状態を更新する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     * @param deltatime （引数）前回更新からの経過マイクロ秒。
     * @param uiCapturingInput （引数）UIが操作を受け取っているか。
     * @return （戻り値）現在ホバーしている対象。対象がなければnullptr。
     */
    DamageTarget* UpdateBattleHover(uint64_t deltatime, bool uiCapturingInput);
    /** @brief （概要）移動前の追従・画面端カメラ操作を更新する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     * @param deltatime （引数）前回更新からの経過マイクロ秒。
     * @param uiCapturingInput （引数）UIが操作を受け取っているか。
     * @param easyControls （引数）簡単操作が選ばれているか。
     */
    void UpdateBattleCameraInput(uint64_t deltatime, bool uiCapturingInput, bool easyControls);
    /** @brief （概要）通常攻撃・移動・停止・Qの入力とカーソルを処理する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     * @param uiCapturingInput （引数）UIが操作を受け取っているか。
     * @param easyControls （引数）簡単操作が選ばれているか。
     * @param hoveredTarget （引数）この更新で選択判定した対象。
     */
    void ProcessBattleCommands(bool uiCapturingInput, bool easyControls, DamageTarget* hoveredTarget);
    /** @brief （概要）追跡・移動・接地・当たり判定形状・モーションを順に更新する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     * @param deltatime （引数）前回更新からの経過マイクロ秒。
     * @param uiCapturingInput （引数）UIが操作を受け取っているか。
     */
    void UpdateBattleActors(uint64_t deltatime, bool uiCapturingInput);
    /** @brief （概要）モーションが確定した通常攻撃の発射要求を処理する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     * @param deltatime （引数）前回更新からの経過マイクロ秒。
     */
    void UpdateBattleAttackRequests(uint64_t deltatime);
    /** @brief （概要）移動後にホイール・自動追従・シェイクを反映する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     * @param uiCapturingInput （引数）UIが操作を受け取っているか。
     * @param easyControls （引数）簡単操作が選ばれているか。
     */
    void UpdateBattleCameraAfterMovement(bool uiCapturingInput, bool easyControls);
    /** @brief （概要）死亡対象への参照を解除し、終了した弾と障害物を整理する。
     * @details （詳細）元の更新位置から同じ順序で呼び出す。
     */
    void CleanupBattleObjects();

	Camera m_camera;										// 固定カメラ
	CharacterLighting m_characterLighting; ///< @brief （概要）1対1の人物専用の照明資源。補助光と背面光に影用パスは追加しない。
	ShadowMap m_shadowMap; ///< （変数）両キャラクターの影を地面に落とすための深度画像。
	LIGHT m_previousSceneLight{}; ///< （変数）シーン終了時に戻す、変更前の照明。
	bool m_previousSceneLightSaved = false; ///< （変数）変更前の照明を保存したか。
	std::array<std::unique_ptr<Segment>,3> m_segments;		// ローカル軸表示用線分


	CAnimationMeshBlender& m_archerMesh = SharedCharacterAssets::Instance().ArcherMesh(); ///< @brief （概要）探索と対戦で共有する弓使いモデル。
	CAnimationObject m_archerAnimation;
	CAnimationObject m_enemyArcherAnimation;
	SRT m_archerSrt{};
	SRT m_enemyArcherSrt{};
	bool m_archerReady = false;
	const aiAnimation* m_archerIdleAnimation = nullptr;
	const aiAnimation* m_archerRunAnimation = nullptr;
	const aiAnimation* m_archerAttackAnimation = nullptr;
	const aiAnimation* m_archerRecoilAnimation = nullptr;
	const aiAnimation* m_archerQChargeAnimation = nullptr;
	/** @brief （概要）Qのためモーションを止める位置。1.0は素材の最後まで再生する。 */
	float m_archerQChargeEndFraction = 1.0f;
	const aiAnimation* m_archerDeathAnimation = nullptr;
	float m_deathFallLocalYaw = 0.0f; // 死亡モーションの腰の移動方向（モデルのローカルXZ）。
	enum class ArcherAnimationState { None, Idle, Run, Attack, Recoil, QWindup, QRecovery, Death };
	void UpdateDeathAnimation(CAnimationObject& animation, ArcherAnimationState& state, float dt);
	bool UpdateQAnimation(const PokeState& poke, CAnimationObject& animation,
		ArcherAnimationState& state, SRT& transform, float dt);
	/** @brief （概要）陣営ごとの基準時間からQ発射までの実時間を秒で返す。
	 * @param enemy （引数）trueは敵、falseはプレイヤー。発射割合・再生速度は共通値を使う。 */
	float GetQWindupDuration(bool enemy = false) const;
	float GetQRecoveryDuration() const;
	ArcherAnimationState m_archerAnimationState = ArcherAnimationState::None;
	ArcherAnimationState m_enemyArcherAnimationState = ArcherAnimationState::None;
	uint64_t m_archerAttackSequence = 0;
	float m_archerGroundOffset = 0.0f;
	float m_archerModelBaseScale = 1.0f;
	float m_archerModelMinY = 0.0f;
	float m_archerScaleMultiplier = 1.0f;
	unsigned long long m_enemyArcherAttackSequence = 0;
	std::string m_playerModelSettingsStatus;
	void UpdateArcherAnimation(float dt);
	void UpdateEnemyArcherAnimation(float dt);
	void OrderPlayerAttack(DamageTarget* target);
	void UpdateAttackMove();
	void RequestRematch();
	bool TryEndMatch();
	void UpdateMatchEnding(uint64_t deltatime);
	void ResetMatch();
	SRT m_playerStartSrt{};
	/** @brief （概要）再戦時に確定し、試合中に変わらないマップ設定。 */
	ArenaMapSettings m_activeArenaMap;
	SRT m_enemyStartSrt{};

	std::unique_ptr<player>	m_player;						//	プレイヤ
	std::unique_ptr<Rangeindicator> m_rangeIndicator;       // 射程範囲オブジェクト
	std::unique_ptr<MoveIndicator> m_moveIndicator;         // クリック位置オブジェクト

	std::vector<std::unique_ptr<enemy>> m_enemies; // 敵

	std::vector<std::unique_ptr<projectile>> m_projectiles; // プレイヤーが飛ばす攻撃
	/** @brief （概要）通常攻撃の陣営色と飛行軌道を描画する担当。 */
	ProjectileTrailRenderer m_projectileTrailRenderer;
	std::vector<std::unique_ptr<EnemyProjectile>> m_enemyProjectiles; // 敵が飛ばす攻撃

	std::vector < std::unique_ptr<Structure>> m_structures; // 建造物

	std::unique_ptr<HPBar> m_playerHPBar; // プレイヤーのHPバー

	MouseCursor* m_mouseCursor = nullptr; // マウスカーソル


	// ダメージフィードバック
	HitStop m_hitStop;         // ヒットストップ
	CameraShake m_cameraShake; // カメラシェイク
	std::vector<std::unique_ptr<DamageNumber>> m_damageNumbers; // ダメージ数字


	ParticleManager m_particleManager; // パーティクル
	CRenderTarget m_particleRenderTarget; // パーティクル用レンダーターゲット
	CRenderTarget m_blurHorizontalRenderTarget; // ブラー横用
	CRenderTarget m_blurVerticalRenderTarget; // ブラー縦用
	CPostProcess m_postProcess; // パーティクルにブラーを掛けたあとに保存するレンダーターゲット

	CRenderTarget m_sceneRenderTarget; // シーン全体を保存するレンダーターゲット



	bool m_showEnemyAttackRange = true;
	bool m_attackMoveArmed = false;
	bool m_attackMoveActive = false;
	Vector3 m_attackMoveGoal = Vector3::Zero;
	Vector3 m_attackMoveClickPosition = Vector3::Zero; ///< @brief （概要）対象選択の基準となる補正前のクリック地点。
	bool m_pendingMoveAfterCommit = false; ///< @brief （概要）攻撃確定後の発射を待つ移動指示。
	Vector3 m_pendingMoveGoal = Vector3::Zero; ///< @brief （概要）発射後に移動する目的地。

	bool m_hasAttackPath = false; // 攻撃のためにパスを作成したか
	Vector3 m_lastAttackTargetPos; // クリックした敵の位置

	enemy* m_hoverEnemy = nullptr; // マウスが敵と重なってるかを判定

	MapCollision m_floorCollision;
	MapCollision m_wallCollision;
	float m_mapMinX = -295.0f;
	float m_mapMaxX = 295.0f;
	float m_mapMinZ = -210.0f;
	float m_mapMaxZ = 210.0f;

	NavigationGrid m_navigationGrid;
	BattleWallClickCache m_wallClickCache; ///< @brief （概要）共有固定データへの参照と、シーン固有の壁クリック作業領域・処理時間（ms）。
	bool m_useWallClickCache=true; ///< @brief （概要）比較用の一時切替。OFFで最適化前の補正を使用し、保存しない。
	AStar          m_playerAstar;
	AStar          m_enemyAster;
	std::vector<Vector3> m_smoothPath;
	
	Node* m_startNode = nullptr;
	Node* m_goalNode = nullptr;

	bool  m_playerIsRespawn = false; // リスポーンか
	float m_playerRespawnTime = 5.0f; // リスポーン待ち時間
	float m_playerRespawnTimer = 0.0f; // リスポーンタイマー
	Vector3 m_playerRespawnPos = Vector3(-100.0f, 0.0f, 0.0f); // リスポーン地点

	Sound m_sound; // サウンド
	GameMenuUi m_gameMenuUi;
	GameMenuState m_gameMenu; ///< @brief （概要）右側メニューの表示中は対戦更新を停止する。
	bool m_menuPauseApplied=false,m_menuReturnTitle=false; ///< @brief （概要）音声・カーソルへの反映と、描画から予約したタイトル遷移。


	// imgui描画切り替え
	bool m_drawFloorCollision = false; // 床コリジョンマップ
	bool m_drawWallCollision = false;  // 壁コリジョンマップ
	bool m_drawNavigationGrid = false; ///< @brief （概要）歩行不可セルの赤表示。開発用の一時切替で保存しない。
	bool m_drawWalkableGrid = false; ///< @brief （概要）歩行可能セルの緑表示。初期OFFでゲーム画面を隠さない。
	bool m_drawNearbyGridOnly = true; ///< @brief （概要）trueならプレイヤー周辺400ワールド単位のみ表示。falseなら全体表示。
	bool m_drawPlayerNavigationGrid = false; // プレイヤーA*全般
	bool m_drawEnemyNavigationGrid = false;  // 敵A*
	bool m_drawPlayerBS = false;       // プレイヤーの当たり判定
	bool m_drawEnemyBS = false;         // 敵の当たり判定
	bool m_drawMouseHit = false;        // マウスと地面の当たる場所
	bool m_drawEnemyView = false;       // 敵の視界範囲


	bool m_drawHitEnemyAttack = false; // 敵の攻撃がプレイヤーに当たった時

};

REGISTER_CLASS(BattleScene)
