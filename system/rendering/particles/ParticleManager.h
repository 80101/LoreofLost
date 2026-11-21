#pragma once

#include "Particle.h"
#include "ParticleBillboard.h"

#include "../../core/CommonTypes.h"

#include <vector>

class Camera;

class ParticleManager
{
private:

    std::vector<Particle> m_particles;

    ParticleBillboard m_billboard;

public:

    void Init(const std::string& textureFile);

    void Emit(
        const Vector3& position,
        const Vector3& impactDirection,
        int count
    );

    void Update(float deltaTime);

    void Draw(const Camera& camera);

    void Clear();

    int GetParticleCount() const
    {
        return static_cast<int>(m_particles.size());
    }
};