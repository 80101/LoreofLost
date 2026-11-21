/** @file
 * @brief （概要）敵側の飛翔体の移動と命中に必要な状態。
 */
#include "EnemyProjectile.h"

void EnemyProjectile::init()
{
    SRT srt;

    srt.pos = Vector3(0, 0, 0);
    srt.rot = Vector3(0, 0, 0);
    srt.scale = Vector3(1, 1, 1);

    setSRT(srt);

    m_localBS.center = Vector3(0, 0, 0);
    m_localBS.radius = 5.0f;

    m_worldBS = m_localBS;
    m_worldBS.center = srt.pos;
    m_previousPosition = srt.pos;
}

void EnemyProjectile::update(uint64_t deltatime)
{
    if (isDestroyed())
    {
        return;
    }

    float dt = deltatime / 1000000.0f;

    SRT srt = getSRT();

    m_previousPosition = srt.pos;
    srt.pos += m_direction * m_speed * dt;

    setSRT(srt);

    m_worldBS.center = srt.pos;
    m_worldBS.radius = m_localBS.radius * srt.scale.x;

    m_lifeTime -= dt;

    if (m_lifeTime <= 0.0f)
    {
        Destroy();
    }
}

void EnemyProjectile::draw(uint64_t deltatime)
{

}

void EnemyProjectile::dispose()
{
}

void EnemyProjectile::SetDirection(const Vector3& direction)
{
    m_direction = direction;
    m_direction.Normalize();

    // 発射方向を向く
    float radian = atan2f(-m_direction.x, -m_direction.z);

    // モデルが90度横向きなので補正
    m_srt.rot.y = radian + PI * 0.5f;
}

void EnemyProjectile::SetSpeed(const float& speed)
{
    m_speed = speed;
}