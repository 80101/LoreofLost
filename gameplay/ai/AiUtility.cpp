/** @file AiUtility.cpp （ファイル）通常行動の採点と選択を実装する。 */
#include "AiUtility.h"
#include <cmath>

#include <algorithm>
#include <cmath>

namespace
{
	/** @details （詳細）HP100は通常攻撃をあと一発受けると倒れる範囲として評価する。 */
	using State = AiStateMachine::State;
	using Context = AiUtility::Context;

	/** @brief （概要）値を0～1へ収め、異なる単位の判断材料を比較しやすくする。 */
	float Unit(float value) { return std::clamp(value, 0.0f, 1.0f); }

	/**
	 * @brief （概要）五つの行動に共通して使う判断材料。
	 * @details （詳細）距離や待ち時間を0～1に変換し、点数式を読みやすくする。
	 */
	struct Factors
	{
		float attackReach; ///< @brief （概要）通常攻撃の射程へ近づけている度合い。
		float punishWindow; ///< @brief （概要）プレイヤーの隙を攻められる度合い。
		float playerCooldown; ///< @brief （概要）プレイヤーの通常攻撃待ち時間の長さ。
		float resourcePresence; ///< @brief （概要）資源が現在または近日中に存在する度合い。
		float resourceReach; ///< @brief （概要）AIが資源へ近づけている度合い。
		float resourceSafety; ///< @brief （概要）プレイヤーが資源から遠く、安全な度合い。
		float resourceContest; ///< @brief （概要）プレイヤーが資源を争える距離にいる度合い。
		float pokeDistance; ///< @brief （概要）Qを狙いやすい距離にいる度合い。
		float closeThreat; ///< @brief （概要）プレイヤーが近くにいて危険な度合い。
		float enemyCooldown; ///< @brief （概要）AIの通常攻撃待ち時間の長さ。
	};

	/**
	 * @brief （概要）生の試合情報から、採点用の0～1の値を作る。
	 * @param[in] c （入力）AIから見た試合状況。
	 * @return （戻り値）各行動の点数式で使う判断材料。
	 */
	Factors MakeFactors(const Context& c)
	{
		const float attackRange = (std::max)(1.0f, c.attackRange);
		/** @details （詳細）20・40・12はQ候補距離の内外端を調整するワールド単位の余白。0.5は両端の中点・半幅への換算。数値の採用経緯は未記録のため、ここでは役割だけを示す。 */
		const float pokeMin = (std::min)(c.attackRange + 20.0f, c.qRange - 40.0f);
		const float pokeMax = c.qRange - 12.0f;
		const float pokeMiddle = (pokeMin + pokeMax) * 0.5f;
		const float pokeHalfWidth = (std::max)(1.0f, (pokeMax - pokeMin) * 0.5f);
		/** @details （詳細）0.3・0.6・0.8は各待ち時間を0～1へ正規化する秒数。
		 * 160・120・80・75は距離評価の減衰幅（ワールド単位）。
		 * 0.75・0.65は隙や資源予告の評価量で、秒数ではない。
		 */
		const float pokeRecovery = Unit(c.playerPokeRecovery / 0.3f);
		const float attackWindup = c.playerAttackWindup ? 0.75f : 0.0f;
		const float playerCooldown = Unit(c.playerAttackCooldown / 0.6f);
		return {
			Unit(1.0f - (std::max)(0.0f, c.distance - c.attackRange) / 160.0f),
			(std::max)({ pokeRecovery, attackWindup, playerCooldown * 0.65f }),
			playerCooldown,
			c.resourceActive ? 1.0f : (c.resourceSoon ? 0.65f : 0.0f),
			Unit(1.0f - (std::max)(0.0f, c.resourceDistance - c.attackRange) / (attackRange + 120.0f)),
			Unit((c.playerResourceDistance - c.attackRange) / attackRange),
			Unit(1.0f - c.playerResourceDistance / (attackRange + 80.0f)),
			Unit(1.0f - std::abs(c.distance - pokeMiddle) / pokeHalfWidth),
			Unit(1.0f - c.distance / (attackRange + 75.0f)),
			Unit(c.enemyAttackCooldown / 0.8f)
		};
	}

	/**
	 * @brief （概要）行動できない候補を除外する。
	 * @details （詳細）加重合計では別の高得点が禁止条件を埋めてしまうため、ここで先に判定する。
	 * @param[in] state （入力）実行できるかを調べる行動。
	 * @param[in] c （入力）現在の試合状況。
	 * @return （戻り値）行動できる場合はtrue。
	 */
	/** @details （詳細）以下の距離加算はワールド単位、0.12は残り待ち秒数、0.72・2.5は射程倍率。
	 * 100は一撃圏を評価するHP、4は資源勝利直前の所持数、styleの2・3は既存AI方式の識別値。
	 */
	bool CanChoose(State state, const Context& c)
	{
		switch (state)
		{
		case State::Attack:
			return c.canAttack && c.distance < c.attackRange + 160.0f;
		case State::Resource:
			return (c.resourceActive || c.resourceSoon) &&
				!(c.style == 3 && c.canAttack && c.distance <= c.attackRange + 20.0f) &&
				!(c.style == 2 && c.playerAttackWindup && c.distance <= c.attackRange * 0.72f);
		case State::Defend:
			return true;
		case State::Retreat:
			return c.enemyInEnemyTerritory ||
				(c.enemyAttackCooldown > 0.12f && c.distance < c.attackRange + 120.0f) ||
				(c.playerAttackWindup && c.distance < c.attackRange * 0.72f) ||
				(c.enemyHP <= 100 && c.playerHP > 100 && c.distance < c.attackRange + 100.0f);
		case State::Poke:
			return c.canPoke &&
				(c.style == 3 ? (!c.resourceBlocksPoke || c.playerTargetsResource || c.playerAttackWindup) : !c.resourceBlocksPoke) &&
				(c.style != 2 || c.playerInEnemyTerritory ||
					(c.neutralMap && c.playerNearNeutralResource)) &&
				c.distance > (std::min)(c.attackRange + 20.0f, c.qRange - 40.0f) &&
				c.distance < c.qRange - 12.0f;
		case State::ContestResource:
			return c.style == 3 && (c.resourceActive || c.resourceSoon) &&
				!(c.canAttack && c.distance <= c.attackRange + 20.0f) &&
			(c.playerTargetsResource || c.playerResources >= 4) &&
			c.playerResourceDistance < c.attackRange * 2.5f;
		default:
			return false; // Q回避は緊急遷移で扱う。
		}
	}

	/**
	 * @brief （概要）行動ごとの「取りたい理由」を加重合計する。
	 * @param[in] state （入力）採点する行動。
	 * @param[in] c （入力）試合状況。
	 * @param[in] f （入力）0～1に変換済みの判断材料。
	 * @param[in] resource （入力）選択中AIの資源取得に関する調整係数。
	 * @return （戻り値）性格の倍率を掛ける前の基本点。
	 */
	/** @details （詳細）各式の先頭の定数は基礎点、判断材料に掛ける小数は加点・減点の重み。
	 * 正規化後の材料に掛ける無次元の調整値であり、合計1の確率ではない。
	 * 係数を増やすと対応する行動理由の寄与が増す。
	 * 採用値の比較実験記録はここにはない。
	 */
	float BaseScore(State state, const Context& c, const Factors& f, const AiUtility::ResourceDecision& resource)
	{
		/** @details （詳細）中立地帯では相手の待ち時間と資源争奪を加味する。従来マップの点数は変えない。 */
		const float invader = c.playerInEnemyTerritory ? 1.0f : 0.0f;
		const float enemyTerritory = c.enemyInEnemyTerritory ? 1.0f : 0.0f;
		switch (state)
		{
		case State::Attack:
			return 0.10f + 0.34f * f.attackReach + 0.24f * f.punishWindow +
				0.30f * (c.playerHP <= 100 ? 1.0f : 0.0f) + 0.22f * invader +
				0.12f * f.playerCooldown - 0.17f * enemyTerritory +
				(c.style == 2 ? 0.30f * invader : 0.0f) +
				(c.neutralMap && c.canAttack ? 0.16f * f.playerCooldown : 0.0f);
		case State::Resource:
			return 0.12f + 0.36f * f.resourcePresence + 0.12f * f.resourceReach +
				0.17f * f.resourceSafety +
				0.12f * (c.playerRetreatedHome ? 1.0f : 0.0f) +
				0.20f * resource.matchPointWeight * (c.enemyResources >= 4 ? 1.0f : 0.0f) -
				0.18f * f.resourceContest - 0.20f * enemyTerritory +
				(c.neutralMap ? 0.10f * f.playerCooldown : 0.0f);
		case State::Defend:
			return 0.20f + 0.15f * invader + 0.12f * f.closeThreat +
				0.15f * (c.playerResources >= 4 ? 1.0f : 0.0f) +
				0.08f * (c.canAttack ? 1.0f : 0.0f) +
				(c.neutralMap && c.playerNearNeutralResource && c.canAttack ? 0.12f : 0.0f);
		case State::Retreat:
			return 0.10f + 0.40f * enemyTerritory + 0.35f * f.enemyCooldown +
				0.22f * (c.playerAttackWindup ? f.closeThreat : 0.0f) +
				0.16f * (c.enemyHP <= 100 && c.playerHP > 100 ? 1.0f : 0.0f) +
				(c.style == 2 && c.playerAttackWindup && c.distance <= c.attackRange * 0.72f ? 0.32f : 0.0f) -
				(c.neutralMap ? 0.20f * f.playerCooldown : 0.0f);
		case State::Poke:
			return 0.18f + 0.46f * f.pokeDistance +
				0.12f * (c.playerAttackWindup ? 1.0f : 0.0f) +
				0.10f * f.resourceContest +
				(c.neutralMap && c.playerNearNeutralResource ? 0.20f : 0.0f);
		case State::ContestResource:
			return 0.10f + 0.45f * f.resourcePresence + 0.20f * f.resourceContest +
				0.15f * (c.playerResources >= 4 ? 1.0f : 0.0f);
		default:
			return 0.0f;
		}
	}

	/**
	 * @brief （概要）AIの性格に対応した行動倍率を返す。
	 * @param[in] state （入力）採点する行動。
	 * @param[in] weights （入力）選択中のAIタイプの倍率。
	 * @return （戻り値）その行動に使う倍率。
	 */
	float StyleWeight(State state, const AiUtility::Weights& weights)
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

AiUtility::Result AiUtility::Evaluate(const Context& context, State current, const Weights& weights)
{
	const Factors factors = MakeFactors(context);
	const ResourceDecision& resource = weights.resourceDecision;
	Result result;
	constexpr State actions[ActionCount] =
	{
		State::Attack, State::Resource, State::Defend, State::Retreat, State::Poke,
		State::ContestResource
	};
	float bestScore = -1.0f;


	for (std::size_t i = 0; i < ActionCount; ++i)
	{
		Score& score = result.scores[i];
		score.state = actions[i];
		score.available = CanChoose(score.state, context);
		if (score.state == State::Poke)
		{
			/** @details （詳細）Qの三つの狙いを通常攻撃の資源取得と同じ点数尺度で比較する。 */
			const float approach = (std::max)(0.0f, context.distance - context.attackRange) /
				(std::max)(1.0f, context.playerMoveSpeed);
			const bool exposed = context.playerAttackCooldown + approach < context.qExposureSeconds;
			const float risk = exposed ? (context.enemyHP <= 100 ? 0.55f : 0.22f) * resource.riskWeight : 0.0f;
			if (score.available)
				result.pokeScores[0] = (std::max)(0.0f, BaseScore(State::Poke, context, factors, resource) - risk) * weights.poke;
			if (context.canPoke && context.resourceActive && context.qCanHitResource)
			{
				const float faster = Unit((context.autoResourceSeconds - context.qResourceSeconds) / 0.6f);
				const bool safeAuto = context.canAttack && context.resourceDistance <= context.attackRange &&
					(context.distance > context.attackRange + context.playerMoveSpeed * context.autoResourceSeconds ||
					 context.playerAttackCooldown > context.autoResourceSeconds);
				const float value = 0.35f + resource.speedBonus * faster + 0.18f * factors.resourceContest +
					(context.enemyResources >= 4 ? 0.65f * resource.matchPointWeight : 0.0f) - risk -
					(safeAuto && context.autoResourceSeconds <= context.qResourceSeconds ? resource.conservePenalty : 0.0f);
				result.pokeScores[1] = (std::max)(0.0f, value) * weights.resource * resource.qWeight;
				if (context.qCanHitBoth)
					result.pokeScores[2] = result.pokeScores[1] + (std::max)(0.0f, 0.32f +
						0.20f * factors.punishWindow - risk) * weights.poke * resource.bothBonusWeight;
			}
			float best = -1.0f;
			for (int aim = 0; aim < 3; ++aim)
				if (result.pokeScores[aim] > best)
				{
					best = result.pokeScores[aim];
					result.pokeAim = static_cast<PokeAim>(aim);
				}
			score.available = best >= 0.0f;
			score.value = (std::max)(0.0f, best);
		}
		if (!score.available) continue;

		// 状況から行動の基本点を求め、AIタイプごとの重みを掛ける。
		if (score.state != State::Poke)
			score.value = (std::max)(0.0f, BaseScore(score.state, context, factors, resource)) *
				StyleWeight(score.state, weights) * (score.state == State::Resource ? resource.autoWeight : 1.0f);
		// 現在の行動に小さな加点を付ける。僅差で行動が頻繁に切り替わるのを抑える。
		if (score.state == current)
			score.value += 0.05f;
		// あと一発で勝てて射程が近い時は、どのAIタイプも勝ち切る判断をしやすくする。
		if (score.state == State::Attack && context.playerHP <= 100)
			score.value += 0.16f * Unit(1.0f -
				(std::max)(0.0f, context.distance - context.attackRange) / 80.0f);
		// これまでの最高点を上回った行動を、新しい選択候補として記録する。
		if (score.value > bestScore)
		{
			bestScore = score.value;
			result.choice = score.state;
		}
	}


	return result;
}

AiUtility::Behavior AiUtility::BehaviorPreset(int index)
{
	switch (index) {
	case 0: return {1.4f,1.6f,0.7f,0.7f,0.8f,1.2f};
	case 1: return {0.7f,0.5f,1.6f,0.9f,1.0f,1.0f};
	case 2: return {0.6f,0.5f,1.0f,1.6f,1.2f,1.2f};
	default: return {};
	}
}

AiUtility::Result AiUtility::EvaluateBehavior(const Context& c, State current, const Behavior& profile)
{
	Behavior b=profile;
	/** @details （詳細）外部から渡された倍率も有限な0.5～2.0に制限し、行動の全面禁止とQ消費の0除算を防ぐ。 */
	for (float Behavior::* member : {&Behavior::engage,&Behavior::pursue,&Behavior::resource,&Behavior::intercept,&Behavior::safety,&Behavior::qUse})
		b.*member=std::isfinite(b.*member) ? std::clamp(b.*member,0.5f,2.0f) : 1.0f;
	Result result;
	const Factors f=MakeFactors(c);
	const float approach= c.playerRetreating ? b.pursue : b.engage;
	const bool inRange=c.distance<=c.attackRange;
	const float attackEta=(std::max)(0.0f,c.distance-c.attackRange)/(std::max)(1.0f,c.enemyMoveSpeed);
	const float playerApproach=(std::max)(0.0f,c.distance-c.attackRange)/(std::max)(1.0f,c.playerMoveSpeed);
	/** @details （詳細）0.22はQの露出中に反撃が間に合う場合の減点、0.18はQ消費の基礎コスト、0.30は資源4個時の加点。
	 * 40・55は争奪・近距離脅威の判定余白（ワールド単位）。
	 */
	const float risk=(c.playerAttackCooldown+playerApproach<c.qExposureSeconds ? 0.22f : 0.0f)*b.safety;
	const float qCost=0.18f/b.qUse;
	const float matchPoint=c.enemyResources>=4 ? 0.30f : 0.0f;
	const bool counter=CanCounter(c);
	const bool contest=c.playerTargetsResource && c.playerAttackWindup && c.playerResourceDistance<c.attackRange+40.0f;
	const bool nearThreat=c.distance<c.attackRange+55.0f;
	/** @details （詳細）Qの使用積極性は消費コストだけを変える。相手・資源・両取りには各目的の価値を使う。 */
	if (c.canPoke && c.qCanHitPlayer)
		/** @details （詳細）Qの0.48は基礎点、0.20は攻撃準備への加点、0.15は相手の待ち時間への重み、0.30は迎撃機会の加点。
		 * 後段の0.6は取得時間差の正規化秒数、0.35は安全な通常攻撃がある場合のQ温存減点。
		 */
		result.pokeScores[0]=(std::max)(0.0f,(0.48f+0.20f*(c.playerAttackWindup ? 1.0f : 0.0f)+0.15f*f.playerCooldown)*
			(inRange ? 1.0f : approach)+((contest || c.playerPokeRecovery>0.0f) ? 0.30f*b.intercept : 0.0f)-qCost-risk);
	if (c.canPoke && c.resourceActive && c.qCanHitResource) {
		const float faster=Unit((c.autoResourceSeconds-c.qResourceSeconds)/0.6f);
		const bool safeAuto=c.canAttack && c.resourceDistance<=c.attackRange &&
			(c.distance>c.attackRange+c.playerMoveSpeed*c.autoResourceSeconds || c.playerAttackCooldown>c.autoResourceSeconds);
		result.pokeScores[1]=(std::max)(0.0f,(0.50f+0.30f*faster+0.12f*f.resourceContest+matchPoint)*b.resource-
			qCost-risk-(safeAuto && c.autoResourceSeconds<=c.qResourceSeconds ? 0.35f/b.qUse : 0.0f));
		if (c.qCanHitBoth) result.pokeScores[2]=result.pokeScores[1]+0.24f+0.12f*f.punishWindow;
	}
	/** @details （詳細）-1はQ候補未選択を表す番兵。3候補はプレイヤー・資源・両取りの順で、配列の順番と対応を保つ。 */
	float bestQ=-1.0f;
	for (int aim=0;aim<3;++aim) if (result.pokeScores[aim]>bestQ) {
		bestQ=result.pokeScores[aim]; result.pokeAim=static_cast<PokeAim>(aim);
	}
	constexpr State states[]={State::Attack,State::Resource,State::Defend,State::Retreat,State::Poke,State::ContestResource};
	float best=-1.0f;
	for (std::size_t i=0;i<ActionCount;++i) {
		auto& score=result.scores[i]; score.state=states[i];
		switch(score.state) {
		case State::Attack:
			score.available=c.canAttack && attackEta<1.5f;
			/** @details （詳細）届く通常攻撃の価値は攻め込み倍率で下げず、接近・追撃するときだけ個性を使う。 */
			score.value=inRange ? 0.72f+0.20f*f.punishWindow : (0.42f+0.18f*f.punishWindow-0.08f*attackEta)*approach;
			if(c.enemyInEnemyTerritory) score.value-=0.20f*b.safety;
			if(c.playerHP<=100) score.value+=0.25f;
			/** @details （詳細）迎撃の倍率は待機だけでなく、発射後の隙と資源取得動作への反撃にも使う。 */
			if(counter || contest) score.value+=0.45f*b.intercept;
			break;
		case State::Resource:
			score.available=c.resourceActive || c.resourceSoon;
			score.value=((c.resourceActive ? 0.50f : 0.32f)+0.10f*f.resourceReach+0.10f*f.resourceSafety+matchPoint)*b.resource;
			break;
		case State::Defend:
			score.available=true;
			/** @details （詳細）接近していない相手を待つ価値は低くする。取得可能な資源を放置する待機を防ぐ。 */
			score.value=(nearThreat ? 0.34f+0.16f*f.closeThreat : (c.resourceActive ? 0.08f : 0.20f))*b.intercept;
			if(counter || contest) score.value*=0.45f;
			break;
		case State::Retreat:
			score.available=c.enemyInEnemyTerritory || (c.distance<c.attackRange+120 &&
				(c.enemyAttackCooldown>0.12f || c.playerAttackWindup || c.enemyHP<=100));
			score.value=(0.15f+0.38f*f.enemyCooldown+0.20f*(c.playerAttackWindup ? f.closeThreat : 0.0f)+
				(c.enemyHP<=100 ? 0.15f : 0.0f)-0.20f*f.playerCooldown)*b.safety;
			break;
		case State::Poke: score.available=bestQ>=0; score.value=(std::max)(0.0f,bestQ); break;
		default: score.available=false; break;
		}
		if(!score.available) continue;
		/** @details （詳細）0.03は現在の行動を維持する加点。接戦での行動の切替を抑えるための点数差で、時間や確率ではない。 */
		score.value=(std::max)(0.0f,score.value)+(score.state==current ? 0.03f : 0.0f);
		if(score.value>best) { best=score.value; result.choice=score.state; }
	}
	return result;
}

bool AiUtility::CanCounter(const Context& c)
{
	if(!c.canAttack || c.playerAttackWindup) return false;
	/** @details （詳細）8は接近距離の余白（ワールド単位）、0.08は反撃が間に合う判定の余裕秒数。大きくすると反撃可能とみなす条件が厳しくなる。 */
	const float approach=(std::max)(0.0f,c.distance-c.attackRange+8.0f)/(std::max)(1.0f,c.enemyMoveSpeed);
	const float window=(std::max)(c.playerAttackCooldown,c.playerPokeRecovery);
	return approach+c.enemyReleaseSeconds+0.08f<window;
}
