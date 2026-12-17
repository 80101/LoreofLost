/** @file
 * @brief （概要）粒子の位置・速度・重力・寿命・不透明度・大きさと、それらの時間変化を表す。
 */
#include "Particle.h"

#include "ParticleBillboard.h"
#include "../Camera.h"


void Particle::Init(
    const Vector3& position,
    const Vector3& velocity,
    float lifeTime,
    const Vector3& scale
)
{
    m_position = position;
    m_velocity = velocity;

    m_lifeTime = lifeTime;
    m_elapsedTime = 0.0f;

    m_scale = scale;
    m_startScale = scale;
}


void Particle::Update(float deltaTime)
{
    // 経過時間を進める
    m_elapsedTime += deltaTime;
    // 落ちる
    m_velocity.y -= m_gravity * deltaTime;

    // 速度に応じて移動
    m_position += m_velocity * deltaTime;

    // 寿命進行度
    float progress = m_elapsedTime / m_lifeTime;
 
    // 0～1に収める
    progress = std::clamp(progress, 0.0f, 1.0f);

    // 時間経過で大きさを小さくする
    m_scale = m_startScale * (1.0f - progress);

    // 時間経過で透明度を上げる
    m_alpha = 1.0f - progress;
}


void Particle::Draw(
    ParticleBillboard& billboard,
    const Camera& camera
)
{
    if (!IsAlive())
    {
        return;
    }

    billboard.Draw(
        m_position,
        m_scale,
        m_alpha,
        camera
    );
}


bool Particle::IsAlive() const
{
    return m_elapsedTime < m_lifeTime;
}