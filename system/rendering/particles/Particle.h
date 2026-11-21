#pragma once

#include "../../core/CommonTypes.h"

class Camera;
class ParticleBillboard;

class Particle
{
private:

    Vector3 m_position{}; // 位置
    Vector3 m_velocity{}; // 速度
    float m_gravity = 100.0f; // 重力

    float m_lifeTime = 1.0f; // 寿命
    float m_elapsedTime = 0.0f;

    Vector3 m_scale{ 50.0f, 50.0f, 50.0f }; // 大きさ
    Vector3 m_startScale{ 50.0f, 50.0f, 50.0f };

    float m_alpha = 1.0f; // 透明度

public:

    void Init(
        const Vector3& position,
        const Vector3& velocity,
        float lifeTime,
        const Vector3& scale
    );

    void Update(float deltaTime);

    void Draw(
        ParticleBillboard& billboard,
        const Camera& camera
    );

    bool IsAlive() const;
};