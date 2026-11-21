/** @file
 * @brief （概要）共通評価で使う個性の選択・倍率とプリセット。
 */
#include "AiPersonalitySelector.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace AiPersonalitySelector
{
	namespace
	{
		template<class T> const char* Utf8(const T* text) { return reinterpret_cast<const char*>(text); }
		/** @brief （概要）単位の異なる基準を足さず、一つずつ比較するための値を取り出す。 */
		float Value(Criterion criterion, const AiDecisionDiagnostics::Candidate& candidate, const AiSituationEvaluator::Score& score)
		{
			switch (criterion)
			{
			case Criterion::CommonScore: return score.total;
			case Criterion::Damage: return score.damageBenefit;
			case Criterion::Resource:
				/** @details （詳細）資源防衛の位置利益も既存の共通評価から参照する。撤退の位置利益は資源利益へ混ぜない。 */
				return score.resourceBenefit + (candidate.action == AiDecisionDiagnostics::Action::GuardResource ? score.positionBenefit : 0);
			case Criterion::Safety: return -score.risk;
			case Criterion::Completion: return -candidate.completionSeconds;
			case Criterion::QConservation: return -score.qCost;
			default: return score.total;
			}
		}
	}

	std::array<Profile, 3> Defaults()
	{
		return {{
			{{Criterion::CommonScore, Criterion::Safety, Criterion::Completion}},
			{{Criterion::Damage, Criterion::CommonScore, Criterion::Safety}},
			{{Criterion::Resource, Criterion::Safety, Criterion::Completion}}
		}};
	}

	float ClampTolerance(float value)
	{
		return std::isfinite(value) ? std::clamp(value, 0.0f, kMaximumTolerance) : kDefaultTolerance;
	}

	void Sanitize(Profile& profile, int personality)
	{
		std::array<bool, static_cast<std::size_t>(Criterion::Count)> used{};
		const auto defaults = Defaults()[std::clamp(personality, 0, 2)];
		for (std::size_t slot = 0; slot < profile.priorities.size(); ++slot)
		{
			int value = static_cast<int>(profile.priorities[slot]);
			if (value < 0 || value >= static_cast<int>(Criterion::Count) || used[value])
			{
				value = static_cast<int>(defaults.priorities[slot]);
				if (used[value])
					for (value = 0; used[value]; ++value) {}
				profile.priorities[slot] = static_cast<Criterion>(value);
			}
			used[value] = true;
		}
	}

	void SetPriority(Profile& profile, int slot, Criterion criterion)
	{
		if (slot < 0 || slot >= static_cast<int>(profile.priorities.size()) ||
			static_cast<int>(criterion) < 0 || criterion >= Criterion::Count) return;
		const Criterion previous = profile.priorities[slot];
		for (std::size_t other = 0; other < profile.priorities.size(); ++other)
			if (static_cast<int>(other) != slot && profile.priorities[other] == criterion) profile.priorities[other] = previous;
		profile.priorities[slot] = criterion;
	}

	Result Select(const AiDecisionDiagnostics::Candidates& candidates, const AiSituationEvaluator::Result& evaluation,
		int personality, Profile profile, float tolerance)
	{
		Result result;
		result.personality = std::clamp(personality, 0, 2);
		Sanitize(profile, result.personality);
		result.profile = profile;
		result.tolerance = ClampTolerance(tolerance);
		float best = -std::numeric_limits<float>::infinity();
		/** @details （詳細）点差は正負に関係なく「最高点－各点」で比較する。負点の倍率反転や最低点による正規化を行わない。 */
		for (std::size_t i = 0; i < candidates.size(); ++i)
		{
			const auto& c = candidates[i]; const auto& score = evaluation.scores[i];
			if (c.status == AiDecisionDiagnostics::Status::Rejected || !c.goalWalkable || !score.eligible || !std::isfinite(score.total)) continue;
			bool finite = true;
			for (std::size_t rank = 0; rank < profile.priorities.size(); ++rank)
			{
				result.rows[i].values[rank] = Value(profile.priorities[rank], c, score);
				finite = finite && std::isfinite(result.rows[i].values[rank]);
			}
			if (!finite) continue;
			result.rows[i].exclusion = Exclusion::OutsideTolerance;
			if (score.total > best) { best = score.total; result.bestIndex = static_cast<int>(i); }
		}
		if (result.bestIndex < 0)
		{
			result.reason = Utf8(u8"個性選択なし：成立する共通評価候補がない");
			return result;
		}
		result.bestScore = best;
		for (std::size_t i = 0; i < candidates.size(); ++i)
		{
			auto& row = result.rows[i];
			if (row.exclusion == Exclusion::Invalid) continue;
			row.gap = best - evaluation.scores[i].total;
			if (evaluation.emergency) { row.exclusion = Exclusion::Emergency; continue; }
			if (row.gap > result.tolerance) continue;
			row.allowed = true; row.exclusion = Exclusion::None; ++result.allowedCount;
			if (result.selectedIndex < 0) { result.selectedIndex = static_cast<int>(i); continue; }
			bool preferred = false, tied = true;
			const auto& selected = result.rows[result.selectedIndex];
			/** @details （詳細）第1基準が異なればそこで決定する。同じ時だけ第2、第3へ進む。重み付きの合計点ではない。 */
			for (std::size_t rank = 0; rank < row.values.size(); ++rank)
			{
				if (row.values[rank] == selected.values[rank]) continue;
				preferred = row.values[rank] > selected.values[rank]; tied = false; break;
			}
			if (tied) preferred = evaluation.scores[i].total > evaluation.scores[result.selectedIndex].total;
			if (preferred) result.selectedIndex = static_cast<int>(i);
		}
		if (evaluation.emergency) result.reason = Utf8(u8"個性より緊急帰還・Q回避を優先");
		else if (result.allowedCount == 1) result.reason = Utf8(u8"許容点差内は1候補だけ：個性で不利な候補へ変更しない");
		else if (result.selectedIndex == result.bestIndex) result.reason = Utf8(u8"個性の優先順位でも共通評価の最高点を維持");
		else
		{
			result.reason = Utf8(u8"共通最高点に近い候補の中で個性の優先順位を適用");
			const auto& selected = result.rows[result.selectedIndex]; const auto& baseline = result.rows[result.bestIndex];
			for (std::size_t rank = 0; rank < selected.values.size(); ++rank)
				if (selected.values[rank] != baseline.values[rank]) { result.decidingCriterion = profile.priorities[rank]; break; }
		}
		return result;
	}

	const char* Name(int personality)
	{
		const char* names[] = {Utf8(u8"初期（共通点を優先）"), Utf8(u8"攻撃優先"), Utf8(u8"資源優先")};
		return names[std::clamp(personality, 0, 2)];
	}
	const char* CriterionName(Criterion criterion)
	{
		switch (criterion)
		{
		case Criterion::CommonScore: return Utf8(u8"共通評価点（高い方）");
		case Criterion::Damage: return Utf8(u8"相手へのダメージ利益（大きい方）");
		case Criterion::Resource: return Utf8(u8"資源取得・防衛の利益（大きい方）");
		case Criterion::Safety: return Utf8(u8"安全性（危険点が小さい方）");
		case Criterion::Completion: return Utf8(u8"完了までの時間（短い方）");
		case Criterion::QConservation: return Utf8(u8"Q温存（Q消費が小さい方）");
		default: return Utf8(u8"不正な比較基準");
		}
	}
	const char* ExclusionText(Exclusion exclusion)
	{
		switch (exclusion)
		{
		case Exclusion::None: return Utf8(u8"許容点差内：個性で選択可能");
		case Exclusion::OutsideTolerance: return Utf8(u8"最高点との差が許容値を超過");
		case Exclusion::Emergency: return Utf8(u8"緊急帰還・Q回避を優先");
		default: return Utf8(u8"共通候補が不成立／採点対象外");
		}
	}
}
