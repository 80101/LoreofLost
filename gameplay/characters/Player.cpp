/** @file
 * @brief （概要）プレイヤーの移動・追跡・通常攻撃の準備から発射要求までの状態管理。
 */
#include "../../system/core/FrameRate.h"
#include	<cstdint>
#include	<cmath>
#include	<algorithm>
#include	<dinput.h>
#include	"Player.h"
#include	"../../system/core/CommonTypes.h"
#include	"../../system/input/InputManager.h"

void player::init() {

	m_srt.pos = Vector3(-100.0f, 0.0f, 0.0f);
	m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);
	m_srt.rot = Vector3(0, 0, 0);
	m_destination = m_srt.pos;
	m_maxHP = 100;
	m_hp = m_maxHP;

	// 次の通常攻撃を開始できるまでの残り秒数。
	m_attackCooldownTimer = 0.0f;
}
void player::update(uint64_t dt) {

    /** @details （詳細）入力時間はマイクロ秒。タイマーは秒、旧移動量は65fpsでの1回分として換算する。 */
	float delta = dt / 1000000.0f;
	if(m_spacingMatchMode)m_successBonus.Advance(delta);
	float frameScale = delta * 65.0f;

	//---------------------------------
	// 死亡中
	//---------------------------------
	if (m_dead)
	{
		return;
	}

	//---------------------------------
	// スタン
	//---------------------------------
	if (m_stun)
	{
		m_stunTimer -= delta;

		if (m_stunTimer <= 0.0f)
		{
			m_stun = false;
			m_stunTimer = 0.0f;
		}
		else
		{
			// 移動停止
			m_move = Vector3::Zero;
			m_isMove = false;

			// 攻撃停止
			m_requestAttack = false;

			return;
		}
	}


	// 通常攻撃クールダウン
	if (m_attackCooldownTimer > 0.0f)
	{
		m_attackCooldownTimer = (std::max)(0.0f, m_attackCooldownTimer - delta);
	}
	/** @details （詳細）3は準備→確定→後隙→待機を1更新で進めるための遷移上限。0.000001秒以下の残り時間を完了扱いにして浮動小数点の端数で遷移が止まるのを避ける。 */
	const auto advanceAttackPhase = [this, delta](float step)
	{
		float remaining = (std::max)(0.0f, step);
		for (int transition = 0; transition < 3; ++transition)
		{
			if (m_attackPhase == AttackPhase::Ready) break;
			if (m_attackPhase == AttackPhase::Windup && (!IsTargetInAttackRange(m_attackTarget) ||
                m_attackTarget->GetGeneration() != m_attackResourceGeneration))
			{
				m_attackPhase = AttackPhase::Ready;
				m_attackPhaseTimer = 0.0f;
				m_attackCooldownTimer = 0.0f;
				m_committedAttackTarget = nullptr;
				return;
			}
			const float consumed = (std::min)(remaining, (std::max)(0.0f, m_attackPhaseTimer));
			m_attackPhaseTimer = (std::max)(0.0f, m_attackPhaseTimer - consumed);
			remaining -= consumed;
			if (m_attackPhaseTimer > 0.000001f) break;
			if (m_attackPhase == AttackPhase::Windup)
			{
				m_attackPhase = AttackPhase::Committed;
				m_committedAttackTarget = m_attackTarget;
				m_attackPhaseTimer = m_activeCommitDuration;
			}
			else if (m_attackPhase == AttackPhase::Committed)
			{
				if (m_committedAttackTarget && !m_committedAttackTarget->IsDead() &&
                    m_committedAttackTarget->GetGeneration() == m_attackResourceGeneration)
				{
					m_attackReleaseOffset = delta - remaining;
					m_attackRequestTarget = m_committedAttackTarget;
					m_attackRequestBonusGeneration=m_attackBonusGeneration;
					m_requestAttack = true;
				}
				m_attackPhase = AttackPhase::Recovery;
				m_attackPhaseTimer = m_activeRecoveryDuration;
			}
			else
			{
				m_attackPhase = AttackPhase::Ready;
				m_attackPhaseTimer = 0.0f;
				/** @details （詳細）高速化で短くなった準備時間を次の攻撃周期へ流用せず、元の待ち時間を残す。 */
				if (m_spacingMatchMode && !m_attackBonusGeneration) m_attackCooldownTimer = 0.0f;
				break;
			}
			if (remaining <= 0.0f && m_attackPhaseTimer > 0.0f) break;
		}
	};
	advanceAttackPhase(delta);
	if (m_attackChasingTarget)
	{
		if (m_attackTarget == nullptr || m_attackTarget->IsDead())
		{
			ClearAttackTarget();
		}
		else if (IsTargetInAttackRange(m_attackTarget))
		{
			// 攻撃待ちの間も経路移動と残っている移動量を止める。
			StopDestination(m_srt.pos);
			if (m_attackPhase == AttackPhase::Ready && m_attackCooldownTimer <= 0.0f && !m_spacingActionLocked)
			{
				Vector3 dir = m_attackTarget->getPos() - m_srt.pos;
				dir.y = 0.0f;
				if (dir.LengthSquared() > 0.0f)
				{
					m_destrot.y = atan2f(-dir.x, -dir.z);
				}

				m_attackPhase = AttackPhase::Windup;
				m_attackResourceGeneration = m_attackTarget->GetGeneration();
				m_currentAttackCooldown = m_initialAttackCooldown;
				if (m_spacingMatchMode)
				{
					m_activePrepareDuration = m_currentAttackCooldown * m_attackPrepareRatio;
					m_activeCommitDuration = m_currentAttackCooldown * m_attackCommitRatio;
					m_activeRecoveryDuration = m_currentAttackCooldown - m_activePrepareDuration - m_activeCommitDuration;
				}
				else
				{
					m_activePrepareDuration = m_attackPrepareDuration;
					m_activeCommitDuration = m_attackCommitDuration;
					m_activeRecoveryDuration = m_attackRecoveryDuration;
				}
				/** @details （詳細）次に開始する一撃だけ準備・確定を短縮。進行中の攻撃と後隙・周期は変えない。 */
				m_attackBonusGeneration=m_spacingMatchMode ? m_successBonus.Generation() : 0;
				if(m_attackBonusGeneration) {
					m_activePrepareDuration/=m_successBonus.Multiplier();
					m_activeCommitDuration/=m_successBonus.Multiplier();
				}
				m_attackPhaseTimer = m_activePrepareDuration;
				m_attackCooldownTimer = m_currentAttackCooldown;
				++m_attackSequence;
			}
		}
	}

	// 着弾や対象の死亡では攻撃モーション・後隙を中断しない。
	advanceAttackPhase(0.0f);
	if (IsAttackWindup() || m_attackPhase == AttackPhase::Committed || m_spacingActionLocked)
	{
		StopDestination(m_srt.pos);
	}

	// ワールド座標　ビュー変換行列　プロジェクション行列　ビューポート変換行列　＝　スクリーン座標
	// ワールド座標が欲しいなら逆行列を掛ける
    /** @brief （概要）対戦の移動は経由点の残り距離を同じ更新内で次区間へ引き継ぐ。
     * @details （詳細）各経由点を正確に通り、経路完了後に移動量を重ねて加算しない。 */
    if(m_spacingMatchMode)
    {
        float remaining=(std::max)(0.0f,m_spacingMovementSpeed*delta);
        m_move=Vector3::Zero;
        while(m_isMove)
        {
            Vector3 direction=m_destination-m_srt.pos;direction.y=0;
            const float length=direction.Length();
            if(length>0 && remaining<=0) break;
            const float travel=(std::min)(remaining,length);
            if(length>0) { direction/=length; m_destrot.y=std::atan2(-direction.x,-direction.z); }
            if(length<=remaining) {m_srt.pos.x=m_destination.x;m_srt.pos.z=m_destination.z;}
            else {m_srt.pos+=direction*travel;}
            remaining=(std::max)(0.0f,remaining-travel);
            if(travel<length) break;
            if(!m_path.empty() && m_pathIndex<static_cast<int>(m_path.size())-1)
            {++m_pathIndex;SetDestination(m_path[m_pathIndex]);}
            else {m_isMove=false;m_path.clear();m_pathIndex=0;}
        }
    }
    else
	if (m_isMove)
	{
		Vector3 dir = m_destination - m_srt.pos;

		// 高さ方向には移動しない
		dir.y = 0.0f;

		float length = dir.Length();

		if (length <= (m_spacingMatchMode ? m_spacingMovementSpeed * delta : VALUE_MOVE_MODEL * frameScale))
		{
			m_srt.pos.x = m_destination.x;
			m_srt.pos.z = m_destination.z;
			if (m_spacingMatchMode) m_move = Vector3::Zero;

			if (!m_path.empty() &&
				m_pathIndex < (int)m_path.size() - 1)
			{
				m_pathIndex++;

				SetDestination(m_path[m_pathIndex]);
			}
			else
			{
				m_move = Vector3::Zero;
				m_isMove = false;

				m_path.clear();
				m_pathIndex = 0;

				// Movement order complete

			}
		}
		else
		{
			dir.Normalize();

			float radian = atan2f(-dir.x, -dir.z);
			m_destrot.y = radian;

			m_move = dir * (m_spacingMatchMode ? m_spacingMovementSpeed / 65.0f : VALUE_MOVE_MODEL);
		}
	}

	// 目標角度と現在角度との差分を求める
	float diffrot = m_destrot.y - m_srt.rot.y;
	if (diffrot > PI)
	{
		diffrot -= PI * 2.0f;
	}
	if (diffrot < -PI)
	{
		diffrot += PI * 2.0f;
	}

	// 比率計算
	/** @brief （概要）65fps時の振り向き速度を経過時間に変換する。 */
    m_srt.rot.y += diffrot * FrameRate::Blend(RATE_ROTATE_MODEL,delta);
	if (m_srt.rot.y > PI)
	{
		m_srt.rot.y -= PI * 2.0f;
	}
	if (m_srt.rot.y < -PI)
	{
		m_srt.rot.y += PI * 2.0f;
	}

    /** @brief （概要）キー回転も1秒あたりの角度へ換算する。目標を追い越す補間を重ねない。 */
    const int turn=(!m_gameplayInputBlocked && CInputManager::GetInstance().IsKeyPressed(DIK_LEFT) ? 1 : 0)-
        (!m_gameplayInputBlocked && CInputManager::GetInstance().IsKeyPressed(DIK_RIGHT) ? 1 : 0);
    if(turn) { m_srt.rot.y=std::remainder(m_srt.rot.y+turn*VALUE_ROTATE_MODEL*RATE_ROTATE_MODEL*frameScale,2*PI); m_destrot.y=m_srt.rot.y; }
	/// 位置移動
	m_srt.pos += m_move * frameScale;

	// 移動量に慣性をかける(減速率)
	m_move = m_move * std::pow(1.0f - RATE_MOVE_MODEL, frameScale);

}

void player::draw(uint64_t dt) {

	// 平行移動
	Matrix4x4 tmtx;
	tmtx = Matrix4x4::CreateTranslation(m_srt.pos.x, m_srt.pos.y, 0);

	// Z軸回転
	Matrix4x4 rmtx;
	rmtx = Matrix4x4::CreateRotationZ(m_srt.rot.z);

	// ピボット処理
	Matrix4x4 pivotmtx1;
	Matrix4x4 pivotmtx2;
	pivotmtx1 = Matrix4x4::CreateTranslation(-m_srt.pivot.x, -m_srt.pivot.y, 0);
	pivotmtx2 = Matrix4x4::CreateTranslation(m_srt.pivot.x, m_srt.pivot.y, 0);

	// 拡大縮小
	Matrix4x4 smtx;
	smtx = Matrix4x4::CreateScale(m_srt.scale.x, m_srt.scale.y, m_srt.scale.z);

	// 行列
	Matrix4x4 mtx = smtx * pivotmtx1 * rmtx * pivotmtx2 * tmtx;



}

void player::dispose() {

}

// プレイヤーの右クリックによる移動
void player::SetDestination(const Vector3& pos)
{
	if (!CanControl())
	{
		return;
	}

	// X,Zだけ目的地として使う
	m_destination.x = pos.x;
	m_destination.z = pos.z;

	// Yは現在の高さを維持
	m_destination.y = m_srt.pos.y;

	m_isMove = true;
}

void player::StopDestination(const Vector3& pos)
{
	m_destination = pos; // 目標地点
	m_isMove = false; // 移動停止
	m_move = Vector3::Zero;
}

// 攻撃開始
void player::StartAttack(DamageTarget* target)
{
	if (!CanControl() || target == nullptr || target->IsDead())
	{
		return;
	}

	m_attackTarget = target; // クリックした敵
	m_attackChasingTarget = true;     // // 攻撃のための移動開始

	// 普通の移動は止める
	//m_isMove = false;
}

// 対象だけを解除し、発射済みの攻撃・後隙と移動指示は維持する。
void player::ClearAttackTarget()
{
	m_attackTarget = nullptr;
	m_attackChasingTarget = false;
	if (m_attackPhase == AttackPhase::Windup)
	{
		m_attackPhase = AttackPhase::Ready;
		m_attackPhaseTimer = 0.0f;
		m_attackCooldownTimer = 0.0f;
	}
}

bool player::IsTargetInAttackRange(const DamageTarget* target) const
{
	if (target == nullptr || target->IsDead())
	{
		return false;
	}
	Vector3 offset = target->getPos() - m_srt.pos;
	offset.y = 0.0f;
	return offset.LengthSquared() <= m_attackRange * m_attackRange;
}

uint64_t player::GetAttackSequence() const
{
	return m_attackSequence;
}

DamageTarget* player::GetAttackTarget() const
{
	return m_attackTarget;
}

bool player::IsAttackRequest() const
{
	return m_requestAttack;
}

bool player::IsAttackWindup() const
{
	return m_attackPhase == AttackPhase::Windup || m_attackPhase == AttackPhase::Committed;
}

bool player::IsAttackCommitted() const { return m_attackPhase == AttackPhase::Committed; }

float player::GetAttackDrawProgress() const
{
	const float total = m_activePrepareDuration + m_activeCommitDuration;
	if (total <= 0.0f) return 1.0f;
	const float remaining = m_attackPhase == AttackPhase::Windup ? m_attackPhaseTimer + m_activeCommitDuration : m_attackPhaseTimer;
	return std::clamp(1.0f - remaining / total, 0.0f, 1.0f);
}

float player::GetAttackRecoilProgress() const
{
	return m_activeRecoveryDuration <= 0.0f ? 1.0f : std::clamp(1.0f - m_attackPhaseTimer / m_activeRecoveryDuration, 0.0f, 1.0f);
}

bool player::IsAttackRecovery() const
{
	return m_attackPhase == AttackPhase::Recovery;
}

bool player::IsMoving() const
{
	return m_isMove;
}

float player::GetAttackRecoveryTimeRemaining() const
{
	return (std::max)(m_attackPhaseTimer, m_attackCooldownTimer);
}

void player::ClearAttackRequest()
{
	m_requestAttack = false;
	m_attackRequestTarget = nullptr;
}

float player::GetAttackRange() const
{
	return m_attackRange;
}

// 攻撃中止
void player::StopAttack()
{
	m_attackTarget = nullptr;     // クリックしたターゲット
	m_attackChasingTarget = false; // 攻撃のための移動中か
	if (m_attackPhase != AttackPhase::Committed) m_requestAttack = false;       // 未処理の発射要求
	if (m_attackPhase == AttackPhase::Windup)
	{
		m_attackPhase = AttackPhase::Ready;
		m_attackPhaseTimer = 0.0f;
		m_attackCooldownTimer = 0.0f;
	}
}

// アタックムーブ開始
void player::SetPath(const std::vector<Vector3>& path)
{
	if (!CanControl())
	{
		return;
	}

	m_move = Vector3::Zero;
	m_isMove = false;

	m_path = path;
	m_pathIndex = 0;

	// 経路の最初のノード（現在位置のセル）をスキップして、次のノードから移動を開始する
	if (m_path.size() >= 2)
	{
		m_pathIndex = 1;
		SetDestination(m_path[1]);
	}
	else if (m_path.size() == 1)
	{
		m_pathIndex = 0;
		SetDestination(m_path[0]);
	}

}

void player::ConfigureSpacingMatch(int hp, float attackRange, float attackCycle)
{
	m_spacingMatchMode = true;
	m_maxHP = (std::max)(1, hp);
	m_hp = m_maxHP;
	m_attackRange = (std::max)(0.0f, attackRange);
	SetSpacingAttackCycle(attackCycle);
	m_attackCooldownTimer = 0.0f;
	m_attackPhase = AttackPhase::Ready;
	m_attackPhaseTimer = 0.0f;
	m_spacingActionLocked = false;
}

void player::ResetSpacingMatch(const SRT& start, int hp, float attackRange, float attackCycle)
{
	m_successBonus.Reset();m_attackBonusGeneration=m_attackRequestBonusGeneration=0;
	m_srt = start;
	m_destination = start.pos;
	m_destrot = start.rot;
	m_move = Vector3::Zero;
	m_isMove = false;
	m_path.clear();
	m_pathIndex = 0;
	m_dead = false;
	m_stun = false;
	m_stunTimer = 0.0f;
	m_attackTarget = nullptr;
	m_attackRequestTarget = nullptr;
	m_committedAttackTarget = nullptr;
	m_attackChasingTarget = false;
	m_requestAttack = false;
	m_attackSequence = 0;
	m_attackPhase = AttackPhase::Ready;
	m_attackPhaseTimer = 0.0f;
	m_attackCooldownTimer = 0.0f;
	m_spacingActionLocked = false;
	m_gameplayInputBlocked = false;
	ConfigureSpacingMatch(hp, attackRange, attackCycle);
	m_attackResourceGeneration = 0;
	m_attackReleaseOffset = 0.0f;
	m_currentAttackCooldown = m_initialAttackCooldown;
	m_activePrepareDuration = m_initialAttackCooldown * m_attackPrepareRatio;
	m_activeCommitDuration = m_initialAttackCooldown * m_attackCommitRatio;
	m_activeRecoveryDuration = m_initialAttackCooldown - m_activePrepareDuration - m_activeCommitDuration;
}
void player::SetSpacingAttackPhaseRatios(float prepare, float commit, float recovery)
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
void player::SetSpacingMovementSpeed(float speed)
{
	m_spacingMovementSpeed = (std::max)(0.0f, speed);
}

void player::SetSpacingAttackCycle(float attackCycle)
{
	const float cycle = (std::max)(0.05f, attackCycle);
	m_initialAttackCooldown = cycle;
	if (m_attackPhase == AttackPhase::Ready) m_currentAttackCooldown = cycle;
}

void player::SetSpacingAttackRange(float attackRange)
{
	m_attackRange = (std::max)(0.0f, attackRange);
}

void player::SetSpacingMaxHP(int hp)
{
	m_maxHP = (std::max)(1, hp);
	m_hp = (std::min)(m_hp, m_maxHP);
}
void player::SetFacingDirection(const Vector3& direction)
{
	if (direction.x * direction.x + direction.z * direction.z <= 0.000001f) return;
	const float yaw = std::atan2(-direction.x, -direction.z);
	m_srt.rot.y = yaw;
	m_destrot.y = yaw;
}
void player::SetSpacingActionLock(bool locked)
{
	m_spacingActionLocked = locked;
	if (locked)
	{
		StopDestination(m_srt.pos);
	}
}
void player::Damage(const int& damage)
{
	if (m_dead)
	{
		return;
	}

	m_hp -= damage;

	if (m_hp <= 0)
	{
		m_hp = 0;
		m_dead = true;

		// 念のため全行動停止
		StopAttack();
		m_isMove = false;
		m_move = Vector3::Zero;
	}
}

bool player::IsDead() const
{
	return m_dead;
}

void player::Stun(float time)
{
	if (m_dead)
	{
		return;
	}

	m_stun = true;
	m_stunTimer = time;

	// 行動停止
	m_move = Vector3::Zero;
	m_isMove = false;

	StopAttack();
}

bool player::IsStun() const
{
	return m_stun;
}

bool player::CanControl() const
{
	return !m_dead && !m_stun;
}

void player::Respawn(const Vector3& pos)
{
	m_dead = false;

	m_hp = m_maxHP;

	m_srt.pos = pos;

	m_move = Vector3::Zero;
	m_isMove = false;

	m_stun = false;
	m_stunTimer = 0.0f;

	StopAttack();

	m_path.clear();
	m_pathIndex = 0;
}
