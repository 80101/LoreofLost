#pragma once
#include <memory>
#include <array>
#include <deque>
#include <cstdint>
#include <string>
#include "../system/SceneClassFactory.h"
#include "../system/IScene.h"
#include "../system/C3DShape.h"
#include "../system/Camera.h"
#include "../system/collision.h"
#include "../gameobject/DamageTarget.h"
#include "../gameobject/player.h"
#include "../system/FieldBackdrop.h"
#include "../system/ArenaSkirt.h"
#include "../gameobject/wall.h"
#include "../gameobject/enemy.h"
#include "../gameobject/projectile.h"
#include "../gameobject/rangeindicator.h"
#include "../gameobject/MoveIndicator.h"
#include "../gameobject/Structure.h"
#include "../gameobject/BossEnemy.h"
#include "../gameobject/EnemyProjectile.h"
#include "../gameobject/BossProjectile.h"
#include "../gameobject/HPBar.h"
#include "../gameobject/MouseCursor.h"
#include "../gameobject/HitStop.h"
#include "../gameobject/CameraShake.h"
#include "../gameobject/DamageNumber.h"
#include "../gameobject/ParticleManager.h"
#include "../system/MapCollision.h"
#include "../system/NavigationGrid.h"
#include "../system/AStar.h"
#include "../system/Sound.h"
#include "../system/GameMenuUi.h"
#include "../system/BattlePracticeState.h"
#include "../system/AiStateMachine.h"
#include "../system/ArenaMapSettings.h"
#include "../system/AiUtility.h"
#include "../system/AiDecisionDiagnostics.h"
#include "../system/AiSituationEvaluator.h"
#include "../system/AiPersonalitySelector.h"
#include "../system/ProjectileTrailRenderer.h"
#include "../system/CombatFeedback.h"
#include "../system/BattleEndingTimeline.h"
#include "../system/BattleCountdownTimeline.h"
#include "../system/UiSoftTexture.h"
#include "../system/ShadowMap.h"
#include "../system/CAnimationData.h"
#include "../system/CAnimationMeshBlender.h"
#include "../system/CAnimationObject.h"
#include "../system/SharedCharacterAssets.h"
#include "../system/CTexture.h"
#include "../system/CVertexBuffer.h"
#include "../system/CIndexBuffer.h"
#include "../system/CMaterial.h"
#include "../system/CStaticMesh.h"
#include "../system/CStaticMeshRenderer.h"
#include "../system/transform.h"
#include "../system/CRenderTarget.h"
#include "../system/CPostProcess.h"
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

	void MovePlayerWithPath(const Vector3& goal); // A*経路探索でプレイヤー移動
	std::vector<Vector3> SmoothPath(const std::vector<Vector3>& path, const float& radius); // 移動経路をスムーズに
	void MoveEnemyWithPath(enemy* e); // A*経路探索でエネミー移動

	Vector3 ResolveMoveGoal(const Vector3& clickPos); // ゴールノードが壁の中にある時


	enum OverlayLineId
	{
		WelcomeTitle, WelcomeHint, WelcomeRule, WelcomeControls, StartButton,
		ResultTitle, VictoryText, DefeatText, ScoreValue, ScoreCaption,
		HpValue, ResourceValue, RematchButton, OverlayLineCount
	};
	struct OverlayLine
	{
		std::string text;
		std::array<float, 4> color;
	};
	struct AttackPhaseRatio
	{
		float prepare = 0.30f;
		float commit = 0.20f;
		float recovery = 0.50f;
	};
	struct SpacingMatchSettings
	{
		float seVolume=1.0f; ///< @brief （概要）1対1専用のSE全体音量。各音の個別音量に掛け、タイトルのSEには影響しない。
		BattleCountdownAppearance countdown; ///< @brief （概要）秒読み・開戦の独立配置と数字・光の強調設定。
		std::array<BattleEndingSettings,2> battleEnding{BattleEndingSettings::Defaults(true),BattleEndingSettings::Defaults(false)}; ///< @brief （概要）勝利・敗北それぞれのぼかし・拡大率・時間。
		/** @brief （概要）操作ガイドの各項目を独立配置する設定。 */
		struct ControlGuidePart
		{
			bool visible=true; ///< @brief （概要）アイコンと説明文を表示するか。
			Vector2 offset=Vector2::Zero; ///< @brief （概要）標準配置から右・下へずらす基準ピクセル数。
			float scale=1; ///< @brief （概要）この項目のアイコンと文字へ掛ける倍率。
			Vector2 iconOffset=Vector2::Zero; ///< @brief （概要）項目基準からアイコンだけを右・下へ移動する補正。
			float iconScale=1; ///< @brief （概要）文字に影響しないアイコン専用の追加倍率。キー名にも適用する。
			Vector2 textOffset=Vector2::Zero; ///< @brief （概要）標準の説明文位置から文字だけを右・下へ移動する補正。
			float textScale=1; ///< @brief （概要）アイコンに影響しない説明文専用の追加倍率。
			float plusScale=1; ///< @brief （概要）通常操作の攻撃移動にある＋記号だけへ掛ける追加倍率。
			Vector2 aKeyOffset=Vector2::Zero; ///< @brief （概要）通常操作の攻撃移動でAキー枠とキー名だけを右・下へ移動する補正。
			Vector2 plusOffset=Vector2::Zero; ///< @brief （概要）通常操作の攻撃移動で＋記号だけを右・下へ移動する補正。
			Vector2 leftMouseOffset=Vector2::Zero; ///< @brief （概要）通常操作の攻撃移動で左クリックアイコンだけを右・下へ移動する補正。
		};
		/** @brief （概要）画面下中央を基準にした操作方式別のガイド配置。 */
		struct ControlGuideLayout
		{
			bool visible=true; ///< @brief （概要）操作ガイド全体の表示切り替え。
			Vector2 offset=Vector2::Zero; ///< @brief （概要）画面下中央から右・下へ移動する補正。
			float scale=1; ///< @brief （概要）ガイド全体に掛ける倍率。
			bool backgroundVisible=true; ///< @brief （概要）文字の読みやすさを支える暗幕の表示切り替え。
			Vector2 backgroundOffset=Vector2::Zero; ///< @brief （概要）各項目から独立した暗幕位置。
			Vector2 backgroundSize{1,1}; ///< @brief （概要）暗幕の横幅・縦幅に掛ける倍率。
			std::array<ControlGuidePart,4> parts{}; ///< @brief （概要）移動、攻撃移動、Q、停止の順の個別配置。
		};
		std::array<ControlGuideLayout,2> controlGuides{}; ///< @brief （概要）簡単操作と通常操作の配置を別々に保存する。
		/** @brief （概要）頭上の各表示を独立して配置する設定。位置は元の配置からの画面ピクセル差。 */
		struct OverheadPart
		{
			bool visible=true; ///< @brief （概要）この表示を描画するか。
			Vector2 offset=Vector2::Zero; ///< @brief （概要）右・下方向への位置補正。単位はピクセル。
			float scale=1; ///< @brief （概要）元の表示寸法に掛ける倍率。
			Vector2 frameSize=Vector2(1,1); ///< @brief （概要）背景金枠専用の横幅・縦幅倍率。全体倍率へ追加で掛ける。
		};
		std::array<std::array<OverheadPart,4>,2> overhead{}; ///< @brief （概要）自分・敵それぞれの資源、通常攻撃、Q、背景金枠の設定。
		/** @brief （概要）HPバーに追従する共通基準と、調整用の表示設定。 */
		struct OverheadLayout
		{
			Vector2 offset=Vector2::Zero; ///< @brief （概要）頭上UI全体を右・下へ移動するピクセル補正。
			bool showOrigin=false; ///< @brief （概要）全体の配置基準を十字で表示するか。
			bool showBounds=false; ///< @brief （概要）各画像の描画範囲を表示するか。
		};
		std::array<OverheadLayout,2> overheadLayout{}; ///< @brief （概要）プレイヤー・敵で独立した全体設定。
		/** @brief （概要）1対1専用の最小ズーム倍率。注視点を変えずに、近づける距離を制限する。
		 * @details （詳細）旧設定に項目がなければ従来の下限0.5を使う。フィールドの安全下限とは独立して保存する。 */
		float minimumCameraZoom = 0.5f;
		/** @brief （概要）頭上HPバーの外枠に対するゲージ位置。Xは画面の右、Yは上方向。
		 * @details （詳細）自分と敵を別々に調整し、画面下の操作ガイドの位置には影響しない。 */
		Vector2 playerGaugeOffset{-0.25f, 3.3f};
		Vector2 enemyGaugeOffset{-0.3f, 2.5f}; ///< @brief （概要）敵の頭上ゲージに使う平面内オフセット。
		Vector2 playerGaugeScale{0.9f, 0.38f}; ///< @brief （概要）自分の内側ゲージの横幅・縦幅倍率。外枠を基準にする。
		Vector2 enemyGaugeScale{0.9f, 0.38f}; ///< @brief （概要）敵の内側ゲージの横幅・縦幅倍率。
		/** @brief （概要）対戦専用の森・影・霧の初期値。フィールド側とは独立して保存する。 */
		FieldBackdrop::Settings arenaBackdrop{true, true, true, 1.10f, 0.55f, 0.38f, 0.85f};
		float arenaSlopeHeight = 40.0f; ///< @brief （概要）床と森の高低差。
		float arenaSlopeWidth = 210.0f; ///< @brief （概要）床の外側へ広がる斜面の基準幅。
		std::array<OverlayLine, OverlayLineCount> overlay = {{
			{reinterpret_cast<const char*>(u8"アリーナへようこそ"), {235/255.f,207/255.f,143/255.f,1}},
			{reinterpret_cast<const char*>(u8"間合いを制し、攻撃を誘って反撃しよう"), {228/255.f,227/255.f,208/255.f,1}},
			{reinterpret_cast<const char*>(u8"相手のHPを0にするか、資源5個で勝利"), {198/255.f,207/255.f,196/255.f,1}},
			{reinterpret_cast<const char*>(u8"右クリック: 移動・通常攻撃    Q長押し: 移動・狙い / 離す: 発射動作"), {208/255.f,199/255.f,172/255.f,1}},
			{reinterpret_cast<const char*>(u8"対戦開始 (Enter)"), {1,1,1,1}},
			{reinterpret_cast<const char*>(u8"対戦結果"), {235/255.f,207/255.f,143/255.f,1}},
			{reinterpret_cast<const char*>(u8"勝利"), {151/255.f,221/255.f,174/255.f,1}},
			{reinterpret_cast<const char*>(u8"敗北"), {231/255.f,134/255.f,119/255.f,1}},
			{"{you}  -  {ai}", {247/255.f,235/255.f,202/255.f,1}},
			{reinterpret_cast<const char*>(u8"与ダメージ  自分  -  AI"), {197/255.f,206/255.f,195/255.f,1}},
			{"HP  {playerHP} / {maxHP}    |    {enemyHP} / {maxHP}", {225/255.f,220/255.f,195/255.f,1}},
			{reinterpret_cast<const char*>(u8"資源  {you}  -  {ai}"), {225/255.f,220/255.f,195/255.f,1}},
			{reinterpret_cast<const char*>(u8"再戦する (R)"), {1,1,1,1}}
		}};
		/** @brief （概要）従来の画面端警告の幅倍率。旧HUDの保存値を引き継ぐ。 */
		float hudScale = 0.75f;
		/** @brief （概要）廃止済み左右パネルの旧保存値。互換性のため保持し、描画には使用しない。 */
		float hudPlayerOffsetX = 0.0f;
		float hudPlayerOffsetY = 0.0f;
		float hudEnemyOffsetX = 0.0f;
		float hudEnemyOffsetY = 0.0f;
		/** @brief （概要）廃止済みQアイコンの旧倍率。保存互換用で描画には使用しない。 */
		float qHudScale = 1.0f;
		/** @brief （概要）廃止済みQアイコンの旧位置。保存互換用で描画には使用しない。 */
		float qHudOffsetX = 0.0f, qHudOffsetY = 0.0f;
		/** @brief （概要）キャラクターの姿勢から作る地面の影を表示するか。 */
		bool showDepthShadow = true;
		/** @brief （概要）地面に落ちるデプスシャドウの濃さ。0は透明、1は最も濃い。 */
		float depthShadowOpacity = 0.48f;
		/** @brief （概要）デプスシャドウ用モデルの足元を基準にした大きさの倍率。 */
		float depthShadowScale = 1.0f;
		/** @brief （概要）足元の簡易影を表示するか。 */
		bool showFootShadow = true;
		/** @brief （概要）足元の簡易影の濃さ。0は透明、1は最も濃い。 */
		float footShadowOpacity = 0.22f;
		/** @brief （概要）足元の簡易影の半径。 */
		float footShadowRadius = 15.0f;
		/** @brief （概要）光が進む水平方向。0度はZ軸の正方向。 */
		float shadowLightAzimuth = 32.005f;
		/** @brief （概要）地面から見た光の高さの角度。90度に近いほど真上から照らす。 */
		float shadowLightElevation = 46.67f;
		int hp = 500;
		float playerMoveSpeed = 245.0f;
		float enemyMoveSpeed = 245.0f;
		float autoProjectileSpeed = 850.0f;
		/** @brief （概要）両者の通常攻撃の矢モデルに掛ける大きさの倍率。 */
		float autoArrowModelScale = 1.0f;
		/** @brief （概要）両者の通常攻撃の矢が持つ当たり判定の半径。 */
		float autoProjectileHitRadius = 5.0f;
		/** @brief （概要）通常攻撃の矢を囲む光の広がり倍率。 */
		float autoArrowGlowScale = 1.0f;
		/** @brief （概要）通常攻撃の矢を囲む光の強さ倍率。 */
		float autoArrowGlowIntensity = 1.0f;
		/** @brief （概要）静止した通常攻撃の矢プレビューを表示するかどうか。 */
		bool showAutoArrowPreview = false;
		/** @brief （概要）自分の通常攻撃の生成位置。キャラクターの向きに対する左右・高さ・前後。 */
		Vector3 playerAutoSpawnOffset = Vector3::Zero;
		/** @brief （概要）敵の通常攻撃と資源攻撃の生成位置。 */
		Vector3 enemyAutoSpawnOffset = Vector3(0.0f, 35.0f, 0.0f);
		/** @brief （概要）自分のQの生成位置。狙い方向を基準に回転する。 */
		Vector3 playerQSpawnOffset = Vector3(0.0f, 35.0f, 0.0f);
		/** @brief （概要）敵のQの生成位置。狙い方向を基準に回転する。 */
		Vector3 enemyQSpawnOffset = Vector3(0.0f, 35.0f, 0.0f);
		float playerAutoAimHeight = 35.0f;
		float enemyAutoAimHeight = 35.0f;
		float attackRange = 185.0f;
		float playerRangeOpacity = 0.75f; ///< @brief （概要）プレイヤー射程の輪郭画像の濃さ。
		float enemyRangeOpacity = 0.45f; ///< @brief （概要）敵射程の輪郭画像の濃さ。
		float rangeFillOpacity = 0.16f; ///< @brief （概要）攻撃指示直後の射程内の塗りの最大濃さ。
		float rangeFillSeconds = 0.4f; ///< @brief （概要）攻撃指示時の塗りが消えるまでの秒数。
		float enemyRangeHighlight = 1.0f; ///< @brief （概要）敵射程内にいる時の輪郭の追加強調倍率。
		/** @brief （概要）射程の位置と半径を保ち、輪郭画像だけを回転する設定。 */
		struct RangeRotation
		{
			bool enabled=true; ///< @brief （概要）輪郭画像を回転させるか。
			bool clockwise=true; ///< @brief （概要）真上から見て時計回りに回すか。
			float seconds=25.0f; ///< @brief （概要）1周にかかる秒数。小さいほど速く回転する。
		};
		std::array<RangeRotation,2> rangeRotation{{{true,true,25.0f},{true,true,35.0f}}}; ///< @brief （概要）プレイヤー・敵で独立した輪郭の回転設定。
		float playerHitRadiusScale = 1.0f;
		float enemyHitRadiusScale = 1.0f;
		float playerHitAxisLength = 20.0f;
		float enemyHitAxisLength = 20.0f;
		float playerHitOffsetY = 0.0f;
		float enemyHitOffsetY = 0.0f;
		float attackCycle = 0.60f;
		float enemyAttackCycle = 1.05f;
		float enemyTerritoryAttackCycle = 1.45f;
		AttackPhaseRatio playerAttackPhases;
		AttackPhaseRatio enemyAttackPhases;
		float aiReaction = 0.2f;
		float aiCommitment = 0.45f;
		int aiStyle = 0; // 0: 標準、1: キル優先、2: 資源優先、3: 改良型。
		bool aiBehaviorEnabled=true; ///< @brief （概要）六項目の個性判断を使うか。旧AIは比較用に保持する。
		int aiBehaviorType=0; ///< @brief （概要）調整対象の個性。追撃型・資源型・迎撃型。
		std::array<AiUtility::Behavior,3> aiBehaviors{{AiUtility::BehaviorPreset(0),AiUtility::BehaviorPreset(1),AiUtility::BehaviorPreset(2)}}; ///< @brief （概要）個性ごとに独立して保存する六倍率。
		int aiController = 0; ///< @brief （概要）保存互換用。実際の行動は4種類の旧判断方式で行う。
		int aiPersonality = 0; ///< @brief （概要）共通評価に追加する個性。0は初期、1は攻撃優先、2は資源優先。
		float aiPersonalityTolerance = AiPersonalitySelector::kDefaultTolerance; ///< @brief （概要）全個性共通の許容点差。個性で共通評価を大きく逆転させない。
		std::array<AiPersonalitySelector::Profile, 3> aiPersonalityProfiles = AiPersonalitySelector::Defaults(); ///< @brief （概要）個性別に保存する比較基準の優先順位。
		/** @brief （概要）AIタイプごとに保存するUtility AIの行動倍率。 */
		std::array<AiUtility::Weights, 4> aiUtilityWeights = {{
			{ 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f },
			{ 1.30f, 0.85f, 0.90f, 0.90f, 1.10f, 1.00f },
			{ 0.85f, 1.40f, 1.05f, 1.15f, 0.65f, 1.00f },
			{ 1.20f, 1.10f, 0.80f, 0.95f, 1.05f, 1.15f }
		}};
		/** @brief （概要）各AIへ適用済みの資源判断プリセット。-1は手動調整したカスタム設定。 */
		std::array<int, 4> aiResourcePresets{0, 0, 0, 0};
		float aiRetreatDistance = 120.0f;
		float aiDodgeDistance = 95.0f;
		float resourceInterval = 3.5f;
		float resourceModelScale = 0.55f;
		float resourceModelOffsetY = 0.0f;
		float resourceRiseDistance = 50.0f;
		float resourcePreviewSeconds = 1.0f;
		float resourcePreviewScale = 0.3f;
		float resourceAppearSeconds = 0.6f;
		float qWindup = 0.5f;
		float qAnimationSpeed = 1.0f;
		float qReleaseTiming = 1.0f;
		float qRecovery = 0.9f;
		float qRecoilAnimationSpeed = 1.0f;
		float qTransitionSeconds = 0.16f;
		float attackTransitionSeconds = 0.16f;
		float attackEntryTransitionSeconds = 0.12f;
		float qEntryTransitionSeconds = 0.12f;
		float locomotionTransitionSeconds = 0.16f;
		float qCooldown = 4.0f;
		float qRange = 300.0f;
		float qProjectileSpeed = 700.0f;
		/** @brief （概要）プレイヤーと敵のQに使う矢モデルの大きさ倍率。 */
		float qArrowModelScale = 1.0f;
		/** @brief （概要）静止したQの矢プレビューを表示するかどうか。 */
		bool showQArrowPreview = false;
		float qWidth = 12.0f;
		/** @brief （概要）Q判定カプセル表示の半径に掛ける倍率。 */
		float qHitboxDisplayRadiusScale = 1.0f;
		/** @brief （概要）Q判定カプセル表示の軸長に掛ける倍率。 */
		float qHitboxDisplayLengthScale = 1.0f;
		/** @brief （概要）Q判定カプセル表示へ加える左右方向の角度。 */
		float qHitboxDisplayYawDegrees = 0.0f;
		/** @brief （概要）Q判定カプセル表示へ加える上下方向の角度。 */
		float qHitboxDisplayPitchDegrees = 0.0f;
		int qDamage = 100;
		bool showQTelegraph = true;
		float qAimOpacity=0.78f; ///< @brief （概要）Qの方向表示本体の不透明度。0で透明、1で最大。
		float qAimFlowSpeed=1.0f; ///< @brief （概要）照準内の光の速度倍率。1で1.8秒周期、0で停止する。
		float qAimFlowOpacity=0.22f; ///< @brief （概要）照準内を流れる光の最大不透明度。
		bool showQProjectile = true;
		/** @brief （概要）飛行中Qの移動区間当たり判定を表示するかどうか。 */
		bool showQHitbox = false;
		/** @brief （概要）通常攻撃の矢の当たり判定を表示するかどうか。 */
		bool showAutoProjectileHitbox = false;
		bool showAutoAttackTelegraph = true;
		bool showResourceAttackTelegraph = true;
		bool showAttackTargetMarker = true;
		bool showEnemyAttackTargetMarker = true;
		bool territoryPenaltyEnabled = true;
	bool showTerritoryRing = true;
	bool showTerritoryEdgeWarning = true;
	std::array<float, 4> territoryWarningColor{1.0f, 0.58f, 0.12f, 1.0f};
	/** @brief （概要）画面端に表示する敵陣警告の色。 */
	std::array<float, 4> territoryEdgeColor{1.0f, 0.08f, 0.05f, 1.0f};
	float territoryRingOpacity = 0.8f;
	float territoryEdgeOpacity = 0.18f;
		float territoryGraceSeconds = 3.0f;
		float aiTerritorySafetySeconds = 0.3f;
        float aiDodgeTerritoryPenalty = 200.0f;
        float aiDodgeAttackPenalty = 100.0f;
		float territoryDamageInterval = 1.0f;
		int territoryDamage = 100;
		float territoryBoundaryX = 0.0f;
		/** @brief （概要）次の試合で使用するマップの種類と境界。 */
		ArenaMapSettings arenaMap;
	};
	struct PokeState
	{
		bool aiming = false; // プレイヤーのQ長押し中。移動でき、モーションと攻撃硬直は始めない。
		bool windingUp = false;
		bool windupFresh = false;
		float windupTimer = 0.0f;
		float windupDuration = 0.0f;
		float releaseTiming = 1.0f;
		float recoveryTimer = 0.0f;
		float recoveryDuration = 0.0f;
		float cooldownTimer = 0.0f;
		/** @brief （概要）Q開始時に確定した待ち時間。表示中の設定変更でも割合を保つ。 */
		float cooldownDuration = 0.0f;
		float releaseOffset = 0.0f;
		float activeRecovery = 0.0f;
		Vector3 start;
		Vector3 direction;
		int castId = 0;
	};
	struct PokeShot
	{
		Vector3 position;
		/** @brief （概要）このフレームでQが移動した区間の始点。 */
		Vector3 previousPosition;
		Vector3 direction;
		float remaining = 0.0f;
		bool fromPlayer = false;
        float speed = 0.0f;
        float radius = 0.0f;
        int damage = 1;
        float frameBegin = 0.0f;
        double launchedAt = 0.0;
        uint64_t order = 0;
        bool hitCharacter = false; ///< @brief （概要）このQが相手キャラクターに命中済みならtrue。
        int hitResourceGeneration = -1; ///< @brief （概要）命中済みの資源の識別番号。同じ資源への重複命中を防ぐ。
    };
	using MatchIntent = AiStateMachine::State;
	// AIが「見た」情報。履歴を残し、aiReactionで指定した遅延を反映して行動を決める。
	struct AIObservation
	{
		float time = 0.0f;
		Vector3 playerPosition;
		float playerAttackCooldown = 0.0f;
		bool playerAttackWindup = false;
		Vector3 pokeDirection;
		float pokeWindup = 0.0f;
		float pokeRecovery = 0.0f;
		int pokeId = 0;
		Vector3 resourcePosition;
		bool resourceActive = false;
		float resourceTimer = 0.0f;
		int resourceGeneration = 0;
		bool playerTargetsResource = false; ///< @brief （概要）AIが観測した時点でプレイヤーが資源を攻撃対象にしている。
		float pokeCooldown = 0.0f; ///< @brief （概要）診断表示用に履歴へ保存する相手のQ再使用待ち時間。
	};
	// All impacts share one timeline, independent of their container/update order.
    struct CombatEvent
    {
        double time = 0.0;
        double launchedAt = 0.0;
        uint64_t order = 0;
        bool fromPlayer = false;
        bool resource = false;
        int generation = 0;
        int damage = 1;
        Vector3 direction = Vector3::Zero;
        bool territory = false;
        bool q = false; ///< @brief （概要）Qの命中結果か。通常矢と陣地ダメージはfalse。
        Vector3 contactPosition=Vector3::Zero; ///< @brief （概要）接触時刻のワールド座標。命中光を出す位置。
    };
    struct TerritoryClock
    {
        double nextDamage = -1.0;
        double interval = 1.0;
        int damage = 1;
    };
    std::vector<CombatEvent> m_combatEvents;
    TerritoryClock m_playerTerritoryClock, m_enemyTerritoryClock;
    double m_combatTime = 0.0;
    uint64_t m_combatOrder = 0;
    int m_matchWinner = 0; // 0: playing, 1: player, 2: AI
    int m_playerDamageDealt = 0, m_enemyDamageDealt = 0;
    float m_combatStep = 0.0f;
    Vector3 m_playerFrameStart, m_enemyFrameStart;
    void ResolveCombatFrame(float dt);
    void QueueTerritoryEvents(float dt, BossEnemy* boss);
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
    BattlePracticeState m_practice;
    BattlePracticeState::Step m_practicePrepared=BattlePracticeState::Step::Inactive;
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
	std::array<CTexture,3> m_controlGuideTextures; ///< @brief （概要）キー、左右マウス、暗幕の共有画像。
	CTexture m_arenaFrame;
	std::array<CTexture,4> m_overheadStatusTextures; ///< @brief （概要）頭上の金枠・紫資源・通常攻撃・Qの画像。
	/** @brief （概要）両者のHPバー上へ資源と通常攻撃・Qの待ち時間を一列に描く。 */
	void DrawOverheadStatus();
	/** @brief （概要）命中光・吸い込み・空振りの短い反応を画面へ描く。 */
	void DrawCombatFeedback();
	/** @brief （概要）戦闘の成否を変えず、演出の寿命だけを秒単位で進める。
	 * @param seconds （引数）今回の更新で経過した秒数。 */
	void UpdateCombatFeedback(float seconds);
	/** @brief （概要）成立した結果に対応する一時画像を登録する。
	 * @param kind （引数）0は通常命中、1はQ命中、2は資源片、3はQ空振り。
	 * @param position （引数）演出を開始するワールド座標。
	 * @param direction （引数）弾の進行方向。
	 * @param fromPlayer （引数）攻撃者または資源取得者がプレイヤーならtrue。 */
	void AddCombatFeedback(int kind,const Vector3& position,const Vector3& direction,bool fromPlayer);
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
	CombatFeedback::QOutcomes m_qOutcomes; ///< @brief （概要）Qごとの有効な命中結果。接触済みフラグとは別に保持する。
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
	Camera m_camera;										// 固定カメラ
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
	float GetQWindupDuration() const;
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
	bool m_drawNavigationGrid = false;  // 地形グリッド
	bool m_drawPlayerNavigationGrid = false; // プレイヤーA*全般
	bool m_drawEnemyNavigationGrid = false;  // 敵A*
	bool m_drawPlayerBS = false;       // プレイヤーの当たり判定
	bool m_drawEnemyBS = false;         // 敵の当たり判定
	bool m_drawMouseHit = false;        // マウスと地面の当たる場所
	bool m_drawEnemyView = false;       // 敵の視界範囲


	bool m_drawHitEnemyAttack = false; // 敵の攻撃がプレイヤーに当たった時

};

REGISTER_CLASS(BattleScene)
