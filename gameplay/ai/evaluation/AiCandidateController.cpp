/** @file
 * @brief （概要）比較・検証用の候補行動選択と制御。
 */
#include "AiCandidateController.h"
#include <algorithm>
#include <cmath>

namespace
{
	template<class T> const char* Utf8(const T* text) { return reinterpret_cast<const char*>(text); }
	/** @brief （概要）対象を追うための距離は地面上で測り、高低差を無視する。 */
	float DistanceXZ(Vector3 a, Vector3 b) { a.y = b.y = 0; return (a - b).Length(); }
}

void AiCandidateController::Reset()
{
	*this = AiCandidateController{};
}

AiCandidateController::Command AiCandidateController::Update(const AiDecisionDiagnostics::Input& input,
	const AiDecisionDiagnostics::Candidates& candidates, const AiSituationEvaluator::Result& evaluation,
	const Motion& motion, const Vector3& emergencyGoal, float dt, float holdSeconds,
	const AiPersonalitySelector::Result* personality)
{
	using namespace AiDecisionDiagnostics;
	Command command;
	command.destination = input.self;
	command.candidateIndex = m_selected;
	command.resourceGeneration = m_generation;
	m_remaining = (std::max)(0.0f, m_remaining - (std::max)(0.0f, dt));
	const bool emergency = input.territoryDanger || input.qThreat;
	const bool hadSelection = m_selected >= 0 && m_selected < static_cast<int>(candidates.size());
	const bool stale = hadSelection && candidates[m_selected].resourceTarget &&
		(m_generation != input.currentGeneration || (input.observed.resourceActive && !input.currentResourceActive));
	const bool invalid = !hadSelection || stale || candidates[m_selected].status == Status::Rejected ||
		!evaluation.scores[m_selected].eligible;
	const bool lethal = hadSelection && evaluation.scores[m_selected].lethalRisk;
	const bool damaged = m_hp >= 0 && m_hp != input.observed.enemyHP;
	m_hp = input.observed.enemyHP;

	/** @details （詳細）攻撃確定後は資源が消えても発射まで続ける。Qも予告した方向を変えず、ため・硬直を完了する。 */
	if (motion.committed || motion.qBusy)
	{
		m_wasBusy = true;
		m_remaining = 0;
		command.protectedMotion = true;
		command.reason = Utf8(u8"確定済み通常攻撃／Qのため・硬直を完了する");
		return command;
	}
	/** @details （詳細）攻撃前は対象消失・危険の発生時にだけ中止する。通常の点数の揺れだけでは途中で止めない。 */
	if (motion.preparing && !invalid && !emergency && !damaged && !(lethal && !m_wasLethal))
	{
		m_wasBusy = true;
		command.protectedMotion = true;
		command.reason = Utf8(u8"通常攻撃前を維持：確定前の射程判定は攻撃処理で継続");
		return command;
	}
	command.cancelPreparation = motion.preparing;
	/** @details （詳細）個性付き候補が現在の許容点差から外れたら維持を打ち切る。ただし上の攻撃前・確定動作の保護を先に通す。 */
	const bool outsidePersonalityBand = personality && hadSelection && !personality->rows[m_selected].allowed;
	const bool replan = invalid || outsidePersonalityBand || m_remaining <= 0 || m_wasBusy || damaged ||
		emergency || m_wasEmergency || (lethal && !m_wasLethal);
	m_wasBusy = false;
	m_wasEmergency = emergency;
	m_wasLethal = lethal;
	if (emergency)
	{
		m_selected = -1;
		m_remaining = 0;
		command.candidateIndex = -1;
		command.destination = emergencyGoal;
		command.reevaluated = true;
		command.reason = input.qThreat ? Utf8(u8"Q脅威：壁・陣地・通常射程を考慮して回避") : Utf8(u8"陣地ダメージが迫ったため安全圏へ帰還");
		return command;
	}
	if (replan)
	{
		m_selected = personality ? personality->selectedIndex : evaluation.bestIndex;
		if (m_selected < 0 || m_selected >= static_cast<int>(candidates.size()) ||
			candidates[m_selected].status == Status::Rejected || !evaluation.scores[m_selected].eligible) m_selected = -1;
		if (personality && m_selected >= 0 && !personality->rows[m_selected].allowed) m_selected = -1;
		m_generation = m_selected >= 0 ? candidates[m_selected].resourceGeneration : -1;
		m_remaining = (std::max)(0.0f, holdSeconds);
		command.reevaluated = true;
	}
	command.candidateIndex = m_selected;
	command.resourceGeneration = m_generation;
	command.reason = replan ? Utf8(u8"共通評価で再判断：利益－危険－時間－Q消費") : Utf8(u8"選択候補を維持：同じ候補の移動先・射線を更新");
	if (m_selected < 0)
	{
		command.reason = Utf8(u8"有効な候補なし：その場で待機して再判断");
		return command;
	}
	const auto& candidate = candidates[m_selected];
	command.destination = candidate.destination;
	command.direction = candidate.direction;
	const bool resourceValid = input.currentResourceActive && input.observed.resourceActive &&
		m_generation == input.currentGeneration;
	const bool normalResource = candidate.action == Action::AutoResource || candidate.action == Action::ApproachResource;
	command.attackResource = normalResource && resourceValid && motion.canAuto &&
		DistanceXZ(input.self, input.resource) <= input.observed.attackRange;
	command.attackPlayer = candidate.action == Action::AttackPlayer && motion.canAuto &&
		DistanceXZ(input.self, input.player) <= input.observed.attackRange;
	const bool q = candidate.action == Action::QResource || candidate.action == Action::QBoth || candidate.action == Action::QPlayer;
	command.startQ = q && motion.canQ && candidate.status == Status::Ready &&
		(!candidate.resourceTarget || resourceValid) && std::isfinite(candidate.direction.LengthSquared()) &&
		candidate.direction.LengthSquared() > 0.0001f;
	/** @details （詳細）射程内で発射を待つ時は古い移動経路を使わない。資源防衛は通常攻撃取得へ勝手に置き換えない。 */
	if ((normalResource && resourceValid && DistanceXZ(input.self, input.resource) <= input.observed.attackRange) ||
		(candidate.action == Action::AttackPlayer && DistanceXZ(input.self, input.player) <= input.observed.attackRange))
		command.destination = input.self;
	if (command.startQ) { m_remaining = 0; m_wasBusy = true; }
	return command;
}
