/** @file
 * @brief （概要）敵の移動・経路追従・通常攻撃と被ダメージの基底動作。
 */
#include "../../system/core/FrameRate.h"
#include	<cstdint>
#include	<cmath>
#include	"Enemy.h"
#include	"../../scene/BattleScene.h"
#include	"../../system/math/Transform.h"
#include	"../../system/core/CommonTypes.h"

void enemy::init() {

	//m_srt.pos = Vector3(0, 0, 0);
	m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);
	m_srt.rot = Vector3(0, 0, 0);

	// 持ち場保存
	m_homePosition = m_srt.pos;

	m_hpBar.SetSize(80.0f, 15.0f);
	m_hpBar.SetOffset(2.5f, -0.3f);
	m_hpBar.SetTexture(
		"assets/texture/HPBar_Back.png",
		"assets/texture/HPBar_Enemy_HP.png"
	);
	m_hpBar.init();
}

void enemy::ResetMatchState(const SRT& start)
{
	m_srt = start;
	m_move = Vector3::Zero;
	m_destrot = start.rot;
	m_path.clear();
	m_pathIndex = 0;
	m_repathTimer = 0.0f;
	m_state = EnemyState::Idle;
	m_attackReactionTimer = 0.0f;
	m_returnReactionTimer = 0.0f;
	m_lostTargetTimer = 0.0f;
	m_hitFlashActive = false;
	m_hitFlashTimer = 0.0f;
	m_hitReactionActive = false;
	m_hitReactionTimer = 0.0f;
	m_hitReactionStartPos = start.pos;
	m_hitReactionDirection = Vector3::Zero;
	m_mouseHover = false;
	m_selected = false;
	m_selectedTimer = 0.0f;
}
void enemy::update(uint64_t dt) {

	// 経路探索タイマー更新
	m_repathTimer -= dt / 1000000.0f;

	float dtSec = dt / 1000000.0f;
	float frameScale = dtSec * 65.0f;

	// 攻撃が当たった時の白いアウトライン
	if (m_hitFlashActive)
	{
		m_hitFlashTimer += dtSec;

		if (m_hitFlashTimer >= m_hitFlashDuration)
		{
			m_hitFlashActive = false;
		}
	}
	// 攻撃を受けた時のノックバック演出
	if (m_hitReactionActive)
	{
		m_hitReactionTimer += dtSec;

		float t = m_hitReactionTimer / m_hitReactionDuration;

		if (t >= 1.0f)
		{
			t = 1.0f;
			m_hitReactionActive = false;
		}

		// 0 → 1 → 0 になる
		// 最大まで後退してから元の位置へ戻る
		float reaction = std::sin(PI * t);

		m_srt.pos =
			m_hitReactionStartPos
			+ m_hitReactionDirection
			* (m_hitReactionDistance * reaction);

		// HPバーも移動後の位置に合わせる
		Vector3 hpBarPos = m_srt.pos;
		hpBarPos.y += 30.0f;

		m_hpBar.SetPosition(hpBarPos);

		// ノックバック中は通常のAI移動を止める
		return;
	}
	// クリックされた時のアウトライン
	UpdateSelectedOutline(dtSec);


	BattleScene* nowscene = (BattleScene*)m_ownerscene;

	SRT psrt = nowscene->getplayer()->getSRT();

	Vector3 playerPos = psrt.pos;
	Vector3 dir = playerPos - m_srt.pos;
	float distance = dir.Length();

	// 持ち場からの距離計算
	Vector3 homeDir = m_homePosition - m_srt.pos;
	float homeDistance = homeDir.Length();

	// Chase以外の状態では、攻撃への反応時間をリセットする
	// ボスの強制帰還などで、古いタイマーが残るのを防ぐ
	if (m_state != EnemyState::Chase)
	{
		m_attackReactionTimer = 0.0f;
	}
	// Return以外の状態では、帰還から再追跡するまでの時間をリセット
	if (m_state != EnemyState::Return)
	{
		m_returnReactionTimer = 0.0f;
	}

	switch (m_state)
	{
	case EnemyState::Idle:

		// プレイヤーを見つけたら追跡開始
		if (distance <= m_viewRange)
		{
			m_state = EnemyState::Chase;
			m_lostTargetTimer = m_lostTargetTime;
			m_repathTimer = 0.0f;  // 次フレームで経路探索
		}
		else
		{
			return;
		}

		break;

	case EnemyState::Chase:

		// 攻撃射程内に入ったら、反応ディレイを開始する
		if (distance <= m_attackRange)
		{
			// 通常の敵は0秒、ボスは設定された時間を使用する
			float reactionDelay = GetAttackReactionDelay();

			// ディレイが0秒なら、今までどおり即座に攻撃状態へ移行
			if (reactionDelay <= 0.0f)
			{
				m_attackReactionTimer = 0.0f;
				m_state = EnemyState::Attack;
			}
			else
			{
				// 射程内にいる時間を加算する
				m_attackReactionTimer += dtSec;

				// 一定時間、射程内にとどまったら攻撃状態へ移行
				if (m_attackReactionTimer >= reactionDelay)
				{
					m_attackReactionTimer = 0.0f;
					m_state = EnemyState::Attack;
				}
			}

			// 射程内にいる間は、従来どおりこのフレームのChase処理を終了
			break;
		}
		else
		{
			// 射程外に出たら反応時間をリセットする
			// いったん離れて再接近した場合、最初から計測し直す
			m_attackReactionTimer = 0.0f;
		}

		// 通常時
		if (!IsEnragedChasing() && !IsExecuteChasing())
		{
			if (distance <= m_viewRange)
			{
				m_lostTargetTimer = m_lostTargetTime;
			}
			else
			{
				m_lostTargetTimer -= dtSec;

				if (m_lostTargetTimer <= 0.0f)
				{
					if (homeDistance > m_returnDistance)
					{
						m_state = EnemyState::Return;
						m_repathTimer = 0.0f;

						OnStartReturn();
					}
					else
					{
						m_state = EnemyState::Idle;
					}

					return;
				}
			}
		}
		else
		{
			// ムキになっている、またはプレイヤーHPが半分以下なら
			// 視界外でも追跡を続ける
			m_lostTargetTimer = m_lostTargetTime;
		}

		break;

	case EnemyState::Attack:

		if (distance > m_attackRange && !IsAttackRecoveryActive())
		{
			m_state = EnemyState::Chase;
			m_repathTimer = 0.0f;
		}

		break;

	case EnemyState::Return:

		// 強制帰還中でなければ、プレイヤーを発見したとき
		// すぐには追跡へ戻らず、反応時間を計測する
		if (!IsForcedReturn() && distance <= m_viewRange)
		{
			float reactionDelay = GetReturnReactionDelay();

			// ディレイが0秒なら、従来どおり即座に追跡を再開
			if (reactionDelay <= 0.0f)
			{
				m_returnReactionTimer = 0.0f;

				m_state = EnemyState::Chase;
				m_lostTargetTimer = m_lostTargetTime;
				m_repathTimer = 0.0f;

				break;
			}

			// プレイヤーを発見している間だけ時間を加算
			m_returnReactionTimer += dtSec;

			// 一定時間が経過したら追跡を再開
			if (m_returnReactionTimer >= reactionDelay)
			{
				m_returnReactionTimer = 0.0f;

				m_state = EnemyState::Chase;
				m_lostTargetTimer = m_lostTargetTime;
				m_repathTimer = 0.0f;

				break;
			}
		}
		else
		{
			// プレイヤーを見失ったら、反応時間をリセット
			// 再び発見したときは最初から計測する
			m_returnReactionTimer = 0.0f;
		}

		// 持ち場に到着
		if (homeDistance < 20.0f)
		{
			m_state = EnemyState::Idle;
			m_path.clear();
			m_repathTimer = 0.0f;
			m_returnReactionTimer = 0.0f;

			OnEndReturn();
			break;
		}

		break;
	}

	// 見る方向を決定
	if (m_state == EnemyState::Attack && !IsRepositioning())
	{
		// プレイヤーを見る
		Vector3 dir = playerPos - m_srt.pos;

		if (dir.Length() > 0.001f)
		{
			m_destrot.y = std::atan2(-dir.x, -dir.z);
		}
	}
	else
	{
		// 進行方向を見る
		 // 移動中は進行方向を見る
		if (!m_path.empty() &&
			m_pathIndex < (int)m_path.size())
		{
			Vector3 dir = m_path[m_pathIndex] - m_srt.pos;

			if (dir.Length() > 0.001f)
			{
				m_destrot.y = std::atan2(-dir.x, -dir.z);
			}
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
	/** @brief （概要）旧敵処理を再利用した場合も、回転の速さを描画FPSに依存させない。 */
	m_srt.rot.y += diffrot * FrameRate::Blend(RATE_ROTATE_MODEL,dtSec);
	if (m_srt.rot.y > PI)
	{
		m_srt.rot.y -= PI * 2.0f;
	}
	if (m_srt.rot.y < -PI)
	{
		m_srt.rot.y += PI * 2.0f;
	}

	// 攻撃時は基本的に止まる
	// ただし、Attack中でも移動可能な敵は移動する
	if ((m_state == EnemyState::Attack && !CanMoveWhileAttacking()) || IsMovementLocked())
	{
		m_move = Vector3(0, 0, 0);
	}
	// 攻撃してないなら移動
	else
	{
		if (!m_path.empty())
		{
			Vector3 dir =
				m_path[m_pathIndex] - m_srt.pos;

			dir.y = 0;

			if (dir.Length() < 3.0f)
			{
				if (m_pathIndex < (int)m_path.size() - 1)
				{
					m_pathIndex++;
				}
				else
				{
					m_path.clear();
				}
			}
			else
			{
				dir.Normalize();

				m_move = dir * 0.8f;

				m_srt.pos += m_move * frameScale;
			}
		}
	}

	// 移動量に慣性をかける(減速率)
	m_move = m_move * std::pow(1.0f - RATE_MOVE_MODEL, frameScale);

	// HPバー更新
	Vector3 hpBarPos = m_srt.pos;
	hpBarPos.y += 30.0f;

	m_hpBar.SetPosition(hpBarPos);

}

void enemy::draw(uint64_t dt) {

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

void enemy::dispose() {

}

const GM31::GE::Collision::BoundingSphere& enemy::GetWorldBoundingSphere() const
{
	return m_worldBS;
}

GM31::GE::Collision::BoundingSphere enemy::GetPickBoundingSphere() const
{
	GM31::GE::Collision::BoundingSphere sphere;
	sphere.center = m_srt.pos;
	sphere.radius = 20.0f;      // 敵モデルに合わせる
	return sphere;
}

void enemy::Damage(int damage)
{
	if (IsDead())
	{
		return;
	}

	m_hp -= damage;

	if (m_hp <= 0)
	{
		m_hp = 0;
		Kill();
	}

	// HPBarに反映
	m_hpBar.SetHP(m_hp);
}

void enemy::Kill()
{
	Destroy();
}

bool enemy::IsDead() const
{
	return isDestroyed();
}

// ローカルBSを設定
void enemy::SetLocalBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs)
{
	m_localBS = bs;
}

// ローカルBSを取得
const GM31::GE::Collision::BoundingSphere& enemy::GetLocalBoundingSphere() const
{
	return m_localBS;
}

// ワールドBSを取得
void enemy::SetWorldBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs)
{
	m_worldBS = bs;
}

SRT enemy::getSRT() const
{
	return gameobject::getSRT();
}

void enemy::SetPath(const std::vector<Vector3>& path)
{
	m_move = Vector3::Zero;

	m_path = path;
	m_pathIndex = 0;

	if (m_path.size() >= 2)
	{
		m_pathIndex = 1;
	}
}

float enemy::GetCurrentSelectedOutlineWidth() const
{
	// 0.0 ～ 1.0
	float t = m_selectedTimer / m_selectedDuration;

	if (t > 1.0f)
	{
		t = 1.0f;
	}

	t = 1.0f - (1.0f - t) * (1.0f - t);

	// 最初は太く、時間経過で細くする
	float width =
		m_selectedOutlineWidth + (m_mouseHoverOutlineWidth - m_selectedOutlineWidth) * t;

	return width;
}

void enemy::StartHitReaction(const Vector3& attackDirection, const float& ReactionDistance)
{
	m_hitReactionActive = true;
	m_hitReactionTimer = 0.0f;

	m_hitReactionStartPos = m_srt.pos;

	// 押し出す距離
	m_hitReactionDistance = ReactionDistance;

	// 攻撃方向へ押し出す
	m_hitReactionDirection = attackDirection;

	float length = m_hitReactionDirection.Length();

	if (length > 0.001f)
	{
		m_hitReactionDirection /= length;
	}
	else
	{
		m_hitReactionDirection = Vector3(0, 0, 0);
	}
}
