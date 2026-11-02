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
	/** @brief （概要）比較する通常行動の数。 */
	static constexpr std::size_t ActionCount = 6;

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
	};

	/**
	 * @brief （概要）通常行動を採点し、最も点数が高いものを選ぶ。
	 * @param[in] context （入力）観測した試合状況。
	 * @param[in] current （入力）現在の状態。僅差での切り替えを抑えるために使う。
	 * @param[in] weights （入力）選択中のAIタイプに保存した行動倍率。
	 * @return （戻り値）選んだ行動と、各候補の点数。
	 */
	static Result Evaluate(const Context& context, AiStateMachine::State current, const Weights& weights);
};
