#pragma once

// 攻撃可能オブジェクト用のインターフェース

class DamageTarget
{
public:
    virtual ~DamageTarget() = default;
    virtual int GetGeneration() const { return 0; }

    // ダメージを受ける
    virtual void Damage(int damage) = 0;

    // 死亡判定
    virtual bool IsDead() const = 0;

    virtual const GM31::GE::Collision::BoundingSphere& GetWorldBoundingSphere() const = 0;

    virtual Vector3 getPos() const = 0;

    virtual SRT getSRT() const = 0;
};

