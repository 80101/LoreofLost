/** @file
 * @brief （概要）敵側の飛翔体の移動と命中に必要な状態。
 */
#pragma once

#include "../objects/GameObject.h"
#include <algorithm>
#include "../../system/collision/Collision.h"

class EnemyProjectile : public gameobject
{
public:
    EnemyProjectile(IScene* scene) : gameobject(scene){}

    void init() override;
    void update(uint64_t deltatime) override;
    void draw(uint64_t deltatime) override;
    void dispose() override;

    void SetDirection(const Vector3& direction);
    void SetSpeed(const float& speed);
    void SetDamage(int damage) { m_damage = (std::max)(0, damage); }
    int GetDamage() const { return m_damage; }

    void SetStun(const bool& stun)
    {
        m_isStun = stun;
    }

    bool IsStun() const
    {
        return m_isStun;
    }

    bool IsDead() const
    {
        return isDestroyed();
    }

    void Kill()
    {
        Destroy();
    }

    const GM31::GE::Collision::BoundingSphere& GetBoundingSphere() const
    {
        return m_worldBS;
    }

    Vector3 GetPreviousPosition() const { return m_previousPosition; }

    Vector3 getPos() const {
        return m_srt.pos;
    }

    void setPosition(const Vector3& pos) override
    {
        gameobject::setPosition(pos);
        m_previousPosition = pos;

        m_worldBS.center = pos;
        m_worldBS.radius = m_localBS.radius * m_srt.scale.x;
    }

    // モデルの名前取得
    virtual const char* GetModelName() const
    {
        return "enemy_ball2.obj";
    }

private:
    float m_speed = 250.0f;
    int m_damage = 10;

  

    bool m_isStun = false;

    GM31::GE::Collision::BoundingSphere m_localBS;
    GM31::GE::Collision::BoundingSphere m_worldBS;
    Vector3 m_previousPosition = Vector3::Zero;

protected:
    Vector3 m_direction = Vector3(0, 0, 0);
    float m_lifeTime = 2.0f;
};