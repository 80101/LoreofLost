#pragma once

#include <cstdint>
#include "gameobject.h"
#include "enemy.h"
#include "../system/IScene.h"
#include "../system/commontypes.h"
#include "DamageTarget.h"

// プレイヤー攻撃の強さ
enum class AttackImpactLevel
{
    Small,      // 0～50%
    Medium,     // 50～80%
    Large       // 80～100%
};

class projectile : public gameobject
{
public:
    // ISceneのポインタを受け取るコンストラクタ
    projectile(IScene* scene) : gameobject(scene) {}

    void init() override;
    void update(uint64_t dt) override;
    void draw(uint64_t dt) override;
    void dispose() override;

    void SetTarget(DamageTarget* target);

    const GM31::GE::Collision::BoundingCapsule& GetBoundingCapsule() const;

    void Kill(); // 削除フラグをtrue
    bool IsDead() const; // 削除フラグ取得

    DamageTarget* GetTarget() const; // 現在のターゲット取得

    // 攻撃方向取得
    Vector3 GetDirection() const
    {
        return m_direction;
    }

    // ダメージ設定
    void SetDamage(const int& damage);
    // ダメージ取得
    int GetDamage() const;

    void SetImpactLevel(AttackImpactLevel level)
    {
        m_impactLevel = level;
    }

    AttackImpactLevel GetImpactLevel() const
    {
        return m_impactLevel;
    }

private:

    DamageTarget* m_target = nullptr;

    float m_speed = 8.0f; // 移動スピード

    GM31::GE::Collision::BoundingCapsule m_bc; // 当たり判定

    bool m_dead = false; // 削除フラグ

    Vector3 m_targetPos;   // 目標座標

    Vector3 m_direction = Vector3(0, 0, 0); // 攻撃方向（ダメージポップアップ用）

    // この弾が与えるダメージ
    int m_damage = 100;
    AttackImpactLevel m_impactLevel = AttackImpactLevel::Small;
};