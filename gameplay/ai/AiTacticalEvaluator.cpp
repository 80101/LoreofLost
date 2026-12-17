/** @file AiTacticalEvaluator.cpp （ファイル）改良型AIの短期的な戦況評価を実装する。 */
#include "AiTacticalEvaluator.h"

/** @details （詳細）通常攻撃100ダメージに合わせ、残りHP100以下を一撃圏内として評価する。 */

#include <algorithm>

namespace
{
	using State = AiStateMachine::State;

	/** @brief （概要）評価材料を0～1へ制限し、加重和へ渡す量の上下限を保証する。時間補間や平滑化は行わない。 */
	float Unit(float value) { return std::clamp(value, 0.0f, 1.0f); }

	/**
	 * @brief （概要）候補状態に対応する調整倍率を返す。
	 * @param[in] state （入力）調整する行動。
	 * @param[in] weights （入力）改良型AIの行動倍率。
	 * @return （戻り値）行動の点数に掛ける倍率。
	 */
	float WeightFor(State state, const AiUtility::Weights& weights)
	{
		switch (state)
		{
		case State::Attack: return weights.attack;
		case State::Resource: return weights.resource;
		case State::Defend: return weights.defend;
		case State::Retreat: return weights.retreat;
		case State::Poke: return weights.poke;
		case State::ContestResource: return weights.contestResource;
		default: return 0.0f;
		}
	}
}

void AiTacticalEvaluator::Apply(const AiUtility::Context& u, const Context& t,
	AiUtility::Result& result, const AiUtility::Weights& weights)
{
	const float speed = (std::max)(1.0f, t.enemyMoveSpeed);
	const float playerSpeed = (std::max)(1.0f, t.playerMoveSpeed);
	const float projectileSpeed = (std::max)(1.0f, t.projectileSpeed);
	const float approachSeconds = (std::max)(0.0f, u.distance - u.attackRange) / speed;
	const float shotFlightSeconds = u.distance / projectileSpeed;
	const float timeToEnemyShot = approachSeconds + (std::max)(0.0f, t.enemyPrepareSeconds) + shotFlightSeconds;
    /** @details （詳細）0.25秒は攻撃が先に届く見込みの評価位置をずらす余裕、0.75秒は時間差を0～1へ変換する幅。
     * 正の差が大きいほど先手有利、逆の差が大きいほど被反撃の危険となる。測定された反射時間ではなくゲーム調整値。 */
	const float playerAdvantage = Unit((u.playerAttackCooldown - timeToEnemyShot + 0.25f) / 0.75f);
	const float enemyThreat = Unit((timeToEnemyShot - u.playerAttackCooldown + 0.25f) / 0.75f);

	const float enemyResourceApproach = (std::max)(0.0f, u.resourceDistance - u.attackRange) / speed;
	const float playerResourceApproach = (std::max)(0.0f, u.playerResourceDistance - u.attackRange) / playerSpeed;
	const float enemyResourceEta = enemyResourceApproach + (std::max)(0.0f, t.enemyPrepareSeconds) +
		u.resourceDistance / projectileSpeed;
	const float playerShotDelay = t.playerTargetsResource && u.playerAttackWindup
		? (std::max)(0.0f, t.playerPrepareSeconds)
		: u.playerAttackCooldown + (std::max)(0.0f, t.playerPrepareSeconds);
	const float playerResourceEta = playerResourceApproach + playerShotDelay +
		u.playerResourceDistance / projectileSpeed;
    /** @details （詳細）0.4秒は資源取得競争の評価位置の余裕、1.2秒は時間差の正規化幅。
     * 資源までの直線距離・準備時間・弾速からの概算で、壁を回る実経路の所要時間ではない。 */
	const float resourceRaceLead = Unit((playerResourceEta - enemyResourceEta + 0.4f) / 1.2f);
    /** @details （詳細）1.5は通常攻撃射程への倍率。資源付近にいると見なす範囲を射程より広く取る。 */
	const bool playerNearResource = u.playerResourceDistance <= u.attackRange * 1.5f;
	const bool AInearResource = u.resourceDistance <= u.attackRange * 1.5f;

    /** @details （詳細）以下の0.34・0.28などは基本点へ加減する無次元の係数で、確率や秒ではない。
     * 100は通常攻撃1回相当のHP閾値、資源4個は5個勝利の直前。攻撃距離の+20だけはワールド距離の余白。
     * 攻撃は即攻撃・先手・一撃圏・相手の勝利直前、資源は先着見込み・自分の勝利直前・妨害の危険を評価する。
     * 迎撃・退避・Q・資源妨害も各caseの条件にだけ加減し、最後に個性倍率を掛ける。
     * 個々の係数の採用経緯は未記録のため、バランス調整値として役割のみを示す。 */
	for (AiUtility::Score& score : result.scores)
	{
		if (!score.available) continue;
		float adjustment = 0.0f;
		switch (score.state)
		{
		case State::Attack:
		/** @brief （概要）相手の攻撃待ち時間中に先に届く見込みと、反撃の危険を比較する。 */
			if (u.canAttack && u.distance <= u.attackRange + 20.0f) adjustment += 0.34f;
			adjustment += 0.28f * playerAdvantage;
			adjustment -= (u.enemyHP <= 100 ? 0.34f : 0.10f) * enemyThreat;
			if (u.playerHP <= 100) adjustment += 0.22f;
			if (u.playerResources >= 4 && playerNearResource) adjustment += 0.12f;
			break;
		case State::Resource:
			/** @brief （概要）資源を撃ち切るまでの見込みと、相手の取得指示を評価する。 */
			adjustment += 0.22f * resourceRaceLead;
			if (u.enemyResources >= 4) adjustment += 0.26f * weights.resourceDecision.matchPointWeight;
			if (t.playerTargetsResource && playerNearResource) adjustment -= 0.24f;
			if (u.enemyHP <= 100 && playerNearResource) adjustment -= 0.12f;
			break;
		case State::Defend:
			if (u.playerResources >= 4 && playerNearResource) adjustment += 0.20f;
			if (u.enemyResources >= 4 && AInearResource) adjustment += 0.12f;
			break;
		case State::Retreat:
			if (u.enemyHP <= 100 && enemyThreat > 0.25f) adjustment += 0.18f;
			if (u.enemyResources >= 4 && enemyThreat < 0.1f) adjustment -= 0.08f;
			break;
		case State::Poke:
			/** @brief （概要）資源への攻撃指示や通常攻撃準備中をQの好機として評価する。 */
			if (t.playerTargetsResource && playerNearResource) adjustment += 0.24f;
			if (u.playerAttackWindup) adjustment += 0.16f;
			if (u.playerResources >= 4 && playerNearResource) adjustment += 0.12f;
			break;
		case State::ContestResource:
			/** @brief （概要）相手の取得を妨害できる位置を保つ価値を評価する。 */
			if (playerNearResource) adjustment += 0.18f;
			if (t.playerTargetsResource) adjustment += 0.20f;
			if (u.playerResources >= 4) adjustment += 0.22f;
			if (u.enemyResources >= 4) adjustment += 0.12f;
			if (t.territoryPenaltyEnabled && u.enemyInEnemyTerritory) adjustment -= 0.20f;
			break;
		default:
			break;
		}

		/** @details （詳細）改良型の追加点にも取得手段の倍率を掛け、基本点だけを調整する不一致を防ぐ。 */
		float methodWeight = 1.0f;
		if (score.state == State::Resource) methodWeight = weights.resourceDecision.autoWeight;
		if (score.state == State::Poke && result.pokeAim != AiUtility::PokeAim::Player)
			methodWeight = weights.resourceDecision.qWeight;
		score.tacticalAdjustment = adjustment * WeightFor(score.state, weights) * methodWeight;
		score.value += score.tacticalAdjustment;
	}

		/** @brief （概要）戦術調整後の最高点を選び直す。 */
	float bestScore = -1.0f;
	for (const AiUtility::Score& score : result.scores)
	{
		if (score.available && score.value > bestScore)
		{
			bestScore = score.value;
			result.choice = score.state;
		}
	}
}
