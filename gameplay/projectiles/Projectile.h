/** @file
 * @brief （概要）指定した対象へ進むプレイヤー側の飛翔体。
 */
#pragma once

#include <cstdint>
#include "../objects/GameObject.h"
#include "../characters/Enemy.h"
#include "../../system/scene/IScene.h"
#include "../../system/core/CommonTypes.h"
#include "../objects/DamageTarget.h"

// プレイヤー攻撃の強さ
class player;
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
    void SetPlayerTarget(player* target) { m_playerTarget = target; }
    void SetAimCapsule(const GM31::GE::Collision::BoundingCapsule& capsule) { m_aimCapsule = capsule; }
    void SetFromPlayer(bool value) { m_fromPlayer = value; }
    bool IsFromPlayer() const { return m_fromPlayer; }
    int GetTargetGeneration() const { return m_targetGeneration; }
    Vector3 GetPreviousPosition() const { return m_previousPosition; }
    float GetSpeed() const { return m_speed; }
    bool HasArrived() const { return m_arrived; }
    // Frame-relative release and absolute launch time are separate from visual state.
    float frameBegin = 0.0f;
    double launchedAt = 0.0;
    uint64_t order = 0;
    void SetAimHeight(float height) { m_aimHeight = height; }
    void SetSpeed(float unitsPerSecond) { m_speed = unitsPerSecond < 0.0f ? 0.0f : unitsPerSecond; }
    /** @brief （概要）通常攻撃の矢の当たり判定半径を設定する。
     *  @param radius （引数）矢の進行方向に対して使う当たり判定半径。
     */
    void SetCollisionRadius(float radius) { m_collisionRadius = radius > 0.0f ? radius : 0.1f; }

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
    player* m_playerTarget = nullptr;
    bool m_fromPlayer = true;
    bool m_arrived = false;
    int m_targetGeneration = 0;
    Vector3 m_previousPosition = Vector3::Zero;
    GM31::GE::Collision::BoundingCapsule m_aimCapsule{};

    float m_speed = 520.0f; // 移動スピード

    GM31::GE::Collision::BoundingCapsule m_bc; // 当たり判定

    bool m_dead = false; // 削除フラグ

    float m_aimHeight = 0.0f;
    /** @brief （概要）移動区間判定と表示に共通で使う矢の半径。 */
    float m_collisionRadius = 5.0f;
    Vector3 m_targetPos;   // 目標座標

    Vector3 m_direction = Vector3(0, 0, 0); // 攻撃方向（ダメージポップアップ用）

    // この弾が与えるダメージ
    int m_damage = 100;
};