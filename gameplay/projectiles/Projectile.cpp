/** @file
 * @brief （概要）指定した対象へ進むプレイヤー側の飛翔体。
 */

#include "Projectile.h"
#include "../characters/Player.h"
#include "../battle/MatchCombatRules.h"

void projectile::init()
{
    m_srt.pos = Vector3(0, 0, 0);
    m_srt.scale = Vector3(3.0f, 3.0f, 3.0f);
    m_srt.rot = Vector3(0, 0, 0);
}

void projectile::update(uint64_t dt)
{
    if (m_dead) return;
    const float seconds = dt / 1000000.0f;
    m_previousPosition = m_srt.pos;
    if (m_target)
    {
        if (m_target->IsDead() || m_target->GetGeneration() != m_targetGeneration) { Kill(); return; }
        m_targetPos = m_target->getPos() + Vector3(0, m_aimHeight, 0);
    }
    else if (m_playerTarget)
    {
        if (m_playerTarget->IsDead()) { Kill(); return; }
        m_targetPos = m_playerTarget->getPos() + Vector3(0, m_aimHeight, 0);
    }
    m_targetPos = MatchCombat::AimInside(m_aimCapsule, m_targetPos);
    Vector3 dir = m_targetPos - m_srt.pos;

    // 残り距離
    float dist = dir.Length();

    // 目的地に到着したら消える
    if (dist <= 0.001f)
    {
        m_arrived = true;
        return;
    }
    const float moveDistance = dist < m_speed * seconds ? dist : m_speed * seconds;

    // 進行方向に正規化
    dir.Normalize();

    // 攻撃方向を保存
    m_direction = dir;

    // 矢の向きを敵の方向へ
    float radian = atan2f(-dir.x, -dir.z);
    m_srt.rot.y = radian - PI * 0.5f;

    // 移動
    m_srt.pos += dir * moveDistance;

    // バウンディングスフィア更新
    // Debug geometry matches the shared swept-sphere collision test.
    m_bc = GM31::GE::Collision::SetBoundingCapsule(m_previousPosition, m_srt.pos, m_collisionRadius);
}

void projectile::draw(uint64_t dt)
{
}

void projectile::dispose()
{
}

void projectile::SetTarget(DamageTarget* target)
{
    m_target = target;
    m_targetGeneration = target ? target->GetGeneration() : 0;

    if (target)
    {
        m_targetPos = target->getSRT().pos + Vector3(0.0f, m_aimHeight, 0.0f);
    }
}

const GM31::GE::Collision::BoundingCapsule& projectile::GetBoundingCapsule() const
{
    return m_bc;
}

void projectile::Kill()
{
    m_dead = true;
}

bool projectile::IsDead() const
{
    return m_dead;
}

DamageTarget* projectile::GetTarget() const
{
    return m_target;
}

void projectile::SetDamage(const int& damage)
{
    m_damage = damage;
}

int projectile::GetDamage() const
{
    return m_damage;
}
