/** @file
 * @brief （概要）比較・検証用の共通状況評価。実際の行動判断との尺度を区別して扱う。
 */
#pragma once
#include "AiDecisionDiagnostics.h"
#include <array>

/** @brief （概要）全AI共通の状況評価。個性の重みを受け取らず、利益とコストを同じ尺度で比較する。
 * @details （詳細）診断と工程5の実行候補選択から共用する純粋な採点処理。ゲームの状態・現行AI・入力を変更しない。
 */
namespace AiSituationEvaluator
{
	/** @brief （概要）候補一つの評価内訳。利益・危険・時間・Q消費は全て点数で保持する。 */
	struct Score
	{
		bool eligible = false; ///< @brief （概要）物理的な候補外や不正な入力は採点対象にしない。
		float resourceChance = 0, playerResourceSeconds = 0; ///< @brief （概要）資源取得見込みの指標と相手の最短取得時間。実測確率ではない。
		float resourceBenefit = 0, damageBenefit = 0, positionBenefit = 0; ///< @brief （概要）取得、相手へのダメージ、位置を確保する利益。
		float victoryBenefit = 0; ///< @brief （概要）勝利条件を満たす追加利益。両取りでも勝利を二重に数えない。
		float benefit = 0; ///< @brief （概要）利益四項目の合計。
		float expectedDamageTaken = 0; ///< @brief （概要）通常攻撃と陣地から受け得るHP損失の見積もり。
		float retaliationRisk = 0, territoryRisk = 0, deathRisk = 0, pathRisk = 0; ///< @brief （概要）反撃・陣地・死亡・経路不明による危険点。
		float risk = 0; ///< @brief （概要）危険四項目の合計。
		float timeCost = 0, qCost = 0, total = 0; ///< @brief （概要）時間コスト、Q消費、最終点（利益－危険－時間－Q消費）。
		bool raceDisadvantage = false, lethalRisk = false, uncertainPath = false; ///< @brief （概要）説明表示用の注意フラグ。
	};
	/** @brief （概要）共通評価の結果。実際の開始可否と確定動作の保護はAiCandidateControllerが担当する。 */
	struct Result
	{
		std::array<Score, static_cast<std::size_t>(AiDecisionDiagnostics::Action::Count)> scores{};
		int bestIndex = -1; ///< @brief （概要）参考候補の配列位置。全候補が成立しなければ-1。
		bool emergency = false; ///< @brief （概要）緊急帰還やQ回避が必要で、通常採点だけでは行動を決められない状態。
	};
	/** @brief （概要）同じ観測と候補に対し、AIタイプやプリセットに依存しない点数を返す。
	 * @param input （引数）観測遅延・攻撃時間・実際のダメージを含む判断材料。
	 * @param candidates （引数）工程3で作成し、歩行可能性を確認した候補。
	 * @return （戻り値）内訳と通常時の参考候補。待機候補は待ち時間を含めて比較する。
	 */
	Result Evaluate(const AiDecisionDiagnostics::Input& input, const AiDecisionDiagnostics::Candidates& candidates);
}
