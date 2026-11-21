/** @file
 * @brief （概要）AIの行動候補に対する効用評価と個性倍率。
 */
#pragma once

#include <array>
#include <cstddef>
#include "AiStateMachine.h"

/**
 * @brief （概要）通常時のAI行動を点数で比較する。
 * @details （詳細）緊急のQ回避と陣地からの帰還はAiStateMachineが優先する。
 * このクラスは通常時の攻撃、資源取得、防衛、撤退、Qの魅力を比較する。
 */
class AiUtility
{
public:
	/** @brief （概要）行動の目的を調整する六項目。旧行動倍率とは重ね掛けしない。 */
	struct Behavior
	{
		float engage=1.0f; ///< @brief （概要）自分から接近して攻撃機会を作る倍率。
		float pursue=1.0f; ///< @brief （概要）下がる相手への追撃を続ける倍率。
		float resource=1.0f; ///< @brief （概要）通常攻撃・Qを問わず資源取得と取得位置を重視する倍率。
		float intercept=1.0f; ///< @brief （概要）射程境界で迎撃する位置取りの倍率。
		float safety=1.0f; ///< @brief （概要）撤退と反撃リスクを重視する倍率。
		float qUse=1.0f; ///< @brief （概要）Q消費への抵抗を下げる倍率。実行できないQは許可しない。
	};
	/** @brief （概要）追撃型・資源型・迎撃型の調整開始値を返す。
	 * @param index （引数）0は追撃型、1は資源型、2は迎撃型。
	 * @return （戻り値）選択した六項目の初期倍率。 */
	static Behavior BehaviorPreset(int index);
	/** @brief （概要）比較する通常行動の数。 */
	static constexpr std::size_t ActionCount = 6;
	/** @brief （概要）Qの狙い方。両取りは一本の進路上で資源と相手の両方に当たる候補。 */
	enum class PokeAim { Player, Resource, Both };
	/** @brief （概要）資源の取得手段を比較する係数。
	 *  @details （詳細）各AIタイプが別々に保持する。既定値では従来の採点結果になる。
	 */
	struct ResourceDecision
	{
		float autoWeight = 1.0f; ///< @brief （概要）通常攻撃による資源取得点に掛ける倍率。
		float qWeight = 1.0f; ///< @brief （概要）Qによる資源取得点に掛ける倍率。
		float bothBonusWeight = 1.0f; ///< @brief （概要）両取りで追加する相手への攻撃価値の倍率。
		float speedBonus = 0.30f; ///< @brief （概要）Qが通常攻撃より早く届く時の最大加点。
		float riskWeight = 1.0f; ///< @brief （概要）Q中に反撃される危険による減点倍率。相手狙いQにも適用する。
		float conservePenalty = 0.35f; ///< @brief （概要）通常攻撃が安全でQ以上に早い時、Q取得を控える減点。
		float matchPointWeight = 1.0f; ///< @brief （概要）資源があと一個で勝利する時の取得加点の倍率。
	};

	/**
	 * @brief （概要）五つの通常行動に掛ける倍率。
	 * @details （詳細）1.0が基準。値を大きくすると、その行動の評価点が上がる。
	 * AIタイプごとに別の値を保存し、判断時に選択中のものを渡す。
	 */
	struct Weights
	{
		float attack = 1.0f; ///< @brief （概要）通常攻撃の倍率。
		float resource = 1.0f; ///< @brief （概要）資源取得の倍率。
		float defend = 1.0f; ///< @brief （概要）防衛の倍率。
		float retreat = 1.0f; ///< @brief （概要）撤退の倍率。
		float poke = 1.0f; ///< @brief （概要）Q牽制の倍率。
		float contestResource = 1.0f; ///< @brief （概要）資源の近くで待って取得を妨害する倍率。
		ResourceDecision resourceDecision; ///< @brief （概要）このAI専用の通常攻撃・Q・両取りの比較係数。
	};

	/**
	 * @brief （概要）行動の点数計算に使う試合状況。
	 * @details （詳細）距離はXZ平面のゲーム内単位、待ち時間は秒単位。
	 * WallSceneが観測遅延を反映した情報をここへ渡す。
	 */
	struct Context
	{
		int style = 0; ///< @brief （概要）AIの性格。0～2は既存AI、3は改良型。
		float distance = 0.0f; ///< @brief （概要）AIからプレイヤーまでの距離。
		float attackRange = 0.0f; ///< @brief （概要）通常攻撃の射程。
		float qRange = 0.0f; ///< @brief （概要）Qの射程。
		float resourceDistance = 0.0f; ///< @brief （概要）AIから資源までの距離。
		float playerResourceDistance = 0.0f; ///< @brief （概要）プレイヤーから資源までの距離。
		float enemyAttackCooldown = 0.0f; ///< @brief （概要）AIの次の通常攻撃までの残り秒数。
		float playerAttackCooldown = 0.0f; ///< @brief （概要）観測したプレイヤーの攻撃待ち時間。
		float playerPokeRecovery = 0.0f; ///< @brief （概要）観測したプレイヤーのQ硬直。
		int enemyHP = 1; ///< @brief （概要）AIの残りHP。
		int playerHP = 1; ///< @brief （概要）プレイヤーの残りHP。
		int enemyResources = 0; ///< @brief （概要）AIが取得した資源数。
		int playerResources = 0; ///< @brief （概要）プレイヤーが取得した資源数。
		bool canAttack = false; ///< @brief （概要）AIが通常攻撃を開始できる。
		bool canPoke = false; ///< @brief （概要）AIがQを開始できる。
		bool resourceActive = false; ///< @brief （概要）資源が今、取得可能。
		bool resourceSoon = false; ///< @brief （概要）資源がまもなく出現する。
		bool enemyInEnemyTerritory = false; ///< @brief （概要）AIがプレイヤー側の陣地にいる。
		bool playerInEnemyTerritory = false; ///< @brief （概要）プレイヤーがAI側の陣地にいる。
		bool playerRetreatedHome = false; ///< @brief （概要）プレイヤーが自陣の奥へ下がった。
		bool playerAttackWindup = false; ///< @brief （概要）プレイヤーが通常攻撃の発射準備中。
		bool resourceBlocksPoke = false; ///< @brief （概要）近くの資源を取るためQを温存すべき。
		bool playerTargetsResource = false; ///< @brief （概要）プレイヤーが資源への攻撃を指示している。
		bool neutralMap = false; ///< @brief （概要）中立地帯があるマップで判断している。
		bool playerNearNeutralResource = false; ///< @brief （概要）相手が中立地帯の資源を争える距離にいる。
		bool qCanHitResource = false; ///< @brief （概要）取得可能な資源がQの進路・射程内にある。
		bool qCanHitBoth = false; ///< @brief （概要）相手か資源を狙う進路で両方に当たる見込みがある。
		bool qCanHitPlayer = false; ///< @brief （概要）プレイヤー方向のQが観測した当たり判定へ届くか。
		bool playerRetreating = false; ///< @brief （概要）遅延観測した相手の移動がAIから離れる方向か。
		float enemyReleaseSeconds=0.2f; ///< @brief （概要）通常攻撃の開始から発射までに必要な秒数。
		float autoResourceSeconds = 0.0f; ///< @brief （概要）通常攻撃で資源を取得するまでの予測時間。
		float qResourceSeconds = 0.0f; ///< @brief （概要）Qで資源を取得するまでの予測時間。
		float qExposureSeconds = 0.0f; ///< @brief （概要）Qのためと硬直を合計した反撃され得る時間。
		float enemyMoveSpeed = 1.0f; ///< @brief （概要）接近にかかる時間を見積もるAIの移動速度。
		float playerMoveSpeed = 1.0f; ///< @brief （概要）Q中に相手が接近できる距離の見積もりに使う速度。
	};

	/** @brief （概要）一つの行動の点数と、選択できるかどうか。 */
	struct Score
	{
		AiStateMachine::State state = AiStateMachine::State::Defend; ///< @brief （概要）採点した行動。
		float value = 0.0f; ///< @brief （概要）行動の点数。高いほど選ばれやすい。
		float tacticalAdjustment = 0.0f; ///< @brief （概要）改良型AIが状況に応じて加える点数。
		bool available = false; ///< @brief （概要）この状況で行動を開始できるならtrue。
	};

	/** @brief （概要）全候補の点数と、最終的に選んだ行動。 */
	struct Result
	{
		AiStateMachine::State choice = AiStateMachine::State::Defend; ///< @brief （概要）最高点の行動。
		std::array<Score, ActionCount> scores{}; ///< @brief （概要）画面表示や調整に使う全候補の点数。
		PokeAim pokeAim = PokeAim::Player; ///< @brief （概要）Qが選ばれた時に使う狙い。
		std::array<float, 3> pokeScores{-1.0f, -1.0f, -1.0f}; ///< @brief （概要）相手・資源・両取りの比較点。負値は候補外。
	};

	/**
	 * @brief （概要）通常行動を採点し、最も点数が高いものを選ぶ。
	 * @param[in] context （入力）観測した試合状況。
	 * @param[in] current （入力）現在の状態。僅差での切り替えを抑えるために使う。
	 * @param[in] weights （入力）選択中のAIタイプに保存した行動倍率。
	 * @return （戻り値）選んだ行動と、各候補の点数。
	 */
	static Result Evaluate(const Context& context, AiStateMachine::State current, const Weights& weights);
	/** @brief （概要）六項目だけで目的を比較し、通常攻撃・Qの実行可能性と消費を評価する。
	 * @param context （引数）反応遅延を適用済みの状況。
	 * @param current （引数）継続中の行動。
	 * @param behavior （引数）選択中の個性の六倍率。
	 * @return （戻り値）選択した行動と、Qの狙い別点数を含む評価結果。 */
	static Result EvaluateBehavior(const Context& context, AiStateMachine::State current, const Behavior& behavior);
	/** @brief （概要）相手の発射後の隙へ接近し、一発返す時間があるか調べる。
	 * @param context （引数）反応遅延を適用済みの状況。
	 * @return （戻り値）攻撃準備中を除き、接近と発射が相手の硬直内に収まる場合true。 */
	static bool CanCounter(const Context& context);
};
