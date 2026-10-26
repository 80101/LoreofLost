
#include "projectile.h"

void projectile::init()
{
    m_srt.pos = Vector3(0, 0, 0);
    m_srt.scale = Vector3(3.0f, 3.0f, 3.0f);
    m_srt.rot = Vector3(0, 0, 0);
}

void projectile::update(uint64_t dt)
{
    float seconds = dt / 1000000.0f;
    // 生きているなら目標座標を更新
    if (m_target != nullptr)
    {
        if (!m_target->IsDead())
        {
            m_targetPos = m_target->getSRT().pos + Vector3(0.0f, m_aimHeight, 0.0f);
        }
        else
        {
            // 死んだらターゲットだけ外す
            m_target = nullptr;
        }
    }

    // 最後の目標地点方向
    Vector3 dir = m_targetPos - m_srt.pos;

    // 残り距離
    float dist = dir.Length();

    // 目的地に到着したら消える
    if (dist <= 0.001f)
    {
        Kill();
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
    const float halfLength = 18.0f;   // カプセル全長の1/2
    const float radius = 5.0f;

    Vector3 start = m_srt.pos - dir * halfLength; // 矢の根元
    Vector3 end = m_srt.pos + dir * halfLength;   // 矢の先端

    m_bc = GM31::GE::Collision::SetBoundingCapsule(
        start,
        end,
        radius);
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
