#pragma once

#include "EnemyProjectile.h"
#include "player.h"

class BossProjectile : public EnemyProjectile
{
public:
    BossProjectile(IScene* scene);

    void init() override;
    void update(uint64_t deltatime) override;

    // モデルの名前取得
    const char* GetModelName() const override
    {
        return "enemy_ball.obj";
    }

    void SetTarget(player* target);
    void SetHomingPower(float strength) { m_homingPower = strength; }

private:
    player* m_target = nullptr;

    Vector3 m_targetPos;

    // ホーミングの強さ（あとで使用）
    float m_homingPower = 0.05f;
};