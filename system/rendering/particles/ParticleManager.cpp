/** @file
 * @brief （概要）衝撃方向へ散る汎用粒子を発生・更新・削除し、共有画像のビルボード描画へ渡す。Q・開花専用の光とは別。
 */
#include "ParticleManager.h"

#include "../Camera.h"

#include <algorithm>
#include "../../core/RandomEngine.h"


void ParticleManager::Init(
    const std::string& textureFile
)
{
    m_billboard.Init(textureFile);

    m_particles.clear();
}


void ParticleManager::Emit(
    const Vector3& position,
    const Vector3& impactDirection,
    int count
)
{
    auto& rng = RandomEngine::tls();

    // 衝撃方向を正規化
    Vector3 forward = impactDirection;

    float forwardLength = forward.Length();

    if (forwardLength > 0.0f)
    {
        forward /= forwardLength;
    }
    else
    {
        forward = Vector3(0.0f, 1.0f, 0.0f);
    }

    /** @details （詳細）乱数の±0.5は基準方向への無次元の散らばり。速度120～160はワールド距離／秒、
     * 寿命0.3～0.5は秒、下の大きさは画像の基準矩形への倍率。いずれも見た目用の既存調整値。 */
    for (int i = 0; i < count; ++i)
    {
        // 衝撃方向を中心にしたランダムな広がり
        Vector3 randomDirection;

        randomDirection.x = static_cast<float>(
            rng.uniformReal(-0.5, 0.5)
            );

        randomDirection.y = static_cast<float>(
            rng.uniformReal(-0.5, 0.5)
            );

        randomDirection.z = static_cast<float>(
            rng.uniformReal(-0.5, 0.5)
            );

        Vector3 velocity = forward + randomDirection;

        // 正規化
        float length = velocity.Length();

        if (length > 0.0f)
        {
            velocity /= length;
        }

        // 速度
        float speed = static_cast<float>(
            rng.uniformReal(120.0, 160.0)
            );

        velocity *= speed;

        // 寿命
        float lifeTime = static_cast<float>(
            rng.uniformReal(0.3, 0.5)
            );

        Particle particle;

        particle.Init(
            position,
            velocity,
            lifeTime,
            Vector3(3.0f, 3.0f, 3.0f)
        );

        m_particles.push_back(particle);
    }
}


void ParticleManager::Update(
    float deltaTime
)
{
    // 全Particleを更新
    for (auto& particle : m_particles)
    {
        particle.Update(deltaTime);
    }


    // 寿命が切れたParticleを削除
    m_particles.erase(
        std::remove_if(
            m_particles.begin(),
            m_particles.end(),
            [](const Particle& particle)
            {
                return !particle.IsAlive();
            }
        ),
        m_particles.end()
    );
}


void ParticleManager::Draw(
    const Camera& camera
)
{
    for (auto& particle : m_particles)
    {
        particle.Draw(
            m_billboard,
            camera
        );
    }
}


void ParticleManager::Clear()
{
    m_particles.clear();
}