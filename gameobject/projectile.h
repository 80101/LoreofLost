#pragma once

#include <cstdint>
#include "gameobject.h"
#include "enemy.h"
#include "../system/IScene.h"
#include "../system/commontypes.h"
#include "DamageTarget.h"

// プレイヤー攻撃の強さ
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
    void SetAimHeight(float height) { m_aimHeight = height; }
    void SetSpeed(float unitsPerSecond) { m_speed = unitsPerSecond < 0.0f ? 0.0f : unitsPerSecond; }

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

private:

    DamageTarget* m_target = nullptr;

    float m_speed = 520.0f; // 移動スピード

    GM31::GE::Collision::BoundingCapsule m_bc; // 当たり判定

    bool m_dead = false; // 削除フラグ

    float m_aimHeight = 0.0f;
    Vector3 m_targetPos;   // 目標座標

    Vector3 m_direction = Vector3(0, 0, 0); // 攻撃方向（ダメージポップアップ用）

    // この弾が与えるダメージ
    int m_damage = 100;
};