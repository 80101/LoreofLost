#include "BossProjectile.h"

BossProjectile::BossProjectile(IScene* scene)
    : EnemyProjectile(scene)
{
}

void BossProjectile::init()
{
    EnemyProjectile::init();

    // ボス弾なので少し大きくする
    SRT srt = getSRT();
    srt.scale = Vector3(1.5f, 1.5f, 1.5f);
    setSRT(srt);

    m_lifeTime = 3.0f;
}

void BossProjectile::update(uint64_t deltatime)
{
    // ターゲット位置更新
    if (m_target)
    {
        if (!m_target->IsDead())
        {
            m_targetPos = m_target->getSRT().pos;
        }
        else
        {
            m_target = nullptr;
        }
    }

    // 少しだけホーミング
    if (m_target)
    {
        Vector3 targetDir = m_targetPos - getPos();
        targetDir.Normalize();

        m_direction =
            m_direction * (1.0f - m_homingPower) +
            targetDir * m_homingPower;

        m_direction.Normalize();
    }

    // 今は通常弾と同じ
    EnemyProjectile::update(deltatime);

}

void BossProjectile::SetTarget(player* target)
{
    m_target = target;

    if (target)
    {
        m_targetPos = target->getSRT().pos;
    }
}
