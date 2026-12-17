/** @file
 * @brief （概要）衝撃方向へ散る汎用粒子を発生・更新・削除し、共有画像のビルボード描画へ渡す。Q・開花専用の光とは別。
 */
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

    /** @brief （概要）衝撃方向を中心に乱数で広がる粒子を追加する。
     * @param position （引数）発生ワールド位置。
     * @param impactDirection （引数）散る基準方向。長さ0なら上向きを使う。
     * @param count （引数）追加個数。0以下なら追加しない。 */
    void Emit(
        const Vector3& position,
        const Vector3& impactDirection,
        int count
    );

    /** @brief （概要）全粒子を進め、寿命を過ぎた粒子を除去する。
     * @param deltaTime （引数）この更新の秒数。 */
    void Update(float deltaTime);

    void Draw(const Camera& camera);

    /** @brief （概要）粒子だけを空にする。共有の画像・描画資源は保持する。 */
    void Clear();

    int GetParticleCount() const
    {
        return static_cast<int>(m_particles.size());
    }
};