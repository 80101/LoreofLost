/** @file
 * @brief （概要）旧AIの評価と状態遷移、戦術補正を検証するテスト。
 */
#include "../gameplay/ai/AiUtility.h"
#include "../gameplay/ai/AiStateMachine.h"
#include "../gameplay/ai/AiTacticalEvaluator.h"
#include "../gameplay/ai/evaluation/AiDecisionDiagnostics.h"
#include "../gameplay/ai/evaluation/AiSituationEvaluator.h"
#include <cassert>
#include <cmath>
#include <iostream>

/** @brief （概要）復元した4種類の旧採点と、参考診断・緊急状態の分離をゲーム起動なしで検査する。 */
void TestLegacyUtility()
{
	using State = AiStateMachine::State;
	AiUtility::Context context;
	context.distance = 200; context.attackRange = 150; context.qRange = 350;
	context.resourceDistance = 100; context.playerResourceDistance = 100;
	context.enemyHP = context.playerHP = 5;
	context.enemyMoveSpeed = context.playerMoveSpeed = 100;
	context.canAttack = context.canPoke = context.resourceActive = true;
	context.qCanHitResource = context.qCanHitBoth = true;
	context.autoResourceSeconds = 1; context.qResourceSeconds = 0.5f; context.qExposureSeconds = 0.3f;
	context.playerAttackCooldown = 1; context.neutralMap = true; context.playerNearNeutralResource = true;
	const AiUtility::Weights weights;
	for (int type = 0; type < 4; ++type)
	{
		context.style = type;
		const auto result = AiUtility::Evaluate(context, State::Defend, weights);
		assert(result.pokeScores[1] >= 0 && result.pokeScores[2] > result.pokeScores[1]);
		assert(result.pokeAim == AiUtility::PokeAim::Both);
		for (const auto& score : result.scores) if (score.available) assert(std::isfinite(score.value));
	}
	context.canPoke = false;
	const auto cooldown = AiUtility::Evaluate(context, State::Defend, weights);
	assert(cooldown.pokeScores[0] < 0 && cooldown.pokeScores[1] < 0 && cooldown.pokeScores[2] < 0);
	context.canPoke = true; context.style = 0; context.distance = 100; context.playerHP = 1;
	AiUtility::Weights attackWeights = weights;
	attackWeights.attack = 3; attackWeights.resource = attackWeights.defend = attackWeights.retreat = attackWeights.poke = 0.1f;
	const auto attack = AiUtility::Evaluate(context, State::Defend, attackWeights);
	assert(attack.choice == State::Attack);

	/** @details （詳細）参考採点を行っても旧AIの入力・評価や選択が変化しない。 */
	const auto before = AiUtility::Evaluate(context, State::Defend, weights);
	const auto sample = AiDecisionDiagnostics::Scenario(1);
	const auto diagnostic = AiSituationEvaluator::Evaluate(sample, AiDecisionDiagnostics::Build(sample));
	assert(diagnostic.bestIndex >= 0);
	const auto after = AiUtility::Evaluate(context, State::Defend, weights);
	assert(before.choice == after.choice && before.pokeAim == after.pokeAim);
	for (std::size_t i = 0; i < before.scores.size(); ++i) assert(before.scores[i].value == after.scores[i].value);

	/** @details （詳細）改良型の追加評価と緊急遷移は旧方式のまま共存する。 */
	context.style = 3;
	auto improved = AiUtility::Evaluate(context, State::Defend, weights);
	AiTacticalEvaluator::Context tactical;
	tactical.enemyMoveSpeed = tactical.playerMoveSpeed = 100; tactical.projectileSpeed = 800;
	AiTacticalEvaluator::Apply(context, tactical, improved, weights);
	for (const auto& score : improved.scores) if (score.available) assert(std::isfinite(score.value));
	AiStateMachine machine; AiStateMachine::Context emergency;
	emergency.pokeThreatensEnemy = true;
	assert(machine.Evaluate(emergency, State::Attack).state == State::Dodge);
	emergency.territoryDanger = true;
	assert(machine.Evaluate(emergency, State::Attack).state == State::Retreat);
	std::cout << "PASS: legacy four styles, Q targets, cooldown, weights, diagnostics isolation and emergency priority\n";
}
