/** @file
 * @brief （概要）共通評価で使う個性の選択・倍率とプリセット。
 */
#pragma once
#include "AiSituationEvaluator.h"
#include <array>

/** @brief （概要）共通評価の許容点差内だけで、個性の優先順位に従って候補を選ぶ。
 * @details （詳細）共通点へ倍率や加点は行わない。候補の成立条件・危険評価・緊急行動は変更しない。
 */
namespace AiPersonalitySelector
{
	constexpr float kDefaultTolerance = 0.15f; ///< @brief （概要）全個性共通の初期許容点差。共通評価と同じ点数単位。
	constexpr float kMaximumTolerance = 0.30f; ///< @brief （概要）個性で大きな不利益を覆さないための調整上限。
	/** @brief （概要）個性が順番に比較する基準。単位の違う値を足したり、共通点に掛けたりしない。 */
	enum class Criterion
	{
		CommonScore, ///< @brief （概要）共通の利益－危険－時間－Q消費が大きい候補。
		Damage, ///< @brief （概要）共通評価で見積もった相手へのダメージ利益が大きい候補。
		Resource, ///< @brief （概要）取得利益、または資源防衛の位置利益が大きい候補。
		Safety, ///< @brief （概要）共通の危険点が小さい候補。
		Completion, ///< @brief （概要）移動・待機・発射・到達の合計時間が短い候補。
		QConservation, ///< @brief （概要）共通評価で見積もったQ消費が小さい候補。
		Count ///< @brief （概要）基準の個数。配列サイズと入力値の検査に使用する。
	};
	/** @brief （概要）一つの個性の優先順位。先の基準で同点の時だけ次を比べる。 */
	struct Profile
	{
		std::array<Criterion, 3> priorities{Criterion::CommonScore, Criterion::Safety, Criterion::Completion}; ///< @brief （概要）第1～第3優先。前の基準で同点の候補だけが次へ進む。
	};
	/** @brief （概要）個性では選べない理由。成立条件の詳細は元の候補の理由を参照する。 */
	enum class Exclusion { None, Invalid, OutsideTolerance, Emergency };
	/** @brief （概要）候補を選べる理由・選べない理由を診断へ渡す。 */
	struct Row
	{
		bool allowed = false; ///< @brief （概要）成立条件と共通点差の両方を満たすか。待機候補も比較できる。
		float gap = 0; ///< @brief （概要）共通最高点からの損失。個性の点数とは合算しない。
		std::array<float, 3> values{}; ///< @brief （概要）優先順位ごとの比較値。全て大きい方を優先する。
		Exclusion exclusion = Exclusion::Invalid; ///< @brief （概要）個性選択から外した理由。
	};
	/** @brief （概要）一回の個性選択。決定時のコピーを残し、設定変更後の表示の食い違いを防ぐ。 */
	struct Result
	{
		std::array<Row, static_cast<std::size_t>(AiDecisionDiagnostics::Action::Count)> rows{}; ///< @brief （概要）8候補の点差・比較値・除外理由。
		Profile profile; ///< @brief （概要）選択時の優先順位のコピー。後から設定を変えても履歴を変更しない。
		int personality = 0, bestIndex = -1, selectedIndex = -1, allowedCount = 0; ///< @brief （概要）個性番号・共通最高の候補・個性の採用候補・許容内の候補数。候補なしは-1。
		float bestScore = 0, tolerance = kDefaultTolerance; ///< @brief （概要）共通最高点と、その時に使用した全個性共通の許容点差。
		Criterion decidingCriterion = Criterion::CommonScore; ///< @brief （概要）共通最高点と異なる候補を選んだ決め手。
		const char* reason = ""; ///< @brief （概要）文字列リテラルによる選択理由。
	};
	/** @brief （概要）初期・攻撃優先・資源優先の優先順位を返す。 @return （戻り値）3個性の初期設定。 */
	std::array<Profile, 3> Defaults();
	/** @brief （概要）不正値・重複した優先順位を修復する。
	 * @param profile （引数）読み込んだ設定。修復結果を同じ変数へ返す。
	 * @param personality （引数）欠損値を補う個性番号。
	 */
	void Sanitize(Profile& profile, int personality);
	/** @brief （概要）優先順位を変更し、既に使用中の基準なら入れ替える。
	 * @param profile （引数）編集する個性。
	 * @param slot （引数）変更する順位。0～2。
	 * @param criterion （引数）新しく優先する判断基準。
	 */
	void SetPriority(Profile& profile, int slot, Criterion criterion);
	/** @brief （概要）調整・保存・判定で同じ許容点差の範囲を使う。 @param value （引数）入力値。 @return （戻り値）0～0.30。不正値は0.15。 */
	float ClampTolerance(float value);
	/** @brief （概要）最高点に近い候補だけを、優先順位による比較で選び直す。
	 * @param candidates （引数）成立条件と歩行可能性を検査済みの候補。
	 * @param evaluation （引数）変更せず参照する共通評価。
	 * @param personality （引数）0は初期、1は攻撃優先、2は資源優先。
	 * @param profile （引数）選択中の個性に保存された優先順位。
	 * @param tolerance （引数）全個性共通の許容点差。0なら最高点と同点だけから選ぶ。
	 * @return （戻り値）選択候補、最高点との差、選択・除外理由。
	 */
	Result Select(const AiDecisionDiagnostics::Candidates& candidates, const AiSituationEvaluator::Result& evaluation,
		int personality, Profile profile, float tolerance);
	/** @brief （概要）表示用の個性名。 @param personality （引数）個性番号。 @return （戻り値）日本語名。 */
	const char* Name(int personality);
	/** @brief （概要）表示用の比較基準名。 @param criterion （引数）基準。 @return （戻り値）日本語名。 */
	const char* CriterionName(Criterion criterion);
	/** @brief （概要）表示用の候補外理由。 @param exclusion （引数）理由。 @return （戻り値）日本語の説明。 */
	const char* ExclusionText(Exclusion exclusion);
}
