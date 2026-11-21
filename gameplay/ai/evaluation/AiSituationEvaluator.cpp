/** @file
 * @brief （概要）比較・検証用の共通状況評価。実際の行動判断との尺度を区別して扱う。
 */
#include "AiSituationEvaluator.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace AiSituationEvaluator
{
	namespace
	{
		using Action = AiDecisionDiagnostics::Action;
		/** @brief （概要）異なる行動を同じ価値尺度で測る。個性別の倍率ではなく全候補共通の単価。 */
		constexpr float kResourceValue = 1.2f, kVictoryBonus = 6.0f, kTimeValue = 0.18f;
		float Positive(float value) { return (std::max)(0.0f, value); }
		float Unit(float value) { return std::clamp(value, 0.0f, 1.0f); }
		float Distance(Vector3 a, Vector3 b) { a.y = b.y = 0; return (a - b).Length(); }
		bool IsQ(Action a) { return a == Action::QResource || a == Action::QBoth || a == Action::QPlayer; }
		bool Acquires(Action a) { return a == Action::AutoResource || a == Action::ApproachResource || a == Action::QResource || a == Action::QBoth; }
		/** @brief （概要）相手が通常攻撃またはQで資源へ届く最短時間を簡易計算する。
		 * @details （詳細）相手が本当にその行動を選ぶとは断定しない。飛行中の弾・迂回は未評価。
		 */
		float RivalArrival(const AiDecisionDiagnostics::Input& in)
		{
			const auto& u = in.observed;
			const float distance = Distance(in.player, in.resource);
			const float approach = Positive(distance - u.attackRange) / (std::max)(1.0f, u.playerMoveSpeed);
			const float spawnWait = u.resourceActive ? 0.0f : Positive(in.resourceSpawnSeconds);
			const float normal = (std::max)({ approach, Positive(u.playerAttackCooldown), spawnWait }) + Positive(in.playerReleaseSeconds) +
				distance / (std::max)(1.0f, in.autoSpeed);
			if (distance > u.qRange) return normal;
			const float q = (std::max)({ Positive(in.playerQCooldownSeconds), Positive(u.playerPokeRecovery), spawnWait }) +
				Positive(in.qWindupSeconds) + distance / (std::max)(1.0f, in.qSpeed);
			return (std::min)(normal, q);
		}
		/** @brief （概要）直線で移動・待機した時に敵陣で受けるダメージを、猶予と周期から見積もる。 */
		float TerritoryLoss(const AiDecisionDiagnostics::Input& in, const AiDecisionDiagnostics::Candidate& c, float window)
		{
			if (!in.territoryPenaltyEnabled || in.territoryDamage <= 0) return 0;
			const float boundary = in.map.Left();
			const bool startsInside = in.self.x < boundary, endsInside = c.destination.x < boundary;
			if (!startsInside && !endsInside) return 0;
			float enter = 0, exit = window;
			if (startsInside != endsInside && std::abs(c.destination.x - in.self.x) > 0.001f)
			{
				const float crossing = (in.locked ? Positive(in.lockRemainingSeconds) : 0) +
					Unit((boundary - in.self.x) / (c.destination.x - in.self.x)) * c.approachSeconds;
				if (startsInside) exit = (std::min)(window, crossing); else enter = crossing;
			}
			const float first = startsInside && in.territorySecondsLeft >= 0 ? in.territorySecondsLeft : enter + Positive(in.territoryGraceSeconds);
			if (exit < enter || exit < first) return 0;
			const float ticks = 1.0f + std::floor((exit - first) / (std::max)(0.1f, in.territoryIntervalSeconds));
			return ticks * in.territoryDamage;
		}
		/** @brief （概要）壊れた診断入力がNaNの点数や参考候補を作らないようにする。 */
		bool Finite(const AiDecisionDiagnostics::Input& in, const AiDecisionDiagnostics::Candidate& c)
		{
			const float values[] = { in.self.x, in.self.z, in.player.x, in.player.z, in.resource.x, in.resource.z,
				in.observed.enemyMoveSpeed, in.observed.playerMoveSpeed, in.observed.attackRange, in.observed.qRange,
				in.observed.playerAttackCooldown, in.observed.playerPokeRecovery, in.playerQCooldownSeconds,
				in.playerReleaseSeconds, in.qWindupSeconds, in.qRecoverySeconds, in.qReuseSeconds, in.autoSpeed, in.qSpeed,
				in.map.Left(), in.territorySecondsLeft, in.territoryGraceSeconds, in.territoryIntervalSeconds,
				in.playerAttackCycle, in.observationAge, c.destination.x, c.destination.z, c.completionSeconds,
				in.resourceSpawnSeconds, in.lockRemainingSeconds, c.waitSeconds, c.approachSeconds, c.releaseSeconds, c.flightSeconds };
			for (float value : values) if (!std::isfinite(value)) return false;
			return in.observed.enemyHP > 0 && in.observed.playerHP > 0;
		}
	}

	Result Evaluate(const AiDecisionDiagnostics::Input& in, const AiDecisionDiagnostics::Candidates& candidates)
	{
		Result result;
		result.emergency = in.territoryDanger || in.qThreat;
		float best = -std::numeric_limits<float>::infinity();
		const auto& u = in.observed;
		for (std::size_t i = 0; i < candidates.size(); ++i)
		{
			const auto& c = candidates[i]; auto& score = result.scores[i];
			if (c.status == AiDecisionDiagnostics::Status::Rejected || !c.goalWalkable || !Finite(in, c)) continue;
			score.eligible = true;
			const bool q = IsQ(c.action);
			const float time = Positive(c.completionSeconds);
			/** @details （詳細）資源出現待ちや動作解除待ちも、反撃を受け得る時間に含める。 */
			const float readyTime = (std::max)({ Positive(c.waitSeconds), Positive(c.approachSeconds),
				Positive(time - c.releaseSeconds - c.flightSeconds) });
			float window = readyTime + Positive(c.releaseSeconds) + (q ? Positive(in.qRecoverySeconds) : 0);
			const float nearResource = Unit(1.0f - Distance(in.player, in.resource) / (std::max)(1.0f, u.attackRange * 2));
			const float contest = u.playerTargetsResource ? 1.0f : nearResource;
			float resourceWinChance = 0, damageWinChance = 0;
			score.playerResourceSeconds = RivalArrival(in);
			if (Acquires(c.action))
			{
				/** @details （詳細）到達時間の差を取得見込みに変換し、倍率で遅い取得を有利にしない。 */
				const float race = Unit(0.5f + (score.playerResourceSeconds - time) / 0.6f);
				score.resourceChance = 1.0f - contest + contest * race;
				score.raceDisadvantage = contest > 0 && score.playerResourceSeconds < time;
				score.resourceBenefit = score.resourceChance * kResourceValue;
				if (u.enemyResources >= 4) resourceWinChance = score.resourceChance;
			}
			if (c.action == Action::AttackPlayer || c.action == Action::QPlayer || c.action == Action::QBoth)
			{
				/** @details （詳細）通常攻撃は発射前キャンセル、Qは切り返しを考え、静止射線を必中と扱わない。 */
				const float chance = q ? std::clamp(0.55f + (u.playerAttackWindup ? 0.25f : 0) +
					(u.playerPokeRecovery > 0 ? 0.15f : 0) - readyTime * 0.1f - Positive(in.observationAge) * 0.2f, 0.1f, 0.95f) :
					std::clamp(0.65f + (u.playerAttackCooldown > readyTime + c.releaseSeconds ? 0.3f : 0), 0.1f, 0.95f);
				const int damage = (std::max)(0, q ? in.qDamage : in.autoDamage);
				score.damageBenefit = chance * (std::min)(damage, u.playerHP);
				if (damage >= u.playerHP) damageWinChance = chance;
			}
			const float range = (std::max)(1.0f, u.attackRange);
			/** @details （詳細）最後の資源をほぼ確実に先取できる場合、勝敗確定後の硬直を危険として数えない。 */
			if (Acquires(c.action) && u.enemyResources >= 4 && score.resourceChance >= 0.95f)
				window = (std::min)(window, time);
			const float currentDistance = Distance(in.self, in.player), goalDistance = Distance(c.destination, in.player);
			if (c.action == Action::GuardResource)
			{
				const float control = Unit(1.0f - Distance(c.destination, in.resource) / (range * 1.5f));
				const float readiness = 1.0f / (1.0f + Positive(u.enemyAttackCooldown));
				score.positionBenefit = control * readiness * (0.15f + contest * 0.45f) *
					(u.playerResources >= 4 ? 2.0f : 1.0f);
			}
			if (c.action == Action::Retreat)
			{
				const float safetyGain = Unit((goalDistance - currentDistance) / range);
				score.positionBenefit = safetyGain * (currentDistance < range + 30 ? 0.65f : 0.1f);
				if (in.self.x < in.map.Left() && c.destination.x >= in.map.Left() && in.territoryPenaltyEnabled)
					score.positionBenefit += in.territoryDanger ? 1.5f : 0.4f;
			}
			/** @details （詳細）移動の始点・中点・終点で最も近い距離を使う簡易反撃見積もり。 */
			const float closest = (std::min)({ currentDistance, goalDistance, Distance((in.self + c.destination) * 0.5f, in.player) });
			const float playerApproach = Positive(closest - range) / (std::max)(1.0f, u.playerMoveSpeed);
			const float firstHit = (std::max)(Positive(u.playerAttackCooldown), playerApproach) + Positive(in.playerReleaseSeconds) +
				closest / (std::max)(1.0f, in.autoSpeed);
			float retaliation = firstHit <= window ? (std::min)(2.0f, 1.0f + (window - firstHit) /
				(std::max)(0.1f, in.playerAttackCycle)) : 0;
			if (c.action == Action::Retreat && goalDistance >= range + 15 && c.approachSeconds < firstHit) retaliation = 0;
			score.retaliationRisk = retaliation;
			score.territoryRisk = TerritoryLoss(in, c, window);
			score.expectedDamageTaken = score.retaliationRisk + score.territoryRisk;
			score.lethalRisk = score.expectedDamageTaken >= u.enemyHP;
			score.deathRisk = score.lethalRisk ? kVictoryBonus : 0;
			score.uncertainPath = !c.directPath;
			score.pathRisk = c.directPath ? 0 : 0.5f;
			/** @details （詳細）両取りで二つの勝利条件を満たしても、勝利は一回として保守的に評価する。 */
			score.victoryBenefit = kVictoryBonus * (std::max)(resourceWinChance, damageWinChance);
			score.benefit = score.resourceBenefit + score.damageBenefit + score.positionBenefit + score.victoryBenefit;
			score.risk = score.retaliationRisk + score.territoryRisk + score.deathRisk + score.pathRisk;
			score.timeCost = kTimeValue * time;
			score.qCost = q ? 0.15f + 0.04f * Positive(in.qReuseSeconds) : 0;
			score.total = score.benefit - score.risk - score.timeCost - score.qCost;
			if (!std::isfinite(score.total)) { score = Score{}; continue; }
			if (score.total > best) { best = score.total; result.bestIndex = static_cast<int>(i); }
		}
		return result;
	}
}
