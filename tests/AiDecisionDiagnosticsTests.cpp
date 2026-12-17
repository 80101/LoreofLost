/** @file
 * @brief （概要）AI判断の共通評価・候補・診断記録の整合性を検証するテスト。
 */
#include "../gameplay/ai/evaluation/AiDecisionDiagnostics.h"
#include "../gameplay/ai/evaluation/AiSituationEvaluator.h"
#include "../gameplay/ai/evaluation/AiCandidateController.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <cstdlib>

/** @brief （概要）個性の選択層と実行接続のテストを呼び出す。 */
void TestPersonalitySelection();
/** @brief （概要）旧AIの復元と診断分離のテストを呼び出す。 */
void TestLegacyUtility();

/** @brief （概要）共通評価から操作への接続と、対象消失・危険・確定動作の境界を検査する。 */
static void TestCandidateExecution()
{
	using namespace AiDecisionDiagnostics;
	AiCandidateController controller;
	AiCandidateController::Motion motion;
	motion.canAuto = motion.canQ = true;
	auto input = Scenario(1);
	auto step = [&](float dt = 0.016f)
	{
		const auto candidates = Build(input);
		return controller.Update(input, candidates, AiSituationEvaluator::Evaluate(input, candidates), motion,
			Vector3(160, 0, 80), dt, 0.45f);
	};
	/** @details （詳細）実際の共通採点から安全な通常取得が開始され、資源が消えると待機時間を待たず再判断する。 */
	auto command = step();
	assert(command.attackResource && !command.attackPlayer && !command.startQ);
	assert(command.resourceGeneration == input.currentGeneration);
	input.currentResourceActive = false;
	command = step();
	assert(command.reevaluated && !command.attackResource && !command.startQ);
	controller.Reset(); input = Scenario(1); command = step();
	input.currentGeneration++;
	command = step();
	assert(command.reevaluated && !command.attackResource);

	/** @details （詳細）攻撃前なら消失・危険に応じて中止できるが、攻撃確定後とQ中は同じ事象でも動作を守る。 */
	controller.Reset(); input = Scenario(1); command = step();
	motion.preparing = true; motion.canAuto = motion.canQ = false;
	command = step();
	assert(command.protectedMotion && !command.cancelPreparation);
	input.currentResourceActive = false;
	command = step();
	assert(command.cancelPreparation && command.reevaluated);
	controller.Reset(); input = Scenario(1); motion = {}; motion.canAuto = motion.canQ = true; command = step();
	motion = {}; motion.committed = true;
	input.currentResourceActive = false; input.territoryDanger = true;
	command = step();
	assert(command.protectedMotion && !command.cancelPreparation && !command.reevaluated && !command.startQ);
	motion.committed = false; motion.qBusy = true;
	command = step();
	assert(command.protectedMotion && !command.startQ && !command.cancelPreparation);
	motion.qBusy = false;
	command = step();
	assert(command.reevaluated && command.candidateIndex == -1 && command.destination == Vector3(160, 0, 80));

	/** @details （詳細）Qが有利な場面では既存のQ開始へ一度だけ指示し、ため・硬直中に二重発射しない。 */
	controller.Reset(); input = Scenario(0); motion = {}; motion.canAuto = motion.canQ = true;
	input.player.x = -250; input.observed.playerTargetsResource = true; input.playerQCooldownSeconds = 2;
	command = step();
	assert(command.startQ && !command.attackResource && !command.attackPlayer);
	motion.qBusy = true; command = step();
	assert(!command.startQ && command.protectedMotion);
	motion.qBusy = false; motion.canQ = false; input.qCooldownSeconds = 4;
	command = step();
	assert(command.reevaluated && !command.startQ);

	/** @details （詳細）候補維持は評価の微小な揺れを抑え、危険の発生は維持時間を無視する。 */
	controller.Reset(); input = Scenario(1); motion = {}; motion.canAuto = motion.canQ = true;
	command = step(); const int selected = command.candidateIndex;
	command = step(); assert(!command.reevaluated && command.candidateIndex == selected);
	input.qThreat = true; command = step();
	assert(command.reevaluated && command.candidateIndex == -1 && !command.attackResource && !command.startQ);
	input.qThreat = false; command = step(); assert(command.reevaluated);

	/** @details （詳細）実行アダプターだけを検査するため採点結果を固定し、防衛・接近・待機を勝手に攻撃へ変えないことを確かめる。 */
	const auto chosen = [&](Action action)
	{
		const auto candidates = Build(input);
		auto evaluation = AiSituationEvaluator::Evaluate(input, candidates);
		evaluation.bestIndex = static_cast<int>(action);
		return controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f);
	};
	controller.Reset(); command = chosen(Action::GuardResource);
	assert(!command.attackResource && !command.attackPlayer && !command.startQ);
	assert(command.destination != input.self);
	controller.Reset(); input = Scenario(0); command = chosen(Action::ApproachResource);
	assert(!command.attackResource && command.destination != input.self);
	controller.Reset(); input = Scenario(1); motion.canAuto = false; input.observed.enemyAttackCooldown = 0.5f;
	command = chosen(Action::AutoResource);
	assert(!command.attackResource && command.destination == input.self);
	controller.Reset(); input = Scenario(1); input.observed.resourceActive = false; input.observed.resourceSoon = true;
	input.currentResourceActive = false; command = chosen(Action::AutoResource);
	assert(!command.attackResource && !command.startQ);
	controller.Reset(); input = Scenario(1); input.player = Vector3(50, 0, 0); motion.canAuto = true;
	command = chosen(Action::AttackPlayer);
	assert(command.attackPlayer && !command.attackResource && !command.startQ);
	controller.Reset(); input.player = Vector3(-200, 0, 0); command = chosen(Action::AttackPlayer);
	assert(!command.attackPlayer && command.destination != input.self);
	controller.Reset(); input = Scenario(1); input.qCooldownSeconds = 2;
	command = chosen(Action::QResource);
	assert(!command.startQ && !command.attackResource);
	controller.Reset(); input = Scenario(2); motion.canQ = true;
	command = chosen(Action::QBoth);
	assert(command.startQ && command.direction == input.qBothDirection && !command.attackPlayer && !command.attackResource);
	controller.Reset(); input = Scenario(1); motion.canAuto = true; command = chosen(Action::AutoResource);
	motion.preparing = true; motion.canAuto = motion.canQ = false; input.qThreat = true;
	command = step();
	assert(command.cancelPreparation && command.reevaluated && !command.startQ && !command.attackResource);
}

/** @brief （概要）ゲームを起動せず、固定場面と候補外理由の整合性を検査する。 */
int main()
{
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	using namespace AiDecisionDiagnostics;
	const auto at = [](const Candidates& c, Action a) -> const Candidate& { return c[static_cast<std::size_t>(a)]; };
	auto input = Scenario(0);
	auto candidates = Build(input);
	assert(at(candidates, Action::AutoResource).status == Status::Rejected);
	assert(at(candidates, Action::AutoResource).reasons & OutOfRange);
	assert(at(candidates, Action::ApproachResource).status == Status::Waiting);
	assert(at(candidates, Action::QResource).status == Status::Ready);
	assert(at(candidates, Action::QBoth).reasons & NoBothLine);
	input = Scenario(1); candidates = Build(input);
	assert(at(candidates, Action::AutoResource).status == Status::Ready);
	assert(at(candidates, Action::ApproachResource).reasons == AlreadyInRange);
	assert(!at(candidates, Action::AutoResource).retaliationRisk);
	assert(at(candidates, Action::AutoResource).completionSeconds < at(candidates, Action::QResource).completionSeconds);
	input = Scenario(2); candidates = Build(input);
	assert(at(candidates, Action::QBoth).status == Status::Ready);
	assert(at(candidates, Action::QBoth).bothTargets);
	input = Scenario(3); candidates = Build(input);
	assert(at(candidates, Action::QResource).retaliationRisk);
	assert(at(candidates, Action::QResource).status == Status::Ready); // 危険は警告。工程4の採点前に消さない。
	input = Scenario(4); assert(input.observed.enemyResources == 4);
	input.qCooldownSeconds = 1.5f; candidates = Build(input);
	assert(at(candidates, Action::QResource).status == Status::Waiting);
	assert(at(candidates, Action::QResource).reasons & Cooldown);
	input.locked = true; input.lockRemainingSeconds = 2.0f; candidates = Build(input);
	assert(at(candidates, Action::AutoResource).reasons & ActionLocked);
	assert(at(candidates, Action::AutoResource).completionSeconds >= 2.0f);
	input = Scenario(1); input.currentGeneration++; candidates = Build(input);
	assert(at(candidates, Action::QResource).reasons & StaleResource);
	input = Scenario(1); input.observed.resourceActive = false; input.observed.resourceSoon = true;
	input.resourceSpawnSeconds = 0.5f; candidates = Build(input);
	assert(at(candidates, Action::AutoResource).status == Status::Waiting);
	assert(at(candidates, Action::QResource).status == Status::Rejected);
	input.observed.resourceSoon = false; candidates = Build(input);
	assert(at(candidates, Action::GuardResource).reasons & NoResource);
	input = Scenario(1); input.observed.style = 3; input.observed.distance = 100;
	assert(*LegacyReason(AiStateMachine::State::Resource, input) != '\0');
	assert(Build(input)[0].status == Status::Ready); // 旧AIの性格別固定条件を新候補へ持ち込まない。
	/** @details （詳細）共通評価は、安全な通常取得・時間競争・両取り・致死リスクを区別する。 */
	const auto scored = [](const Input& in) { return AiSituationEvaluator::Evaluate(in, Build(in)); };
	const auto scoreAt = [](const AiSituationEvaluator::Result& r, Action a) -> const AiSituationEvaluator::Score&
		{ return r.scores[static_cast<std::size_t>(a)]; };
	input = Scenario(1);
	auto evaluation = scored(input);
	assert(evaluation.bestIndex == static_cast<int>(Action::AutoResource));
	assert(scoreAt(evaluation, Action::AutoResource).total > scoreAt(evaluation, Action::QResource).total);
	assert(scoreAt(evaluation, Action::AutoResource).qCost == 0);
	assert(scoreAt(evaluation, Action::QResource).qCost > 0);
	input = Scenario(0); input.player.x = -250; input.observed.playerTargetsResource = true;
	input.playerQCooldownSeconds = 2;
	evaluation = scored(input);
	assert(evaluation.bestIndex == static_cast<int>(Action::QResource));
	assert(scoreAt(evaluation, Action::ApproachResource).raceDisadvantage);
	assert(scoreAt(evaluation, Action::QResource).resourceChance > scoreAt(evaluation, Action::ApproachResource).resourceChance);
	input = Scenario(2); evaluation = scored(input);
	assert(scoreAt(evaluation, Action::QBoth).damageBenefit > 0);
	assert(scoreAt(evaluation, Action::QBoth).total > scoreAt(evaluation, Action::QResource).total);
	input = Scenario(3); evaluation = scored(input);
	assert(scoreAt(evaluation, Action::QResource).lethalRisk);
	const float lethalScore = scoreAt(evaluation, Action::QResource).total;
	input.observed.enemyHP = 5;
	assert(scoreAt(scored(input), Action::QResource).total > lethalScore);
	input = Scenario(1); const float normalBenefit = scoreAt(scored(input), Action::QResource).benefit;
	input.observed.enemyResources = 4;
	assert(scoreAt(scored(input), Action::QResource).benefit > normalBenefit);
	input = Scenario(2); input.observed.enemyResources = 4; input.observed.playerHP = 1;
	assert(scoreAt(scored(input), Action::QBoth).victoryBenefit <= 6.0f);
	input = Scenario(1); input.map.map = 0; input.map.oldBoundary = 150;
	input.territoryPenaltyEnabled = true; input.territorySecondsLeft = 0.2f;
	assert(scoreAt(scored(input), Action::QResource).territoryRisk >= 1);
	input.territoryPenaltyEnabled = false;
	assert(scoreAt(scored(input), Action::QResource).territoryRisk == 0);
	input = Scenario(1); const auto commonBaseline = scored(input);
	for (int style = 0; style < 4; ++style)
	{
		input.observed.style = style;
		input.observed.resourceBlocksPoke = !input.observed.resourceBlocksPoke;
		input.observed.autoResourceSeconds = 999; input.observed.qResourceSeconds = 999;
		const auto same = scored(input);
		assert(same.bestIndex == commonBaseline.bestIndex);
		for (std::size_t i = 0; i < same.scores.size(); ++i)
		{
			assert(std::abs(same.scores[i].total - commonBaseline.scores[i].total) < 0.00001f);
			const auto& score = same.scores[i];
			assert(std::abs(score.total - (score.benefit - score.risk - score.timeCost - score.qCost)) < 0.00001f);
		}
	}
	input = Scenario(1); candidates = Build(input);
	candidates[0].completionSeconds = std::numeric_limits<float>::quiet_NaN();
	assert(!AiSituationEvaluator::Evaluate(input, candidates).scores[0].eligible);
	for (auto& c : candidates) c.status = Status::Rejected;
	assert(AiSituationEvaluator::Evaluate(input, candidates).bestIndex == -1);
	input.qThreat = true; assert(scored(input).emergency);
	input = Scenario(2); input.observed.resourceActive = false; input.observed.resourceSoon = true;
	input.resourceSpawnSeconds = 1.0f;
	assert(scoreAt(scored(input), Action::AutoResource).playerResourceSeconds >= 1.3f);
	std::cout << "PASS: candidates, common score breakdown, safe auto, timely Q, both targets, lethal risk, territory, style invariance\n";
	TestCandidateExecution();
	TestPersonalitySelection();
	TestLegacyUtility();
	std::cout << "PASS: common execution, target loss, generation, commitment, Q lock, emergency, hold, movement and action routing\n";
}
