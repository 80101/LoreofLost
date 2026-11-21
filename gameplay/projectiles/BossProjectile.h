/** @file
 * @brief （概要）ボス用飛翔体の位置・速度・命中状態。
 */
#pragma once

#include "EnemyProjectile.h"
#include "../characters/Player.h"

class BossProjectile : public EnemyProjectile
{
public:
    BossProjectile(IScene* scene);

    void init() override;
    void update(uint64_t deltatime) override;

    // モデルの名前取得
    const char* GetModelName() const override
    {
        return "Arrrow.obj";
    }

    void SetTarget(player* target);
    void SetAimHeight(float height) { m_aimHeight = height; }
    void SetHomingPower(float strength) { m_homingPower = strength; }

private:
    player* m_target = nullptr;

    float m_aimHeight = 0.0f;
    Vector3 m_targetPos;

    // ホーミングの強さ（あとで使用）
    float m_homingPower = 0.05f;
};