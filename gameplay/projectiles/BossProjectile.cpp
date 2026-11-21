/** @file
 * @brief （概要）ボス用飛翔体の位置・速度・命中状態。
 */
#include "../../system/core/FrameRate.h"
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
            m_targetPos = m_target->getSRT().pos + Vector3(0.0f, m_aimHeight, 0.0f);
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
        if (targetDir.LengthSquared() > 0.000001f)
        {
            targetDir.Normalize();
            /** @brief （概要）旧追尾弾も秒単位の追尾率を使い、高FPSほど曲がりやすくなることを防ぐ。 */
            const float blend=FrameRate::Blend(m_homingPower,static_cast<float>(deltatime)/1000000.0f);
            m_direction = m_direction * (1.0f-blend) + targetDir * blend;
            m_direction.Normalize();
        }
    }

    // 今は通常弾と同じ
    m_srt.rot.y = atan2f(-m_direction.x, -m_direction.z) + PI * 0.5f;

    EnemyProjectile::update(deltatime);

}

void BossProjectile::SetTarget(player* target)
{
    m_target = target;

    if (target)
    {
        m_targetPos = target->getSRT().pos + Vector3(0.0f, m_aimHeight, 0.0f);
    }
}
