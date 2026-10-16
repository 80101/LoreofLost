#include	<cstdint>
#include	<cmath>
#include	<algorithm>
#include	<dinput.h>
#include	"player.h"	
#include	"../system/commontypes.h"
#include	"../system/Inputmanager.h"	

void player::init() {

	m_srt.pos = Vector3(-440.0f, 0.0f, -590.0f);
	m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);
	m_srt.rot = Vector3(0, 0, 0);
	m_destination = m_srt.pos;
	m_maxHP = 100;
	m_hp = m_maxHP;

	// 攻撃速度
	m_attackCooldown = m_initialAttackCooldown;
	m_attackCooldownTimer = 0.0f;

	m_attackSpeedStack = 0;
	m_attackSpeedTimer = 0.0f;

	m_attackSpeedEffect.init();
}
void player::update(uint64_t dt) {

	float delta = dt / 1000000.0f;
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
	if (m_attackPhaseTimer > 0.0f && m_attackPhase != AttackPhase::Windup)
	{
		m_attackPhaseTimer = (std::max)(0.0f, m_attackPhaseTimer - delta);
	}

	// 攻撃速度アップの維持タイマー
	if (m_attackSpeedTimer > 0.0f)
	{
		m_attackSpeedTimer -= delta;

		if (m_attackSpeedTimer <= 0.0f)
		{
			m_attackSpeedTimer = 0.0f;

			// スタックをリセット
			m_attackSpeedStack = 0;

			// 攻撃速度を初期値に戻す
			m_attackCooldown = m_initialAttackCooldown;
		}

		m_attackSpeedEffect.update(delta);
	}

	// 攻撃のための移動中なら
	if (m_attackChasingTarget)
	{
		// ターゲットがいないなら攻撃中止
		if (m_attackTarget == nullptr ||
			m_attackTarget->IsDead())
		{
			m_attackChasingTarget = false;
			m_attackTarget = nullptr;
			if (m_attackPhase == AttackPhase::Windup)
			{
				m_attackPhase = AttackPhase::Ready;
				m_attackPhaseTimer = 0.0f;
			}
		}
		// ターゲットがいるなら
		else
		{
			Vector3 dir = m_attackTarget->getSRT().pos - m_srt.pos;

			// 敵とプレイヤーの距離
			float dist = dir.Length();

			// 距離が射程範囲内なら
			if (dist <= m_attackRange || m_attackPhase == AttackPhase::Windup)
			{
				if (m_attackPhase == AttackPhase::Windup)
				{
					m_attackPhaseTimer = (std::max)(0.0f, m_attackPhaseTimer - delta);
				}
				if (m_attackPhase == AttackPhase::Ready && m_attackCooldownTimer <= 0.0f)
				{
					// 敵の方向を見る
					dir.Normalize();

					float radian = atan2f(-dir.x, -dir.z);
					m_destrot.y = radian;

					m_attackPhase = AttackPhase::Windup;
					m_attackPhaseTimer = m_attackWindupDuration;

					// 攻撃速度スタックを増加
					if (m_attackSpeedStack < MAX_ATTACKSPEED_STACK)
					{
						m_attackSpeedStack++;
					}

					// スタック数から攻撃間隔を計算
					float stackRate = static_cast<float>(m_attackSpeedStack) /
						              static_cast<float>(MAX_ATTACKSPEED_STACK);

					// 初期攻撃間隔から最大攻撃速度時の攻撃間隔
					m_attackCooldown =	m_initialAttackCooldown + (m_maxAttackCooldown - m_initialAttackCooldown) * stackRate;

				}
				if (m_attackPhase == AttackPhase::Windup)
				{
					m_isMove = false;
					if (m_attackPhaseTimer <= 0.0f)
					{
						m_requestAttack = true;
						m_attackPhase = AttackPhase::Recovery;
						m_attackPhaseTimer = m_attackRecoveryDuration;
						m_attackCooldownTimer = m_attackCooldown;
						m_attackSpeedTimer = m_attackSpeedDuration;
					}
				}
				else if (m_attackPhase == AttackPhase::Recovery)
				{
					m_isMove = false;
					if (m_attackPhaseTimer <= 0.0f)
					{
						m_attackPhase = AttackPhase::Ready;
					}
				}
			}
			else
			{
				if (m_attackPhase == AttackPhase::Windup)
				{
					m_attackPhase = AttackPhase::Ready;
					m_attackPhaseTimer = 0.0f;
				}
				// WallSceneが経路更新するので何もしない
			}
		}
	}

	// ワールド座標　ビュー変換行列　プロジェクション行列　ビューポート変換行列　＝　スクリーン座標
	// ワールド座標が欲しいなら逆行列を掛ける
	if (m_isMove)
	{
		Vector3 dir = m_destination - m_srt.pos;

		// 高さ方向には移動しない
		dir.y = 0.0f;

		float length = dir.Length();

		if (length <= VALUE_MOVE_MODEL * frameScale)
		{
			m_srt.pos.x = m_destination.x;
			m_srt.pos.z = m_destination.z;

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

				// アタックムーブ終了
				if (m_attackMoveMode)
				{
					m_attackMoveMode = false;
				}
			}
		}
		else
		{
			dir.Normalize();

			float radian = atan2f(-dir.x, -dir.z);
			m_destrot.y = radian;

			m_move = dir * VALUE_MOVE_MODEL;
		}
	}

	if (CInputManager::GetInstance().IsKeyPressed(DIK_RIGHT))
	{// 左回転
		m_destrot.y = m_srt.rot.y - VALUE_ROTATE_MODEL;
		if (m_destrot.y < -PI)
		{
			m_destrot.y += PI * 2.0f;
		}
	}

	if (CInputManager::GetInstance().IsKeyPressed(DIK_LEFT))
	{// 右回転
		m_destrot.y = m_srt.rot.y + VALUE_ROTATE_MODEL;
		if (m_destrot.y > PI)
		{
			m_destrot.y -= PI * 2.0f;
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
	m_srt.rot.y += diffrot * RATE_ROTATE_MODEL;
	if (m_srt.rot.y > PI)
	{
		m_srt.rot.y -= PI * 2.0f;
	}
	if (m_srt.rot.y < -PI)
	{
		m_srt.rot.y += PI * 2.0f;
	}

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


	if (m_attackSpeedTimer > 0.0f)
	{
		Renderer::SetBlendState(BS_ALPHABLEND);

		m_attackSpeedEffect.draw(getPos(), m_attackSpeedStack);

		Renderer::SetBlendState(BS_ALPHABLEND);
	}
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

	if (m_attackPhase == AttackPhase::Recovery)
	{
		m_attackPhase = AttackPhase::Ready;
		m_attackPhaseTimer = 0.0f;
		m_attackChasingTarget = false;
		m_attackTarget = nullptr;
	}

	m_isMove = true;
}

void player::StopDestination(const Vector3& pos)
{
	m_destination = pos; // 目標地点
	m_isMove = false; // 移動停止 
}

// 攻撃開始
void player::StartAttack(DamageTarget* target)
{
	if (!CanControl())
	{
		return;
	}

	m_attackTarget = target; // クリックした敵
	m_attackChasingTarget = true;     // // 攻撃のための移動開始

	// 普通の移動は止める
	//m_isMove = false;
}

// ターゲット取得
DamageTarget* player::GetAttackTarget() const
{
	return m_attackTarget;
}

// 攻撃可能状態判定取得
bool player::IsAttackRequest() const
{
	return m_requestAttack;
}

// 攻撃終了後呼び出し 攻撃可能状態をfalse
void player::ClearAttackRequest()
{
	m_requestAttack = false;
}

// 射程範囲取得
float player::GetAttackRange() const
{
	return m_attackRange;
}

// 攻撃中止
void player::StopAttack()
{
	m_attackTarget = nullptr;     // クリックしたターゲット
	m_attackChasingTarget = false; // 攻撃のための移動中か
	m_requestAttack = false;       // 攻撃可能状態
	if (m_attackPhase == AttackPhase::Windup ||
		m_attackPhase == AttackPhase::Recovery)
	{
		m_attackPhase = AttackPhase::Ready;
		m_attackPhaseTimer = 0.0f;
	}
}

// アタックムーブ開始
void player::StartAttackMove(const Vector3& pos)
{
	if (!CanControl())
	{
		return;
	}

	m_attackMoveMode = true;
	m_attackMoveDestination = pos;
}

// アタックムーブフラグ取得
bool player::IsAttackMoveMode() const
{
	return m_attackMoveMode;
}

// Aキー＋左クリックした地点した座標取得
Vector3 player::GetAttackMoveDestination() const
{
	return m_attackMoveDestination;
}

// アタックムーブフラグをfalse
void player::StopAttackMove()
{
	m_attackTarget = nullptr;
	m_attackChasingTarget = false;
	m_requestAttack = false;
	m_attackPhase = AttackPhase::Ready;
	m_attackPhaseTimer = 0.0f;
}

void player::ForcedStopAttackMove()
{
	m_attackMoveMode = false;

	m_attackMoveDestination = Vector3(0, 0, 0);

	m_attackTarget = nullptr;
	m_attackChasingTarget = false;
	m_requestAttack = false;
	m_attackPhase = AttackPhase::Ready;
	m_attackPhaseTimer = 0.0f;
}

void player::AddRange(const float& range)
{
	m_attackRange += range;

	if (m_attackRange < 0)
	{
		m_attackRange = 0;
	}

	if (m_attackRange > 1000)
	{
		m_attackRange = 1000;
	}
}

void player::SetPath(const std::vector<Vector3>& path)
{
	if (!CanControl())
	{
		return;
	}

	m_move = Vector3::Zero;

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
		ForcedStopAttackMove();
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
	ForcedStopAttackMove();

	m_path.clear();
	m_pathIndex = 0;
}
