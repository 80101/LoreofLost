/** @file
 * @brief （概要）対戦の能力値・AI・表示・音の設定型と欠損時の既定値。進行中の状態は保持しない。
 */
#pragma once
#include "../system/rendering/CharacterLighting.h"
#include "../gameplay/environment/HealingFlowerRules.h"
#include <array>
#include <string>
#include "../system/core/CommonTypes.h"
#include "../gameplay/environment/FieldBackdrop.h"
#include "ArenaMapSettings.h"
#include "../gameplay/ai/AiUtility.h"
#include "../gameplay/ai/evaluation/AiPersonalitySelector.h"
#include "../gameplay/battle/BattleCountdownTimeline.h"
#include "../gameplay/battle/BattleEndingTimeline.h"
#include "../gameplay/battle/SpacingSuccessFeedback.h"
#include "../gameplay/battle/SpacingSuccessBonus.h"
/** @brief （概要）対戦設定の型と既定値。シーンの実行状態は保持しない。
 * @details （詳細）保存データで不足する項目は、ここで定義する既定値から補う。 */
namespace BattleConfiguration {
	enum OverlayLineId
	{
		WelcomeTitle, WelcomeHint, WelcomeRule, WelcomeControls, StartButton,
		ResultTitle, VictoryText, DefeatText, ScoreValue, ScoreCaption,
		HpValue, ResourceValue, RematchButton, OverlayLineCount
	};
    /** @brief （概要）設定画面から編集する表示文章と、0～1のRGBA色。実行中の寿命や所有先は持たない。 */
	struct OverlayLine
	{
		std::string text;
		std::array<float, 4> color;
	};
    /** @brief （概要）通常攻撃の準備・確定・後隙へ周期を割り当てる無次元の割合。攻撃側の設定関数で合計を正規化する。 */
	struct AttackPhaseRatio
	{
		float prepare = 0.30f; ///< @brief （概要）射程離脱や移動指示で中止できる準備段階への配分。
		float commit = 0.20f; ///< @brief （概要）標的と発射を確定し、移動指示を保留する段階への配分。
		float recovery = 0.50f; ///< @brief （概要）発射後の後隙への配分。高速反撃でもこの段階と周期は維持する。
	};
	/** @details （詳細）ここで宣言する数値はゲーム調整の既定値。
	 * 距離はワールド単位、時間は各メンバー記載の秒、colorはRGBAの0～1、Offset/Scaleは該当UIの基準位置・寸法に対する補正。
	 * 実行中の時計や計測値ではなく、保存キーがない時にも使う。
	 * 根拠が未記録の見た目・バランス値は従来値を維持する。
	 */
	struct SpacingMatchSettings
	{
		float seVolume=1.0f; ///< @brief （概要）1対1専用のSE全体音量。各音の個別音量に掛け、タイトルのSEには影響しない。
		SpacingSuccessSettings spacingSuccess; ///< @brief （概要）成功演出の個別ON/OFF・表示・音・実時間制限。練習には適用しない。
		SpacingSuccessBonusSettings spacingBonus; ///< @brief （概要）無敵と次の通常攻撃高速化。成功演出のON/OFFとは独立する。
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
        CharacterLighting::Settings characterLighting; ///< @brief （概要）両キャラクター共通の三点照明。地形・影・他シーンの照明は変更しない。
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
        float flowerInitialSeconds=8.f; ///< @brief （概要）開戦から最初の満開までの秒数。旧保存データでは従来の8秒を維持する。
        float flowerRegrowSeconds=18.f; ///< @brief （概要）回復花の取得から次の満開までの秒数。両陣営に共通。
        HealingFlowerRules::BloomAppearance flowerBloom; ///< @brief （概要）開花の光の調整値。成長途中の時計は保存しない。
		float resourceModelScale = 0.55f;
		float resourceModelOffsetY = 0.0f;
		float resourceRiseDistance = 50.0f;
		float resourcePreviewSeconds = 1.0f;
		float resourcePreviewScale = 0.3f;
		float resourceAppearSeconds = 0.6f;
		float qWindup = 0.5f; ///< @brief （概要）プレイヤーのQ基準ため時間（秒）。旧保存キーqWindupを引き継ぐ。
		float enemyQWindup = 0.5f; ///< @brief （概要）敵のQ基準ため時間（秒）。発射割合と再生速度は両者共通。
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
}
