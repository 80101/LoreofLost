/** @file
 * @brief （概要）遅延観測・AI判断・移動攻撃への接続と診断記録。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../session/GameSession.h"

#include "../../scene/BattleScene.h"
#include "../battle/BattleGeometry.h"
#include "../../system/scene/SceneManager.h"
#include "../battle/MatchCombatRules.h"
#include "AiTacticalEvaluator.h"
#include "AiDodgePreference.h"
#include <array>
#include "../../ui/battle/BattleUiText.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
using BattleGeometry::DistanceXZ;
using BattleGeometry::UnitXZ;
using BattleGeometry::QSpawnPosition;
using BattleGeometry::SegmentDistanceXZ;
using BattleUiDetail::UiUtf8;

/** @brief （概要）遅延観測からAI判断を行い、移動・通常攻撃・Qへ接続する。 */
void BattleScene::UpdateEnemyAI(BossEnemy* boss, float dt)
{
	if (!boss || !m_player || m_spacingMatchEnded) return;
	/** @details （詳細）練習では通常AIの判断・移動・資源狙いを止める。通常間合い課題だけ実際の通常攻撃を許可し、Q課題は別途進める。 */
	if(m_practice.Active()){boss->SetPrototypePlan(boss->getPos(),m_practice.step==BattlePracticeState::Step::NormalSpacing&&m_practice.counterRemaining==0&&m_practice.successRemaining==0);boss->SetPrototypeResourceTarget(m_resource.getPos(),m_resource.GetGeneration(),false);return;}
	/** @details （詳細）開始前の選択は実行時だけ優先し、保存済みのAI切替や倍率には代入しない。 */
	const int selectedType=GameSession::Opponent().type;
	const bool selectedOpponent=GameSession::Campaign().directBattle && selectedType>=0 && selectedType<3;
	const bool behaviorEnabled=selectedOpponent || m_spacingSettings.aiBehaviorEnabled;
	const int behaviorType=selectedOpponent ? selectedType : m_spacingSettings.aiBehaviorType;
	const Vector3 enemyPosition = boss->getPos();
	m_aiTime += dt;
	m_aiIntentRemaining = (std::max)(0.0f, m_aiIntentRemaining - dt);
	// 観測履歴から少し前の情報を使う。入力を見た瞬間に反応するAIにしないため。
	m_aiObservations.push_back({m_aiTime, m_player->getPos(),
		m_player->GetAttackRecoveryTimeRemaining(), m_player->IsAttackWindup(), m_playerPoke.direction,
		m_playerPoke.windingUp ? (std::max)(0.1f, m_playerPoke.windupTimer) : 0.0f,
		m_playerPoke.recoveryTimer, m_playerPoke.castId,
		m_resource.getPos(), !m_resource.IsDead(), m_resourceTimer,
		m_resource.GetGeneration(), m_player->GetAttackTarget() == &m_resource, m_playerPoke.cooldownTimer});
	while (m_aiObservations.size() > 1 &&
		m_aiObservations[1].time <= m_aiTime - m_spacingSettings.aiReaction)
		m_aiObservations.pop_front();
	const AIObservation& observed = m_aiObservations.front();
	/** @details （詳細）相手の入力や最新位置を読まず、反応遅延済みの観測差分から追撃の機会を判定する。 */
	if (observed.time>m_aiLastObservedTime)
	{
		m_aiObservedVelocity=m_aiLastObservedTime>=0.0f ?
			(observed.playerPosition-m_aiLastObservedPosition)/(observed.time-m_aiLastObservedTime) : Vector3::Zero;
		m_aiLastObservedPosition=observed.playerPosition; m_aiLastObservedTime=observed.time;
	}
	const float distance = DistanceXZ(enemyPosition, observed.playerPosition);
	const bool inEnemyTerritory = enemyPosition.x < m_activeArenaMap.Left();
	const bool canAttack = boss->CanStartSpacingAttack() &&
		!m_enemyPoke.windingUp && m_enemyPoke.recoveryTimer <= 0.0f;
	const bool canPoke = boss->IsSpacingMatchReady() &&
		m_enemyPoke.cooldownTimer <= 0.0f && !m_enemyPoke.windingUp &&
		m_enemyPoke.recoveryTimer <= 0.0f;
	const float timeToHome = inEnemyTerritory
		? (m_activeArenaMap.Left() - enemyPosition.x) /
			(std::max)(1.0f, m_spacingSettings.enemyMoveSpeed) : 0.0f;
	const bool territoryDanger = m_spacingSettings.territoryPenaltyEnabled && inEnemyTerritory &&
		(m_enemyTerritoryClock.nextDamage >= 0.0 ? m_enemyTerritoryClock.nextDamage :
            m_spacingSettings.territoryGraceSeconds) - m_enemyTerritoryTimer <=
            timeToHome + m_spacingSettings.aiTerritorySafetySeconds;
	const bool playerInEnemyTerritory = observed.playerPosition.x >
		m_activeArenaMap.Right() + 25.0f;
	/** @details （詳細）中立地帯マップでは境界を越えた時点で自陣へ戻ったとみなす。 */
	const bool neutralMap = m_activeArenaMap.map == 1;
	const bool playerRetreatedHome = observed.playerPosition.x <
		m_activeArenaMap.Left() - (neutralMap ? 0.0f : 60.0f);
	const bool playerNearNeutralResource = neutralMap &&
		(observed.resourceActive || observed.resourceTimer < 1.1f) &&
		DistanceXZ(observed.playerPosition, observed.resourcePosition) <= m_spacingSettings.attackRange * 1.5f;
	const bool resourceBlocksPoke = observed.resourceActive &&
		DistanceXZ(enemyPosition, observed.resourcePosition) <= m_spacingSettings.attackRange &&
		distance > m_spacingSettings.attackRange + 55.0f;
    /** @details （詳細）回復は通常判断の追加候補。陣地からの緊急帰還・予告Qへの回避を優先し、個性倍率や保存値は書き換えない。 */
    boss->SetHealingFlowerTarget(nullptr);
    if(!territoryDanger && observed.pokeWindup<=0 && UpdateEnemyHealingPlan(*boss,dt))return;

	/** @details （詳細）Qの脅威を遅延観測から作り、緊急回避へ渡す。 */
	const Vector3 qEnd = observed.playerPosition + observed.pokeDirection * m_spacingSettings.qRange;
	const float qHitRadius = m_spacingSettings.qWidth + EnemyHitCapsule(*boss).radius + 12.0f;

	AiUtility::Context utilityContext;
	utilityContext.playerRetreating=m_aiObservedVelocity.Dot(UnitXZ(observed.playerPosition-enemyPosition))>10.0f;
	utilityContext.style = m_spacingSettings.aiStyle;
	utilityContext.distance = distance;
	utilityContext.attackRange = m_spacingSettings.attackRange;
	utilityContext.qRange = m_spacingSettings.qRange;
	utilityContext.resourceDistance = DistanceXZ(enemyPosition, observed.resourcePosition);
	utilityContext.playerResourceDistance = DistanceXZ(observed.playerPosition, observed.resourcePosition);
	utilityContext.enemyAttackCooldown = boss->GetSpacingAttackCooldown();
	utilityContext.playerAttackCooldown = observed.playerAttackCooldown;
	utilityContext.playerPokeRecovery = observed.pokeRecovery;
	utilityContext.enemyHP = boss->GetHP();
	utilityContext.playerHP = m_player->GetHP();
	utilityContext.enemyResources = m_enemyResources;
	utilityContext.playerResources = m_playerResources;
	utilityContext.canAttack = canAttack;
	utilityContext.canPoke = canPoke;
	utilityContext.resourceActive = observed.resourceActive;
	utilityContext.resourceSoon = observed.resourceTimer < 1.1f;
	utilityContext.enemyInEnemyTerritory = inEnemyTerritory;
	utilityContext.playerInEnemyTerritory = playerInEnemyTerritory;
	utilityContext.playerRetreatedHome = playerRetreatedHome;
	utilityContext.playerAttackWindup = observed.playerAttackWindup;
	utilityContext.resourceBlocksPoke = resourceBlocksPoke;
	utilityContext.playerTargetsResource = observed.playerTargetsResource;
	utilityContext.neutralMap = neutralMap;
	utilityContext.playerNearNeutralResource = playerNearNeutralResource;
	/** @details （詳細）資源を争う相手には、資源優先AIもQで進路を牽制できる。 */
	if (neutralMap && m_spacingSettings.aiStyle == 2 && playerNearNeutralResource)
		utilityContext.resourceBlocksPoke = false;
	/** @brief （概要）観測した位置に対して実際のQ判定を使い、資源単体と両取りの進路を調べる。 */
	const Vector3 playerQDirection = UnitXZ(observed.playerPosition - enemyPosition);
	const Vector3 resourceQDirection = UnitXZ(observed.resourcePosition - enemyPosition);
	Vector3 bothQDirection = resourceQDirection;
	auto observedPlayerCapsule = PlayerHitCapsule();
	const Vector3 observationOffset = observed.playerPosition - m_player->getPos();
	observedPlayerCapsule.startpoint += observationOffset;
	observedPlayerCapsule.endpoint += observationOffset;
	const auto resourceCapsule = GM31::GE::Collision::SetBoundingCapsule(
		observed.resourcePosition, observed.resourcePosition, m_resource.GetWorldBoundingSphere().radius);
	const auto testQ = [&](const Vector3& direction, bool& hitsPlayer, float& resourceFraction)
	{
		const Vector3 start = QSpawnPosition(enemyPosition, m_spacingSettings.enemyQSpawnOffset, direction);
		const Vector3 end = start + direction * m_spacingSettings.qRange;
		float playerFraction = 0.0f;
		hitsPlayer = MatchCombat::FirstContact(start, end, m_spacingSettings.qWidth, observedPlayerCapsule, playerFraction);
		return observed.resourceActive && MatchCombat::FirstContact(start, end,
			m_spacingSettings.qWidth, resourceCapsule, resourceFraction);
	};
	bool resourceRayHitsPlayer = false, playerRayHitsPlayer = false;
	float resourceFraction = 0.0f, playerRayResourceFraction = 0.0f;
	utilityContext.qCanHitResource = testQ(resourceQDirection, resourceRayHitsPlayer, resourceFraction);
	const bool playerRayHitsResource = testQ(playerQDirection, playerRayHitsPlayer, playerRayResourceFraction);
	utilityContext.qCanHitPlayer=playerRayHitsPlayer;
	utilityContext.qCanHitBoth = (utilityContext.qCanHitResource && resourceRayHitsPlayer) ||
		(playerRayHitsResource && playerRayHitsPlayer);
	if (playerRayHitsResource && playerRayHitsPlayer)
		bothQDirection = playerQDirection;
	utilityContext.enemyMoveSpeed = m_spacingSettings.enemyMoveSpeed;
	utilityContext.playerMoveSpeed = m_spacingSettings.playerMoveSpeed;
	const auto& phases = m_spacingSettings.enemyAttackPhases;
	const float phaseTotal = (std::max)(0.001f, phases.prepare + phases.commit + phases.recovery);
	const float cycle = inEnemyTerritory ? m_spacingSettings.enemyTerritoryAttackCycle : m_spacingSettings.enemyAttackCycle;
	utilityContext.enemyReleaseSeconds=cycle*(phases.prepare+phases.commit)/phaseTotal;
	/** @details （詳細）通常攻撃は接近・待ち時間・発射準備・飛行、Qはため・飛行で取得までを見積もる。 */
	utilityContext.autoResourceSeconds = (std::max)(utilityContext.enemyAttackCooldown,
		(std::max)(0.0f, utilityContext.resourceDistance - utilityContext.attackRange) /
		(std::max)(1.0f, utilityContext.enemyMoveSpeed)) + cycle * (phases.prepare + phases.commit) / phaseTotal +
		utilityContext.resourceDistance / (std::max)(1.0f, m_spacingSettings.autoProjectileSpeed);
	utilityContext.qResourceSeconds = GetQWindupDuration(true) + resourceFraction * m_spacingSettings.qRange /
		(std::max)(1.0f, m_spacingSettings.qProjectileSpeed);
	utilityContext.qExposureSeconds = GetQWindupDuration(true) + GetQRecoveryDuration();
	/** @details （詳細）同じ観測から共通評価の診断材料を作る。診断の点数は旧AIの操作へ渡さない。 */
	AiDecisionDiagnostics::Input diagnostic;
	diagnostic.observed = utilityContext;
	diagnostic.map = m_activeArenaMap;
	diagnostic.self = enemyPosition; diagnostic.player = observed.playerPosition; diagnostic.resource = observed.resourcePosition;
	diagnostic.time = m_aiTime; diagnostic.observationAge = m_aiTime - observed.time;
	diagnostic.resourceSpawnSeconds = observed.resourceTimer;
	diagnostic.autoReleaseSeconds = cycle * (phases.prepare + phases.commit) / phaseTotal;
	const auto& playerPhases = m_spacingSettings.playerAttackPhases;
	const float playerCycle = observed.playerPosition.x > m_activeArenaMap.Right() ?
		m_spacingSettings.enemyTerritoryAttackCycle : m_spacingSettings.attackCycle;
	diagnostic.playerReleaseSeconds = playerCycle * (playerPhases.prepare + playerPhases.commit) /
		(std::max)(0.001f, playerPhases.prepare + playerPhases.commit + playerPhases.recovery);
	diagnostic.autoSpeed = m_spacingSettings.autoProjectileSpeed;
	diagnostic.qWindupSeconds = GetQWindupDuration(true); diagnostic.qRecoverySeconds = GetQRecoveryDuration();
	diagnostic.qCooldownSeconds = m_enemyPoke.cooldownTimer; diagnostic.qSpeed = m_spacingSettings.qProjectileSpeed;
	diagnostic.playerQCooldownSeconds = observed.pokeCooldown; diagnostic.playerQWindupSeconds = observed.pokeWindup;
	diagnostic.playerAttackCycle = playerCycle;
	diagnostic.qReuseSeconds = m_spacingSettings.qCooldown;
	diagnostic.autoDamage = FieldCampaignState::kAttackDamage; diagnostic.qDamage = m_spacingSettings.qDamage;
	diagnostic.territoryPenaltyEnabled = m_spacingSettings.territoryPenaltyEnabled;
	diagnostic.territoryDamage = m_spacingSettings.territoryDamage;
	diagnostic.territoryGraceSeconds = m_spacingSettings.territoryGraceSeconds;
	diagnostic.territoryIntervalSeconds = static_cast<float>(m_enemyTerritoryClock.interval);
	diagnostic.qResourceFlightDistance = resourceFraction * m_spacingSettings.qRange;
	diagnostic.qBothFlightDistance = (playerRayHitsResource && playerRayHitsPlayer ? playerRayResourceFraction : resourceFraction) * m_spacingSettings.qRange;
	diagnostic.qResourceDirection = resourceQDirection; diagnostic.qBothDirection = bothQDirection;
	diagnostic.qPlayerLine = playerRayHitsPlayer;
	diagnostic.observedGeneration = observed.resourceGeneration; diagnostic.currentGeneration = m_resource.GetGeneration();
	diagnostic.currentResourceActive = !m_resource.IsDead();
	diagnostic.locked = boss->IsSpacingMatchWindup() || m_enemyPoke.windingUp || m_enemyPoke.recoveryTimer > 0;
	diagnostic.lockRemainingSeconds = boss->IsSpacingMatchWindup() ? boss->GetSpacingAttackDrawDuration() *
		(1.0f - boss->GetSpacingAttackDrawProgress()) :
		(m_enemyPoke.windingUp ? m_enemyPoke.windupTimer + GetQRecoveryDuration() : m_enemyPoke.recoveryTimer);
	diagnostic.bodyRadius = EnemyHitCapsule(*boss).radius;
	diagnostic.minZ = m_mapMinZ; diagnostic.maxZ = m_mapMaxZ;
	diagnostic.territoryDanger = territoryDanger;
	diagnostic.territorySecondsLeft = inEnemyTerritory ? static_cast<float>(
		(m_enemyTerritoryClock.nextDamage >= 0 ? m_enemyTerritoryClock.nextDamage : m_spacingSettings.territoryGraceSeconds) - m_enemyTerritoryTimer) : -1;
	/** @details （詳細）旧判断方式の緊急遷移を復元する。共通評価は後段で診断用にのみ計算する。 */
	AiStateMachine::Context aiContext;
	aiContext.territoryDanger = territoryDanger;
	aiContext.pokeThreatensEnemy = observed.pokeWindup > 0.0f && observed.pokeId != m_aiLastDodgedPoke &&
		SegmentDistanceXZ(enemyPosition, observed.playerPosition, qEnd) < qHitRadius;
	diagnostic.qThreat = aiContext.pokeThreatensEnemy;
	AiStateMachine::Decision transition = m_aiStateMachine.Evaluate(aiContext, m_aiStateMachine.GetState());
	/** @details （詳細）資源が消失した攻撃前だけ中止し、確定済みの攻撃と矢の世代判定は保護する。 */
	if (boss->IsSpacingAttackPreparing() && boss->IsSpacingResourceWindup() &&
		(m_resource.IsDead() || boss->GetResourceAttackGeneration() != m_resource.GetGeneration()))
		boss->CancelSpacingAttackPreparation();
	// UIへは「何を選んだか」と「緊急判断か点数比較か」を表示する。
	const auto reasonFor = [&observed](AiStateMachine::RuleId rule, MatchIntent state) -> const char*
	{
		using Rule = AiStateMachine::RuleId;
		if (rule == Rule::QThreat)
			return UiUtf8(u8"Qの進路・壁・陣地・通常攻撃射程を見て回避する");
		if (rule == Rule::TerritoryDanger)
			return UiUtf8(u8"敵陣の滞在ダメージが迫り、自陣へ戻る");
		switch (state)
		{
		case MatchIntent::Attack: return UiUtf8(u8"点数比較でプレイヤーへの攻撃を選択");
		case MatchIntent::Retreat: return UiUtf8(u8"点数比較で距離を取る行動を選択");
		case MatchIntent::Resource: return observed.resourceActive
			? UiUtf8(u8"点数比較で資源の取得を選択")
			: UiUtf8(u8"点数比較で資源出現位置の確保を選択");
		case MatchIntent::Poke: return UiUtf8(u8"点数比較でQの牽制を選択");
		case MatchIntent::ContestResource: return UiUtf8(u8"点数比較で資源付近の妨害位置を選択");
		default: return UiUtf8(u8"点数比較で自陣の防衛を選択");
		}
	};

	// 発射までの動作中は狙いを変えず、予告された方向と実際の攻撃を一致させる。
	if (boss->IsSpacingMatchWindup() || m_enemyPoke.windingUp ||
		m_enemyPoke.recoveryTimer > 0.0f)
	{
		boss->SetPrototypePlan(m_aiDestination, false);
		CaptureAiDiagnostics(diagnostic, UiUtf8(u8"動作固定中"), false);
		return;
	}
	if (territoryDanger) m_aiIntentRemaining = 0.0f;
	// Qの予告線に当たりそうなら、通常の行動判断より先に横へ避ける。
	/** @details （詳細）周囲16方向×2距離と現在位置を評価し、安全性が同程度なら画面左を選びやすくする。 */
	if (transition.rule == AiStateMachine::RuleId::QThreat)
	{
		const Vector3 end = qEnd;
		const float hitRadius = qHitRadius;
		m_aiLastDodgedPoke = observed.pokeId;
            /** @details （詳細）射線から離れる距離だけでなく、到達時間・壁・陣地・攻撃射程の従来評価を維持する。
             * カメラのビュー行列で左右を定義し、相手の向きやワールドX軸と画面左右を混同しない。 */
            const float bodyRadius = EnemyHitCapsule(*boss).radius;
            Vector3 best = enemyPosition;
            const auto dodgeView=m_camera.GetViewMatrix();
            /** @details （詳細）33は現在位置1点＋16方向×遠近2点の上限。方向間隔は22.5度、近距離は設定距離の半分。 */
            std::array<Vector3,33> positions{};
            std::array<AiDodgePreference::Candidate,33> candidates{};
            std::size_t candidateCount=0;
            const auto consider = [&](const Vector3& candidate)
            {
                if (candidate.x < m_mapMinX + bodyRadius || candidate.x > m_mapMaxX - bodyRadius ||
                    candidate.z < m_mapMinZ + bodyRadius || candidate.z > m_mapMaxZ - bodyRadius ||
                    !m_navigationGrid.IsLineWalkable(enemyPosition, candidate, bodyRadius)) return;
                const float travel = DistanceXZ(enemyPosition, candidate);
                const float seconds = travel / (std::max)(1.0f, m_spacingSettings.enemyMoveSpeed);
                const Vector3 reachable = enemyPosition + (candidate - enemyPosition) *
                    (std::min)(1.0f, (observed.pokeWindup + distance /
                        (std::max)(1.0f, m_spacingSettings.qProjectileSpeed)) / (std::max)(0.001f, seconds));
                const float clearance = SegmentDistanceXZ(reachable, observed.playerPosition, end);
                const float qPenetration=(std::max)(0.0f,hitRadius-clearance);
                const float territoryDepth=(std::max)(0.0f,m_activeArenaMap.Left()-candidate.x);
                /** @details （詳細）1000はQを避け切れない不足距離1単位あたりの罰点、0.1は移動距離1単位あたりのコスト。
                 * Qを避ける評価を移動の短さより強くする調整係数で、秒・確率ではない。 */
                float cost = qPenetration * 1000.0f + travel * 0.1f;
                if (candidate.x < m_activeArenaMap.Left())
                {
                    const float depth = m_activeArenaMap.Left() - candidate.x;
                    /** @details （詳細）depth/100は侵入深さを100ワールド単位で正規化する量。1は侵入直後からの基本罰点。
                     * 10000は既に陣地危険状態のとき、さらに侵入する候補へ加える無次元の強い罰点。 */
                    cost += m_spacingSettings.aiDodgeTerritoryPenalty * (1.0f + depth / 100.0f);
                    if (territoryDanger) cost += 10000.0f;
                }
                const float attackDepth = (std::max)(0.0f,
                    m_spacingSettings.attackRange - DistanceXZ(candidate, observed.playerPosition));
                cost += m_spacingSettings.aiDodgeAttackPenalty * attackDepth /
                    (std::max)(1.0f, m_spacingSettings.attackRange);
                /** @details （詳細）身体半径+10は回避後も再移動できる壁との余裕（ワールド単位）。
                 * 50は余裕不足への罰点で、直接の通行不可候補は上のIsLineWalkableですでに除外する。 */
                const bool nearWall=!m_navigationGrid.IsWalkable(candidate,bodyRadius+10.0f);
                if(nearWall)cost+=50.0f;
                const auto viewTravel=Vector3::TransformNormal(candidate-enemyPosition,dodgeView);
                const float leftward=travel>0 ? -viewTravel.x/travel : 0;
                positions[candidateCount]=candidate;
                candidates[candidateCount++]={cost,qPenetration,territoryDepth,nearWall,leftward};
            };
            consider(enemyPosition);
            for (int i = 0; i < 16; ++i)
            {
                const float angle = 2.0f * PI * i / 16.0f;
                const Vector3 direction(std::cos(angle), 0, std::sin(angle));
                consider(enemyPosition + direction * m_spacingSettings.aiDodgeDistance);
                consider(enemyPosition + direction * (m_spacingSettings.aiDodgeDistance * 0.5f));
            }
            const auto selected=AiDodgePreference::Select(candidates.data(),candidateCount);
            if(selected<candidateCount)best=positions[selected];
            m_aiDestination = best;
			m_aiStateMachine.SetState(MatchIntent::Dodge);
            /** @details （詳細）0.5秒は回避目的地を保持する最低戦闘時間。予告＋反応遅延から0.2秒を引いた値と大きい方を使う。 */
			m_aiIntentRemaining = (std::max)(0.5f,
				observed.pokeWindup + m_spacingSettings.aiReaction - 0.2f);
			m_aiReason = reasonFor(transition.rule, transition.state);
			boss->SetPrototypePlan(m_aiDestination, false);
			CaptureAiDiagnostics(diagnostic, UiUtf8(u8"緊急Q回避"), false);
			return;
	}
	if (m_aiStateMachine.GetState() == MatchIntent::Dodge && observed.pokeRecovery > 0.0f)
		m_aiIntentRemaining = 0.0f;
	const bool diagnosticReevaluated = m_aiIntentRemaining <= 0.0f && !territoryDanger;
	// 判断維持中は目的地を固定する。回避後や敵陣の危険時だけ早く再判断する。
	if (m_aiIntentRemaining <= 0.0f)
	{
		if (!territoryDanger)
		{
			// 緊急条件がない時だけ、通常行動を点数で比較する。
			const int aiStyle = std::clamp(m_spacingSettings.aiStyle, 0, 3);
			const AiUtility::Weights& weights = m_spacingSettings.aiUtilityWeights[aiStyle];
			m_aiUtilityResult = behaviorEnabled ?
				AiUtility::EvaluateBehavior(utilityContext,m_aiStateMachine.GetState(),m_spacingSettings.aiBehaviors[behaviorType]) :
				AiUtility::Evaluate(utilityContext, m_aiStateMachine.GetState(), weights);
			if (!behaviorEnabled && aiStyle == 3)
			{
				AiTacticalEvaluator::Context tactical;
				tactical.enemyMoveSpeed = m_spacingSettings.enemyMoveSpeed;
				tactical.playerMoveSpeed = m_spacingSettings.playerMoveSpeed;
				tactical.projectileSpeed = m_spacingSettings.autoProjectileSpeed;
				tactical.enemyPrepareSeconds = m_spacingSettings.enemyAttackCycle * m_spacingSettings.enemyAttackPhases.prepare;
				tactical.playerPrepareSeconds = m_spacingSettings.attackCycle * m_spacingSettings.playerAttackPhases.prepare;
				tactical.playerTargetsResource = observed.playerTargetsResource;
				tactical.territoryPenaltyEnabled = m_spacingSettings.territoryPenaltyEnabled;
				AiTacticalEvaluator::Apply(utilityContext, tactical, m_aiUtilityResult, weights);
			}
			m_aiUtilityHasResult = true;
			transition = m_aiStateMachine.Evaluate(aiContext, m_aiUtilityResult.choice);
		}
		m_aiStateMachine.SetState(transition.state);
		m_aiReason = reasonFor(transition.rule, transition.state);
		if (transition.startPoke)
		{
			// 射程外からの牽制は通常攻撃とは別の行動。方向をここで固定して予告する。
			m_enemyPoke.windingUp = true;
            m_enemyPoke.activeRecovery = GetQRecoveryDuration();
            m_enemyPoke.releaseOffset = dt;
			++m_enemyPoke.castId;
			m_enemyPoke.windupTimer = GetQWindupDuration(true);
			m_enemyPoke.releaseTiming = std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f);
			m_enemyPoke.windupDuration = m_enemyPoke.windupTimer;
			m_enemyPoke.cooldownTimer = (std::max)(0.0f, m_spacingSettings.qCooldown);
			/** @details （詳細）Q開始時の周期を固定し、設定変更中も円の進行率が飛ばないようにする。 */
			m_enemyPoke.cooldownDuration=m_enemyPoke.cooldownTimer;
			/** @details （詳細）採点した狙いをそのまま予告・発射へ渡し、ため中は変更しない。 */
			m_enemyPoke.direction = m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Both ? bothQDirection :
				(m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Resource ? resourceQDirection : playerQDirection);
			m_aiReason = m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Both ? UiUtf8(u8"Qで相手と資源の両取りを狙う") :
				(m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Resource ? UiUtf8(u8"通常攻撃との到達時間と危険を比較し、Qで資源を狙う") :
				 UiUtf8(u8"Qでプレイヤーを牽制する"));
			m_enemyPoke.start = QSpawnPosition(enemyPosition, m_spacingSettings.enemyQSpawnOffset, m_enemyPoke.direction);
			/** @details （詳細）ため動作を省くQでも発射方向へ向くよう、発動開始時点で姿勢を確定する。 */
			SRT enemyTransform = boss->getSRT();
			enemyTransform.rot.y = std::atan2(-m_enemyPoke.direction.x, -m_enemyPoke.direction.z);
			boss->setSRT(enemyTransform);
			m_aiIntentRemaining = m_enemyPoke.windupDuration;
			m_aiDestination = enemyPosition;
			boss->SetPrototypePlan(enemyPosition, false);
			CaptureAiDiagnostics(diagnostic, UiUtf8(u8"通常判断：Q開始"), true);
			return;
		}
		/** @details （詳細）六項目の個性と標準AIは固定の判断間隔を使う。他の比較タイプでは同じ周期の行動が続かないよう間隔を揺らす。 */
		const float timingVariation = behaviorEnabled || m_spacingSettings.aiStyle == 0 ? 1.0f :
			0.88f + 0.24f * (0.5f + 0.5f *
				std::sin(m_aiTime * 2.37f + static_cast<float>(m_spacingSettings.aiStyle)));
		m_aiIntentRemaining = (std::max)(0.0f, m_spacingSettings.aiCommitment * timingVariation);
		/** @details （詳細）六項目の個性では射程境界の変化を短い間隔で見直す。確定済みの動作は前段で保護する。 */
		if (behaviorEnabled) m_aiIntentRemaining=(std::min)(m_aiIntentRemaining,0.20f);
		const Vector3 away = UnitXZ(enemyPosition - observed.playerPosition);
		/** @details （詳細）相手の攻撃が使える間は射程の外へ、待ち時間中は資源に近い位置へ動く。 */
		const bool playerThreatReady = observed.playerAttackCooldown <= 0.12f;
		if (m_aiStateMachine.GetState() == MatchIntent::Retreat)
		{
			m_aiDestination = enemyPosition + away * m_spacingSettings.aiRetreatDistance;
			m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 55.0f,
				m_aiDestination.x);
			if (territoryDanger)
			{
				m_aiDestination.x = m_activeArenaMap.Left() + 55.0f;
				m_aiDestination.z = enemyPosition.z;
			}
			if (boss->GetSpacingAttackCooldown() > 0.0f)
				m_aiIntentRemaining = (std::min)(m_aiIntentRemaining, boss->GetSpacingAttackCooldown());
		}
		else if (m_aiStateMachine.GetState() == MatchIntent::Resource)
		{
			// 資源の中心ではなく射程内で止まる位置を目標にする。
			m_aiDestination = observed.resourcePosition +
				UnitXZ(enemyPosition - observed.resourcePosition) *
				(m_spacingSettings.attackRange * 0.68f);
			m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 25.0f,
				m_aiDestination.x);
		}
		else if (m_aiStateMachine.GetState() == MatchIntent::ContestResource)
		{
			/** @brief （概要）資源と取得を狙う相手の間に出て、攻撃できる位置を取る。 */
			m_aiDestination = observed.resourcePosition +
				UnitXZ(observed.playerPosition - observed.resourcePosition) * (m_spacingSettings.attackRange * 0.40f);
			if (m_spacingSettings.territoryPenaltyEnabled)
				m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 25.0f,
					m_aiDestination.x);
		}
		else
		{
			if (behaviorEnabled)
			{
				/** @details （詳細）遠い相手は追わず資源を撃てる位置へ戻る。接近中の相手には射程外で構え、反撃は攻撃状態で踏み込む。 */
				if(m_aiStateMachine.GetState()==MatchIntent::Defend)
				{
					if(distance>m_spacingSettings.attackRange+55.0f)
						m_aiDestination=observed.resourcePosition+UnitXZ(enemyPosition-observed.resourcePosition)*(m_spacingSettings.attackRange*0.85f);
					else
						m_aiDestination=observed.playerPosition+away*(m_spacingSettings.attackRange+16.0f);
					m_aiDestination.x=std::clamp(m_aiDestination.x,m_activeArenaMap.Left()+10.0f,m_mapMaxX-10.0f);
					m_aiDestination.z=std::clamp(m_aiDestination.z,m_mapMinZ+10.0f,m_mapMaxZ-10.0f);
				}
				else m_aiDestination=observed.playerPosition+away*(m_spacingSettings.attackRange-12.0f);
			}
			else
			{
			const float spacing = m_aiStateMachine.GetState() == MatchIntent::Defend && canPoke &&
				distance > m_spacingSettings.attackRange + 20.0f
				? (std::min)(m_spacingSettings.qRange - 40.0f,
					m_spacingSettings.attackRange + 60.0f)
				: m_spacingSettings.attackRange - 16.0f;
			m_aiDestination = observed.playerPosition + away * spacing;
			if (m_aiStateMachine.GetState() == MatchIntent::Defend)
				m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 25.0f,
					m_aiDestination.x);
			}
		}
		if (!behaviorEnabled && neutralMap && !territoryDanger &&
			(m_aiStateMachine.GetState() == MatchIntent::Defend ||
			 m_aiStateMachine.GetState() == MatchIntent::ContestResource ||
			 m_aiStateMachine.GetState() == MatchIntent::Resource))
		{
			/** @details （詳細）資源と相手を両方見ながら中立地帯内の目的地を決める。 */
			if ((observed.resourceActive || observed.resourceTimer < 1.1f) && !inEnemyTerritory)
			{
				const float standOff = m_spacingSettings.attackRange * 0.75f;
				m_aiDestination = observed.resourcePosition + UnitXZ(enemyPosition - observed.resourcePosition) * standOff;
				if (playerThreatReady && DistanceXZ(m_aiDestination, observed.playerPosition) < m_spacingSettings.attackRange + 15.0f)
					m_aiDestination = observed.playerPosition + UnitXZ(m_aiDestination - observed.playerPosition) *
						(m_spacingSettings.attackRange + 15.0f);
				m_aiDestination.x = std::clamp(m_aiDestination.x, m_activeArenaMap.Left() + 5.0f, m_mapMaxX - 10.0f);
				m_aiDestination.z = std::clamp(m_aiDestination.z, m_mapMinZ + 10.0f, m_mapMaxZ - 10.0f);
			}
		}
	}
	const bool attackPlayer = m_aiStateMachine.GetState() == MatchIntent::Attack ||
		(m_aiStateMachine.GetState() == MatchIntent::ContestResource && distance <= m_spacingSettings.attackRange + 10.0f) ||
		(m_aiStateMachine.GetState() == MatchIntent::Defend && !inEnemyTerritory &&
		 (!behaviorEnabled || AiUtility::CanCounter(utilityContext) || distance<m_spacingSettings.attackRange*0.65f));
	// 行動の意図と攻撃許可を渡し、移動・射程・発射はBoss側で処理する。
	boss->SetPrototypePlan(m_aiDestination, attackPlayer);
	CaptureAiDiagnostics(diagnostic, territoryDanger ? UiUtf8(u8"陣地から緊急帰還") :
		(diagnosticReevaluated ? UiUtf8(u8"通常判断：採点") : UiUtf8(u8"判断維持中")), diagnosticReevaluated);
}

/** @brief （概要）診断用の行動候補と候補地点の歩行可否を作る。 */
AiDecisionDiagnostics::Candidates BattleScene::BuildAiCandidates(const AiDecisionDiagnostics::Input& input)
{
	auto candidates = AiDecisionDiagnostics::Build(input);
	for (auto& candidate : candidates)
	{
		if ((candidate.destination - input.self).LengthSquared() < 0.01f) continue;
		candidate.goalWalkable = m_navigationGrid.IsWalkable(candidate.destination, input.bodyRadius);
		candidate.directPath = m_navigationGrid.IsLineWalkable(input.self, candidate.destination, input.bodyRadius);
		if (!candidate.goalWalkable)
		{
			candidate.status = AiDecisionDiagnostics::Status::Rejected;
			candidate.reasons |= AiDecisionDiagnostics::InvalidGoal;
		}
	}
	return candidates;
}

/** @brief （概要）実際の判断と参考評価を同じ観測時刻で記録する。 */
void BattleScene::CaptureAiDiagnostics(const AiDecisionDiagnostics::Input& input, const char* phase, bool evaluated)
{
	/** @details （詳細）通常判断は毎回記録し、維持中の記録は0.2秒間隔に抑える。 */
	if (!evaluated && !m_aiDiagnosticHistory.empty() && m_aiDiagnosticHistory.back().phase == phase &&
		input.time - m_aiDiagnosticHistory.back().input.time < 0.2f) return;
	AiDiagnosticFrame frame;
	frame.input = input;
	frame.candidates = BuildAiCandidates(input);
	frame.situation = AiSituationEvaluator::Evaluate(input, frame.candidates);
	/** @details （詳細）採点した時刻の旧AI結果だけを固定し、判断維持中の古い点数を新しい入力の結果と誤認しない。 */
	frame.legacyScoresCurrent = evaluated && m_aiUtilityHasResult;
	if (frame.legacyScoresCurrent) frame.legacyScores = m_aiUtilityResult;
	frame.actualState = m_aiStateMachine.GetState();
	frame.actualDestination = m_aiDestination;
	frame.phase = phase; frame.reason = m_aiReason;
	m_aiDiagnosticHistory.push_back(std::move(frame));
	if (m_aiDiagnosticHistory.size() > 64)
	{
		m_aiDiagnosticHistory.pop_front();
		if (m_aiDiagnosticHistoryIndex > 0) --m_aiDiagnosticHistoryIndex;
	}
}

