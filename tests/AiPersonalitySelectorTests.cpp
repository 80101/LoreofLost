/** @file
 * @brief （概要）個性ごとの候補選択と調整倍率を検証するテスト。
 */
#include "../gameplay/ai/evaluation/AiPersonalitySelector.h"
#include "../gameplay/ai/evaluation/AiCandidateController.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <iostream>

/** @brief （概要）点差制限・個性の違い・共通評価の不変性・確定動作保護を、ゲーム起動なしで検査する。 */
void TestPersonalitySelection()
{
	using namespace AiDecisionDiagnostics;
	using namespace AiPersonalitySelector;
	const auto index = [](Action action) { return static_cast<int>(action); };
	const int normal = index(Action::AutoResource), both = index(Action::QBoth), attack = index(Action::AttackPlayer);
	auto input = Scenario(2);
	auto candidates = Build(input);
	auto evaluation = AiSituationEvaluator::Evaluate(input, candidates);
	const auto profiles = Defaults();
	/** @details （詳細）選択層のテストでは共通採点の結果を固定する。許容内でだけ攻撃個性が両取りを好むことを確認する。 */
	for (auto& score : evaluation.scores) score.eligible = false;
	evaluation.bestIndex = normal;
	evaluation.scores[normal].eligible = evaluation.scores[both].eligible = true;
	evaluation.scores[normal].total = 1.125f;
	evaluation.scores[normal].resourceBenefit = 1.2f;
	evaluation.scores[normal].damageBenefit = 0;
	evaluation.scores[normal].risk = 0.1f;
	evaluation.scores[both].total = 1;
	evaluation.scores[both].resourceBenefit = 0.8f;
	evaluation.scores[both].damageBenefit = 1;
	evaluation.scores[both].risk = 0.2f;
	const auto original = evaluation;
	auto initial = Select(candidates, evaluation, 0, profiles[0], 0.15f);
	auto aggressive = Select(candidates, evaluation, 1, profiles[1], 0.15f);
	auto resource = Select(candidates, evaluation, 2, profiles[2], 0.15f);
	assert(initial.selectedIndex == normal && aggressive.selectedIndex == both && resource.selectedIndex == normal);
	assert(aggressive.rows[both].gap == 0.125f && aggressive.decidingCriterion == Criterion::Damage);
	assert(evaluation.bestIndex == original.bestIndex);
	for (std::size_t i = 0; i < evaluation.scores.size(); ++i)
		assert(evaluation.scores[i].total == original.scores[i].total);
	assert(Select(candidates, evaluation, 1, profiles[1], 0).selectedIndex == normal);
	assert(Select(candidates, evaluation, 1, profiles[1], 0.125f).selectedIndex == both);
	evaluation.scores[both].total = 0.5f;
	aggressive = Select(candidates, evaluation, 1, profiles[1], 999);
	assert(aggressive.selectedIndex == normal && aggressive.rows[both].exclusion == Exclusion::OutsideTolerance);
	evaluation = original; candidates[both].status = Status::Rejected;
	assert(!Select(candidates, evaluation, 1, profiles[1], 0.15f).rows[both].allowed);
	candidates = Build(input); candidates[both].goalWalkable = false;
	assert(Select(candidates, evaluation, 1, profiles[1], 0.15f).selectedIndex == normal);
	candidates = Build(input);

	/** @details （詳細）負点でも最高点との差で制限する。倍率で負点の順位が逆転することはない。 */
	evaluation.scores[normal].total = -1; evaluation.scores[both].total = -1.5f;
	assert(Select(candidates, evaluation, 1, profiles[1], 0.15f).selectedIndex == normal);
	evaluation.scores[both].total = -1.125f;
	assert(Select(candidates, evaluation, 1, profiles[1], 0.15f).selectedIndex == both);
	evaluation.scores[both].total = -1;
	assert(Select(candidates, evaluation, 1, profiles[1], 0).selectedIndex == both);
	evaluation = original;
	auto custom = profiles[1]; SetPriority(custom, 0, Criterion::Safety);
	assert(Select(candidates, evaluation, 1, custom, 0.15f).selectedIndex == normal);
	auto swapped = profiles[0]; SetPriority(swapped, 0, Criterion::Safety);
	assert(swapped.priorities[0] == Criterion::Safety && swapped.priorities[1] == Criterion::CommonScore);
	Profile broken{{Criterion::Damage, Criterion::Damage, static_cast<Criterion>(999)}};
	Sanitize(broken, 2);
	assert(broken.priorities[0] != broken.priorities[1] && broken.priorities[1] != broken.priorities[2] && broken.priorities[0] != broken.priorities[2]);
	assert(ClampTolerance(-1) == 0 && ClampTolerance(100) == kMaximumTolerance);
	assert(ClampTolerance(std::numeric_limits<float>::quiet_NaN()) == kDefaultTolerance);
	evaluation.emergency = true;
	assert(Select(candidates, evaluation, 1, profiles[1], 0.15f).selectedIndex == -1);
	evaluation = original; evaluation.scores[both].total = std::numeric_limits<float>::quiet_NaN();
	assert(Select(candidates, evaluation, 1, profiles[1], 0.15f).selectedIndex == normal);
	for (auto& score : evaluation.scores) score.eligible = false;
	assert(Select(candidates, evaluation, 2, profiles[2], 0.15f).selectedIndex == -1);

	/** @details （詳細）射程・取得競争・HP・勝利直前の実際の共通採点でも、全個性が許容点差を守る。 */
	for (int scenario = 0; scenario < 5; ++scenario)
	{
		const auto realInput = Scenario(scenario);
		const auto realCandidates = Build(realInput);
		const auto realEvaluation = AiSituationEvaluator::Evaluate(realInput, realCandidates);
		for (int personality = 0; personality < 3; ++personality)
		{
			const auto selection = Select(realCandidates, realEvaluation, personality, profiles[personality], 0.15f);
			assert(selection.selectedIndex >= 0 && selection.rows[selection.selectedIndex].allowed);
			assert(selection.bestScore - realEvaluation.scores[selection.selectedIndex].total <= 0.15f);
			assert(realCandidates[selection.selectedIndex].status != Status::Rejected);
		}
	}

	/** @details （詳細）通常射程外の取得競争でQが有利なら、3個性とも使用可能なQ取得を選べる。 */
	input = Scenario(0); input.player.x = -250;
	input.observed.playerTargetsResource = true; input.playerQCooldownSeconds = 2;
	candidates = Build(input); evaluation = AiSituationEvaluator::Evaluate(input, candidates);
	for (int type = 0; type < 3; ++type)
		assert(Select(candidates, evaluation, type, profiles[type], 0.15f).selectedIndex == index(Action::QResource));

	/** @details （詳細）資源優先でも、攻撃が明確に得なら攻撃する。攻撃が僅かに得なだけなら資源取得を好む。 */
	input = Scenario(2); candidates = Build(input); evaluation = original;
	evaluation.scores[both].eligible = false; evaluation.scores[attack].eligible = true;
	evaluation.scores[attack].total = 1.25f; evaluation.bestIndex = attack;
	assert(Select(candidates, evaluation, 2, profiles[2], 0.15f).selectedIndex == normal);
	evaluation.scores[attack].total = 2;
	assert(Select(candidates, evaluation, 2, profiles[2], 0.15f).selectedIndex == attack);

	/** @details （詳細）選択結果を実行へ接続しても、Qの開始は一度だけで、確定中の選び直しは動作を中断しない。 */
	input = Scenario(2); candidates = Build(input); evaluation = original;
	aggressive = Select(candidates, evaluation, 1, profiles[1], 0.15f);
	AiCandidateController controller;
	AiCandidateController::Motion motion; motion.canAuto = motion.canQ = true;
	auto command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &aggressive);
	assert(command.startQ && command.candidateIndex == both && !command.attackResource);
	motion.qBusy = true;
	controller.RequestReconsideration();
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &initial);
	assert(command.protectedMotion && !command.startQ && command.candidateIndex == both);

	controller.Reset(); motion = {}; motion.canAuto = motion.canQ = true;
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &initial);
	assert(command.attackResource && command.candidateIndex == normal);
	evaluation.scores[both].total = 2;
	aggressive = Select(candidates, evaluation, 1, profiles[1], 0.15f);
	motion.preparing = true; motion.canAuto = motion.canQ = false;
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &aggressive);
	assert(command.protectedMotion && !command.cancelPreparation);
	motion.preparing = false; motion.committed = true;
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &aggressive);
	assert(command.protectedMotion && !command.cancelPreparation && command.candidateIndex == normal);
	motion.committed = false; motion.canQ = true;
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &aggressive);
	assert(command.reevaluated && command.startQ && command.candidateIndex == both);

	/** @details （詳細）通常の維持中でも許容点差から外れたら期限前に再判断する。 */
	controller.Reset(); evaluation = original; motion = {};
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &initial);
	evaluation.scores[both].total = 2; aggressive = Select(candidates, evaluation, 1, profiles[1], 0.15f);
	command = controller.Update(input, candidates, evaluation, motion, input.self, 0.016f, 0.45f, &aggressive);
	assert(command.reevaluated && command.candidateIndex == both);
	std::cout << "PASS: personality shortlist bound, priorities, customization, negative scores, real scenarios, immutable common scores and motion protection\n";
}
