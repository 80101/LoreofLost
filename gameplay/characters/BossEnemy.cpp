/** @file
 * @brief （概要）対戦相手の行動指定・移動・通常攻撃と攻撃状態の管理。
 */
#include "../../system/core/FrameRate.h"
#include "BossEnemy.h"
#include "Player.h"
#include <algorithm>
#include <cmath>
#include	"../../system/core/RandomEngine.h"

BossEnemy::BossEnemy(IScene* scene) : enemy(scene)
{
}

void BossEnemy::init()
{
	enemy::init();

	m_maxHP = 1000;
	m_hp = m_maxHP;

	m_attackRange = 130.0f;

	m_viewRange = 160.0f;

	m_moveSpeed = 180.0f;
	m_repathInterval = 0.12f;

	// 視界外になってから追跡を続ける時間
	m_lostTargetTime = 0.5f;

	// 持ち場から離れたら帰還
	m_returnDistance = 20.0f;

	// HPBarをBossのHPに合わせる
	GetHPBar()->SetMaxHP(m_maxHP);
	GetHPBar()->SetHP(m_hp);
}

void BossEnemy::ResetSpacingMatch(const SRT& start, int hp, float range, float interval)
{
	ResetMatchState(start);
	m_dead = false;
	m_spacingSkillLocked = false;
	m_attackRequest = false;
	m_resourceAttackRequest = false;
    m_desiredFlowerTarget=m_firingFlowerTarget=m_flowerAttackRequest=nullptr;m_flowerRequestGeneration=0;
	m_prototypeAttackPlayer = false;
	m_prototypeAttackResource = false;
	m_prototypeFiringResource = false;
	m_prototypeResourceGeneration = 0;
	m_resourceAttackGeneration = 0;
	m_prototypeResourcePosition = Vector3::Zero;
	m_prototypeGoal = start.pos;
	m_attackTargetPosition = start.pos;
	m_attackPhase = AttackPhase::Ready;
	m_attackPhaseTimer = 0.0f;
	m_spacingAttackSequence = 0;
	m_spacingEscapeSequence = 0;
	m_spacingAttackPlayerStart = start.pos;
	m_respawnTimer = 0.0f;
	m_healAccumulator = 0.0f;
	m_enragedChaseTimer = 0.0f;
	m_executeChaseTimer = 0.0f;
	m_executeChaseStarted = false;
	m_forcedReturn = false;
	m_spawnMinionRequest = false;
	m_spawnMinionTimer = 0.0f;
	m_firstSpawnTimer = 5.0f;
	m_firstSpawn = true;
	m_spawnPosition = start.pos;
	SetHomePosition(start.pos);
	ConfigureSpacingMatch(hp, range, interval);
	m_activePrepareDuration = m_attackInterval * m_attackPrepareRatio;
	m_activeCommitDuration = m_attackInterval * m_attackCommitRatio;
	m_activeRecoveryDuration = m_attackInterval - m_activePrepareDuration - m_activeCommitDuration;
	ResetSpacing();
	GetHPBar()->SetPosition(start.pos + Vector3(0.0f, 60.0f, 0.0f));
}
void BossEnemy::SetSpacingAttackPhaseRatios(float prepare, float commit, float recovery)
{
    m_attackPrepareRatio = std::isfinite(prepare) ? (std::max)(0.0f, prepare) : 0.0f;
    m_attackCommitRatio = std::isfinite(commit) ? (std::max)(0.0f, commit) : 0.0f;
    m_attackRecoveryRatio = std::isfinite(recovery) ? (std::max)(0.0f, recovery) : 0.0f;
    const float total = m_attackPrepareRatio + m_attackCommitRatio + m_attackRecoveryRatio;
    if (total <= 0.00001f)
    {
        m_attackPrepareRatio = 0.30f;
        m_attackCommitRatio = 0.20f;
        m_attackRecoveryRatio = 0.50f;
    }
    else
    {
        m_attackPrepareRatio /= total;
        m_attackCommitRatio /= total;
        m_attackRecoveryRatio = 1.0f - m_attackPrepareRatio - m_attackCommitRatio;
    }
}
void BossEnemy::update(uint64_t delta)
{
	float dt = delta / 1000000.0f;
	if (m_spacingMatchMode)
	{
		UpdatePrototypeMatch(dt);
		return;
	}

	// 死亡中
	if (m_dead)
	{
		if (m_spacingMatchMode) return;
		m_respawnTimer -= dt;

		if (m_respawnTimer <= 0.0f)
		{
			m_dead = false;
			m_hp = m_maxHP;

			setPosition(m_spawnPosition);

			m_attackTimer = 0.0f;
			m_attackPhase = AttackPhase::Ready;
			m_attackPhaseTimer = 0.0f;
			m_attackRequest = false;
			ResetSpacing();
			m_forcedReturn = false;

			m_state = EnemyState::Idle;
		}

		return;
	}

	// ムキになって追跡する時間を減らす
	if (!m_spacingMatchMode && m_enragedChaseTimer > 0.0f)
	{
		m_enragedChaseTimer -= dt;

		if (m_enragedChaseTimer < 0.0f)
		{
			m_enragedChaseTimer = 0.0f;
		}
	}

	// プレイヤーが瀕死になった後の追撃時間を減らす
	if (!m_spacingMatchMode && m_executeChaseTimer > 0.0f)
	{
		m_executeChaseTimer -= dt;

		if (m_executeChaseTimer < 0.0f)
		{
			m_executeChaseTimer = 0.0f;
		}
	}

	// プレイヤーが視界内にいて、HPが半分以下なら追撃開始
	if (!m_spacingMatchMode && !m_executeChaseStarted &&
		m_player != nullptr)
	{
		Vector3 playerPos = m_player->getPos();
		Vector3 bossPos = getPos();

		Vector3 dir = playerPos - bossPos;
		float distance = dir.Length();

		if (distance <= m_viewRange &&
			m_player->GetHP() <= m_player->GetMaxHP() * 0.5f)
		{
			m_executeChaseStarted = true;
			m_executeChaseTimer = m_executeChaseTime;
		}
	}

	// 自分のHPが20%未満になったら帰還開始
	if (!m_spacingMatchMode && m_hp < m_maxHP * 0.2f &&
		m_state != EnemyState::Return)
	{
		m_forcedReturn = true;

		m_state = EnemyState::Return;
		m_repathTimer = 0.0f;

		OnStartReturn();
	}


	// enemy共通処理
	enemy::update(delta);

	// 帰還中ならHP回復
	if (m_state == EnemyState::Return && !m_spacingMatchMode)
	{
		m_healAccumulator += m_healHP * dt;

		int healAmount = static_cast<int>(m_healAccumulator);

		if (healAmount > 0)
		{
			m_hp += healAmount;
			m_healAccumulator -= healAmount;
		}

		if (m_hp > m_maxHP)
		{
			m_hp = m_maxHP;
		}

		// HPBarに反映
		GetHPBar()->SetHP(m_hp);
	}

	// ミニオン召喚
	if (!m_spacingMatchMode && m_firstSpawn)
	{
		m_firstSpawnTimer -= dt;

		if (m_firstSpawnTimer <= 0.0f)
		{
			m_spawnMinionRequest = true;

			m_firstSpawn = false;

			m_spawnMinionTimer =
				m_spawnMinionInterval;
		}
	}
	else if (!m_spacingMatchMode)
	{
		m_spawnMinionTimer -= dt;

		if (m_spawnMinionTimer <= 0.0f)
		{
			m_spawnMinionRequest = true;

			m_spawnMinionTimer = m_spawnMinionInterval;
		}
	}

	if (m_attackTimer > 0.0f)
	{
		m_attackTimer = (std::max)(0.0f, m_attackTimer - dt);
	}
	if (m_attackPhaseTimer > 0.0f)
	{
		m_attackPhaseTimer = (std::max)(0.0f, m_attackPhaseTimer - dt);
	}

	if (m_attackPhase == AttackPhase::Windup && m_state != EnemyState::Attack)
	{
		m_attackPhase = AttackPhase::Ready;
		m_attackPhaseTimer = 0.0f;
	}

	if (m_state == EnemyState::Attack && m_player != nullptr)
	{
		Vector3 toPlayer = m_player->getPos() - getPos();
		toPlayer.y = 0.0f;
		const float distance = toPlayer.Length();

		if (m_attackPhase == AttackPhase::Ready &&
			m_attackTimer <= 0.0f && distance <= m_attackRange)
		{
			m_attackPhase = AttackPhase::Windup;
			m_attackPhaseTimer = m_attackWindupDuration;
			m_attackTargetPosition = m_player->getPos();
		}
		else if (m_attackPhase == AttackPhase::Windup && m_attackPhaseTimer <= 0.0f)
		{
			m_attackRequest = true;
			m_attackPhase = AttackPhase::Recovery;
			m_attackPhaseTimer = m_attackRecoveryDuration;
			m_attackTimer = m_attackInterval;
		}
		else if (m_attackPhase == AttackPhase::Recovery && m_attackPhaseTimer <= 0.0f)
		{
			m_attackPhase = AttackPhase::Ready;
			if (!m_spacingActive)
			{
				BeginSpacingRetreat();
			}
		}

		if (m_attackPhase == AttackPhase::Windup)
		{
			SRT bossTransform = getSRT();
			Vector3 aimDirection = m_attackTargetPosition - bossTransform.pos;
			bossTransform.rot.y = std::atan2(-aimDirection.x, -aimDirection.z);
			setSRT(bossTransform);
		}
	}

	UpdateSpacingMovement(dt);
}

void BossEnemy::ResetSpacing()
{
	m_spacingAction = SpacingAction::None;
	m_spacingActionTimer = 0.0f;
	m_spacingActive = false;
	m_spacingPlayerWasHit = false;
	m_spacingObservationTimer = 0.0f;
	m_spacingRetreatCommitTimer = 0.0f;
	m_hasSpacingPlayerSample = m_player != nullptr;
	m_lastSpacingPlayerPosition = m_player != nullptr ? m_player->getPos() : Vector3();
	m_spacingRetreatStart = Vector3();
	m_spacingRetreatGoal = Vector3();
	m_spacingPursuitStart = Vector3();
}


void BossEnemy::BeginSpacingRetreat()
{
	if (m_player == nullptr || m_state == EnemyState::Return ||
		m_attackPhase != AttackPhase::Ready)
	{
		return;
	}

	m_spacingActive = true;
	m_spacingAction = SpacingAction::RetreatTell;
	m_spacingActionTimer = (std::max)(0.0f, m_spacingTuning.tellDuration);
	m_spacingPlayerWasHit = false;
	m_spacingObservationTimer = 0.0f;
	m_spacingRetreatCommitTimer = 0.0f;
	m_hasSpacingPlayerSample = true;
	m_lastSpacingPlayerPosition = m_player->getPos();
	m_spacingRetreatStart = getPos();

	Vector3 awayDirection = getPos() - m_player->getPos();
	awayDirection.y = 0.0f;
	if (awayDirection.Length() <= 0.001f)
	{
		awayDirection = Vector3(1.0f, 0.0f, 0.0f);
	}
	awayDirection.Normalize();
	m_spacingRetreatGoal = m_spacingRetreatStart +
		awayDirection * (std::max)(0.0f, m_spacingTuning.retreatMaxDistance);

	m_repathTimer = 0.0f;
}


void BossEnemy::BeginSpacingPursuit(bool showReversalTell)
{
	if (!m_spacingActive || m_player == nullptr ||
		m_state == EnemyState::Return || m_attackPhase != AttackPhase::Ready)
	{
		return;
	}

	m_spacingAction = showReversalTell ?
		SpacingAction::ReverseTell : SpacingAction::Pursue;
	m_spacingActionTimer = showReversalTell ?
		(std::max)(0.0f, m_spacingTuning.reverseTellDuration) :
		(std::max)(0.0f, m_spacingTuning.pursueMaxDuration);
	m_spacingPlayerWasHit = false;
	m_spacingObservationTimer = 0.0f;
	m_hasSpacingPlayerSample = true;
	m_lastSpacingPlayerPosition = m_player->getPos();
	if (!showReversalTell)
	{
		m_spacingPursuitStart = getPos();
	}
	m_repathTimer = 0.0f;
}


void BossEnemy::UpdateSpacingMovement(float dt)
{
	// Return and attack phases take priority over spacing.
	if (m_state == EnemyState::Return && !m_spacingMatchMode)
	{
		ResetSpacing();
		return;
	}
	if (m_attackPhase == AttackPhase::Windup ||
		m_attackPhase == AttackPhase::Recovery)
	{
		ResetSpacing();
		return;
	}
	if (m_player == nullptr)
	{
		return;
	}

	PlayerMovementIntent intent = PlayerMovementIntent::Neutral;
	m_spacingObservationTimer += dt;
	const float sampleInterval = (std::max)(0.01f,
		m_spacingTuning.movementSampleInterval);
	if (m_spacingObservationTimer >= sampleInterval)
	{
		if (m_hasSpacingPlayerSample)
		{
			Vector3 playerDelta = m_player->getPos() - m_lastSpacingPlayerPosition;
			playerDelta.y = 0.0f;
			Vector3 radialDirection = m_player->getPos() - getPos();
			radialDirection.y = 0.0f;
			if (radialDirection.Length() > 0.001f)
			{
				radialDirection.Normalize();
				const float radialMovement = playerDelta.x * radialDirection.x +
					playerDelta.z * radialDirection.z;
				const float threshold = (std::max)(0.0f,
					m_spacingTuning.movementThreshold);
				if (radialMovement >= threshold)
				{
					intent = PlayerMovementIntent::Retreating;
				}
				else if (radialMovement <= -threshold)
				{
					intent = PlayerMovementIntent::Approaching;
				}
			}
		}
		m_spacingObservationTimer = 0.0f;
		m_lastSpacingPlayerPosition = m_player->getPos();
		m_hasSpacingPlayerSample = true;
	}

	// In ordinary chase, only activate the spacing loop after the player
	// clearly moves away. This keeps neutral movement from changing baseline AI.
	if (!m_spacingActive)
	{
		if (m_state == EnemyState::Chase &&
			intent == PlayerMovementIntent::Retreating)
		{
			BeginSpacingPursuit(false);
		}
		return;
	}

	if (m_spacingAction == SpacingAction::RetreatTell)
	{
		if (m_spacingPlayerWasHit ||
			intent == PlayerMovementIntent::Approaching)
		{
			BeginSpacingPursuit();
		}
		else
		{
			m_spacingActionTimer -= dt;
			if (m_spacingActionTimer <= 0.0f)
			{
				m_spacingAction = SpacingAction::Retreat;
				m_spacingActionTimer = (std::max)(0.0f,
					m_spacingTuning.retreatMaxDuration);
				m_spacingRetreatCommitTimer = (std::max)(0.0f,
					m_spacingTuning.retreatCommitDuration);
				m_repathTimer = 0.0f;
			}
		}
	}
	else if (m_spacingAction == SpacingAction::ReverseTell)
	{
		m_spacingActionTimer -= dt;
		if (m_spacingActionTimer <= 0.0f)
		{
			m_spacingAction = SpacingAction::Pursue;
			m_spacingActionTimer = (std::max)(0.0f,
				m_spacingTuning.pursueMaxDuration);
			m_spacingPursuitStart = getPos();
			m_repathTimer = 0.0f;
		}
	}
	else if (m_spacingAction == SpacingAction::Retreat ||
		m_spacingAction == SpacingAction::RetreatHold)
	{
		m_spacingRetreatCommitTimer = (std::max)(0.0f,
			m_spacingRetreatCommitTimer - dt);
		if (m_spacingPlayerWasHit ||
			intent == PlayerMovementIntent::Approaching ||
			(intent == PlayerMovementIntent::Retreating &&
			 m_spacingRetreatCommitTimer <= 0.0f))
		{
			BeginSpacingPursuit();
		}
		else if (m_spacingAction == SpacingAction::Retreat)
		{
			m_spacingActionTimer -= dt;
			Vector3 traveled = getPos() - m_spacingRetreatStart;
			traveled.y = 0.0f;
			const float maxDistance = (std::max)(0.0f,
				m_spacingTuning.retreatMaxDistance);
			if (m_spacingActionTimer <= 0.0f || traveled.Length() >= maxDistance)
			{
				m_spacingAction = SpacingAction::RetreatHold;
				m_spacingActionTimer = 0.0f;
				m_repathTimer = 0.0f;
			}
		}
	}
	else if (m_spacingAction == SpacingAction::Pursue)
	{
		m_spacingActionTimer -= dt;
		Vector3 pursued = getPos() - m_spacingPursuitStart;
		pursued.y = 0.0f;
		if (m_spacingActionTimer <= 0.0f ||
			pursued.Length() >= (std::max)(0.0f,
				m_spacingTuning.pursueMaxDistance))
		{
			BeginSpacingRetreat();
		}
	}

	if (m_spacingAction == SpacingAction::RetreatTell ||
		m_spacingAction == SpacingAction::ReverseTell)
	{
		Vector3 facing = m_spacingAction == SpacingAction::RetreatTell ?
			getPos() - m_player->getPos() : m_player->getPos() - getPos();
		facing.y = 0.0f;
		if (facing.Length() > 0.001f)
		{
			SRT transform = getSRT();
			transform.rot.y = std::atan2(-facing.x, -facing.z);
			setSRT(transform);
		}
	}
}


Vector3 BossEnemy::GetSpacingMovementGoal() const
{
	if (m_spacingMatchMode) return m_prototypeGoal;
	if (m_player == nullptr || !m_spacingActive ||
		m_state == EnemyState::Return)
	{
		return m_player != nullptr ? m_player->getPos() : getPos();
	}

	if (m_spacingAction == SpacingAction::Retreat)
	{
		return m_spacingRetreatGoal;
	}
	if (m_spacingAction == SpacingAction::RetreatTell ||
		m_spacingAction == SpacingAction::RetreatHold ||
		m_spacingAction == SpacingAction::ReverseTell)
	{
		return getPos();
	}
	return m_player->getPos();
}
void BossEnemy::Damage(int damage)
{
	if (m_dead)
	{
		return;
	}

	m_hp -= damage;

	if (m_spacingActive &&
		(m_spacingAction == SpacingAction::RetreatTell ||
		 m_spacingAction == SpacingAction::Retreat ||
		 m_spacingAction == SpacingAction::RetreatHold))
	{
		m_spacingPlayerWasHit = true;
	}

	// ダメージを受けたので「ムキになって追う」
	RandomEngine rnd;

	if (!m_spacingMatchMode)
	{
			m_enragedChaseTimer = static_cast<float>( rnd.uniformReal( m_enragedChaseMin, m_enragedChaseMax ) );
	}

	if (m_hp <= 0)
	{
		m_hp = 0;

		m_dead = true;

		m_respawnTimer = m_spacingMatchMode ? 0.0f : m_respawnTime;
	}

	// HPBarに反映
	GetHPBar()->SetHP(m_hp);
}

void BossEnemy::UpdatePrototypeMatch(float dt)
{
    if (m_dead) return;
    UpdateSelectedOutline(dt);
    m_repathTimer -= dt;
    m_attackTimer = (std::max)(0.0f, m_attackTimer - dt);
    if (m_hitFlashActive)
    {
        m_hitFlashTimer += dt;
        if (m_hitFlashTimer >= m_hitFlashDuration) m_hitFlashActive = false;
    }
    if (m_hitReactionActive)
    {
        m_hitReactionTimer += dt;
        if (m_hitReactionTimer >= m_hitReactionDuration) m_hitReactionActive = false;
    }
    /** @details （詳細）3は準備・確定・後隙の遷移上限、0.000001は残り時間を完了とみなす秒数。方向と移動量の比較に用いる0.001は積の閾値で、距離そのものではない。 */
    const auto advanceAttackPhase = [this, dt](float step)
    {
        float remaining = (std::max)(0.0f, step);
        for (int transition = 0; transition < 3; ++transition)
        {
            if (m_attackPhase == AttackPhase::Ready) break;
            if (m_attackPhase == AttackPhase::Windup)
            {
                const Vector3 target = m_firingFlowerTarget ? m_firingFlowerTarget->getPos() :
                    (m_prototypeFiringResource ? m_prototypeResourcePosition : m_player->getPos());
                Vector3 offset = target - getPos();
                offset.y = 0.0f;
                if (offset.LengthSquared() > m_attackRange * m_attackRange ||
                    (m_prototypeFiringResource && m_resourceAttackGeneration != m_prototypeResourceGeneration) ||
                    (m_firingFlowerTarget && (m_firingFlowerTarget->IsDead() || m_firingFlowerTarget->GetGeneration()!=m_resourceAttackGeneration)))
                {
                    /** @details （詳細）実際の射程外中止だけを通知する。確定済み攻撃・資源世代切替・敵自身の退避は成功に数えない。 */
                    const Vector3 escaped=m_player->getPos()-m_spacingAttackPlayerStart;
                    if (!m_prototypeFiringResource && !m_firingFlowerTarget && !m_player->IsDead() &&
                        offset.LengthSquared()>m_attackRange*m_attackRange &&
                        escaped.x*offset.x+escaped.z*offset.z>0.001f)
                        ++m_spacingEscapeSequence;
                    m_attackPhase = AttackPhase::Ready;
                    m_attackPhaseTimer = 0.0f;
                    m_attackTimer = 0.0f;
                    return;
                }
            }
            const float consumed = (std::min)(remaining, (std::max)(0.0f, m_attackPhaseTimer));
            m_attackPhaseTimer = (std::max)(0.0f, m_attackPhaseTimer - consumed);
            remaining -= consumed;
            if (m_attackPhaseTimer > 0.000001f) break;
            if (m_attackPhase == AttackPhase::Windup)
            {
                m_attackTargetPosition = m_firingFlowerTarget ? m_firingFlowerTarget->getPos() :
                    (m_prototypeFiringResource ? m_prototypeResourcePosition : m_player->getPos());
                m_attackPhase = AttackPhase::Committed;
                m_attackPhaseTimer = m_activeCommitDuration;
            }
            else if (m_attackPhase == AttackPhase::Committed)
            {
                m_attackReleaseOffset = dt - remaining;
                if(m_firingFlowerTarget) {m_flowerAttackRequest=m_firingFlowerTarget;m_flowerRequestGeneration=m_resourceAttackGeneration;}
                else if (m_prototypeFiringResource) m_resourceAttackRequest = true;
                else m_attackRequest = true;
                m_attackPhase = AttackPhase::Recovery;
                m_attackPhaseTimer = m_activeRecoveryDuration;
            }
            else
            {
                m_attackPhase = AttackPhase::Ready;
                m_attackPhaseTimer = 0.0f;
                m_attackTimer = 0.0f;
                break;
            }
            if (remaining <= 0.0f && m_attackPhaseTimer > 0.0f) break;
        }
    };
    advanceAttackPhase(dt);
    if (m_attackPhase == AttackPhase::Ready && !m_spacingSkillLocked &&
        (m_prototypeAttackPlayer || m_prototypeAttackResource || (m_desiredFlowerTarget && !m_desiredFlowerTarget->IsDead())) && m_attackTimer <= 0.0f &&
        m_player != nullptr && !m_player->IsDead())
    {
        DamageTarget* flower=m_desiredFlowerTarget && !m_desiredFlowerTarget->IsDead() ? m_desiredFlowerTarget : nullptr;
        const bool resourceAttack = !flower && m_prototypeAttackResource && !m_prototypeAttackPlayer;
        const Vector3 target = flower ? flower->getPos() : (resourceAttack ? m_prototypeResourcePosition : m_player->getPos());
        Vector3 towardTarget = target - getPos();
        towardTarget.y = 0.0f;
        if (towardTarget.LengthSquared() <= m_attackRange * m_attackRange)
        {
            const float cycle = (std::max)(0.05f, m_attackInterval);
            m_activePrepareDuration = cycle * m_attackPrepareRatio;
            m_activeCommitDuration = cycle * m_attackCommitRatio;
            m_activeRecoveryDuration = cycle - m_activePrepareDuration - m_activeCommitDuration;
            m_attackPhase = AttackPhase::Windup;
            m_attackPhaseTimer = m_activePrepareDuration;
            m_attackTimer = cycle;
            ++m_spacingAttackSequence;
            m_attackTargetPosition = target;
            m_prototypeFiringResource = resourceAttack;
            m_firingFlowerTarget=flower;
            m_spacingAttackPlayerStart=m_player->getPos();
            m_resourceAttackGeneration = flower ? flower->GetGeneration() : m_prototypeResourceGeneration;
            advanceAttackPhase(0.0f);
        }
    }
    if (!m_spacingSkillLocked && m_attackPhase != AttackPhase::Windup && m_attackPhase != AttackPhase::Committed &&
        !m_path.empty() && m_pathIndex < static_cast<int>(m_path.size()))
    {
        /** @brief （概要）経由点通過で余った距離を次へ渡し、FPSによる通過待ちをなくす。 */
        float remaining=(std::max)(0.0f,m_moveSpeed*dt);
        while(!m_path.empty() && m_pathIndex<static_cast<int>(m_path.size()))
        {
            SRT transform=getSRT();
            Vector3 direction=m_path[m_pathIndex]-transform.pos;direction.y=0;
            const float length=direction.Length();
            if(length>0 && remaining<=0) break;
            const float travel=(std::min)(remaining,length);
            if(length>0) {direction/=length;transform.rot.y=std::atan2(-direction.x,-direction.z);}
            if(length<=remaining) {transform.pos.x=m_path[m_pathIndex].x;transform.pos.z=m_path[m_pathIndex].z;}
            else transform.pos+=direction*travel;
            setSRT(transform);
            remaining=(std::max)(0.0f,remaining-travel);
            if(travel<length) break;
            if(m_pathIndex+1<static_cast<int>(m_path.size())) ++m_pathIndex;
            else m_path.clear();
        }
    }
    if (m_attackPhase == AttackPhase::Windup || m_attackPhase == AttackPhase::Committed)
    {
        Vector3 aim = m_attackTargetPosition - getPos();
        aim.y = 0.0f;
        if (aim.LengthSquared() > 0.001f)
        {
            SRT transform = getSRT();
            transform.rot.y = std::atan2(-aim.x, -aim.z);
            setSRT(transform);
        }
    }
    GetHPBar()->SetPosition(getPos() + Vector3(0.0f, 60.0f, 0.0f));
}
