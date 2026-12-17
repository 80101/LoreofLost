/** @file
 * @brief （概要）旧フィールドの遠距離雑魚敵。敵の生成・移動・攻撃の既存処理を保持する。
 */
#pragma once

#include "../../gameplay/characters/Enemy.h"

class RangedMinion : public enemy
{
public:
    RangedMinion(IScene* scene);

    void init() override;
    void update(uint64_t delta) override;

    // 攻撃の飛翔スピード
    float GetProjectileSpeed() const
    {
        return m_projectileSpeed;
    }

    // 攻撃可能状態判定取得
    bool IsAttackRequest() const
    {
        return m_attackRequest;
    }

    // 攻撃終了後呼び出し 攻撃可能状態をfalse
    void ClearAttackRequest()
    {
        m_attackRequest = false;
    }

    float GetAttackTimer() const
    {
        return m_attackTimer;
    }

    //　オフセット取得
    const Vector3& GetGoalOffset() const
    {
        return m_goalOffset;
    }

    // モデルの名前取得
    virtual const char* GetModelName() const override
    {
        return "car002.x";
    }

private:

    // 攻撃間隔(秒)
    float m_attackInterval = 2.0f;

    // 攻撃タイマー
    float m_attackTimer = -1.0f;

    // 弾速
    float m_projectileSpeed = 250.0f;

    // 攻撃可能状態
    bool m_attackRequest = false;

    // 目標座標をランダムにするオフセット
    Vector3 m_goalOffset;

};