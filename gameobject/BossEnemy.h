#pragma once

#include "enemy.h"

class BossEnemy : public enemy
{
public:
    BossEnemy(IScene* scene);

    void init() override;
    void update(uint64_t delta) override;

    // 弾速
    float GetProjectileSpeed() const
    {
        return m_projectileSpeed;
    }

    const Vector3& GetAttackTargetPosition() const
    {
        return m_attackTargetPosition;
    }

    Vector3 GetSpacingMovementGoal() const;
    void UpdateSpacingMovement(float dt);

    // 攻撃要求
    bool IsAttackRequest() const
    {
        return m_attackRequest;
    }

    // 攻撃要求リセット
    void ClearAttackRequest()
    {
        m_attackRequest = false;
    }

    // ミニオン召喚要求
    bool IsSpawnMinionRequest() const
    {
        return m_spawnMinionRequest;
    }

    // ミニオン召喚要求リセット
    void ClearSpawnMinionRequest()
    {
        m_spawnMinionRequest = false;
    }

    // リスポーン地点設定
    void SetSpawnPosition(const Vector3& pos)
    {
        m_spawnPosition = pos;
    }

    // 死亡判定
    bool IsDead() const override
    {
        return m_dead;
    }

    // ダメージ
    void Damage(int damage) override;

    // Attack中でも移動可能
    bool CanMoveWhileAttacking() const override
    {
        return m_attackPhase == AttackPhase::Ready &&
            (m_spacingAction == SpacingAction::Retreat ||
             m_spacingAction == SpacingAction::Reverse);
    }

    bool IsAttackRecoveryActive() const override
    {
        return m_attackPhase == AttackPhase::Recovery;
    }

    bool IsMovementLocked() const override
    {
        return m_spacingAction == SpacingAction::RetreatTell ||
            m_spacingAction == SpacingAction::ReverseTell ||
            m_attackPhase == AttackPhase::Windup ||
            m_attackPhase == AttackPhase::Recovery;
    }

    // 再配置中か取得
    bool IsRepositioning() const override
    {
        return m_attackPhase == AttackPhase::Ready &&
            (m_spacingAction == SpacingAction::Retreat ||
             m_spacingAction == SpacingAction::Reverse);
    }

    // ムキになってるか
    bool IsEnragedChasing() const override 
    { 
        return m_enragedChaseTimer > 0.0f; 
    }

    // プレイヤーのHPが低いと追跡して倒したい。
    bool IsExecuteChasing() const override
    {
        return m_executeChaseTimer > 0.0f;
    }

    // 帰還開始時に呼ばれる
    void OnStartReturn() override
    {
        m_executeChaseStarted = false;
        m_executeChaseTimer = 0.0f;
    }

    // 帰還完了時に呼ばれる
    void OnEndReturn() override
    {
        m_forcedReturn = false;
    }

    // HP30%未満なら強制帰還
    bool IsForcedReturn() const override
    {
        return m_forcedReturn;
    }

    // モデルの名前取得
    virtual const char* GetModelName() const override
    {
        return "car000.x";
    }

    // ボスが攻撃状態へ移るまでの反応時間
    float GetAttackReactionDelay() const override
    {
        return 0.0f;
    }

    // 帰還中にプレイヤーを発見してから、再追跡するまでの時間
    float GetReturnReactionDelay() const override
    {
        return 0.8f;
    }

private:
    enum class AttackPhase { Ready, Windup, Recovery };
    enum class SpacingAction { Pursue, RetreatTell, Retreat, ReverseTell, Reverse };

    // 攻撃間隔
    float m_attackInterval = 3.0f;

    // 攻撃タイマー
    float m_attackTimer = 0.0f;
    AttackPhase m_attackPhase = AttackPhase::Ready;
    float m_attackPhaseTimer = 0.0f;
    float m_attackWindupDuration = 0.6f;
    float m_attackRecoveryDuration = 0.8f;
    Vector3 m_attackTargetPosition;
    SpacingAction m_spacingAction = SpacingAction::Pursue;
    float m_spacingActionTimer = 0.0f;
    int m_completedAttackCount = 0;

    // 弾速
    float m_projectileSpeed = 100.0f;

    // 攻撃要求
    bool m_attackRequest = false;

    // 倒されてリスポーン待ちか
    bool m_dead = false;

    // リスポーン時間
    float m_respawnTime = 5.0f;

    // リスポーンタイマー
    float m_respawnTimer = 0.0f;

    // リスポーン地点
    Vector3 m_spawnPosition;

    // ミニオン召喚間隔
    float m_spawnMinionInterval = 8.0f;

    // ミニオン召喚タイマー
    float m_spawnMinionTimer = 0.0f;

    // ミニオン召喚要求
    bool m_spawnMinionRequest = false;

    // 最初のミニオン召喚タイマー
    float m_firstSpawnTimer = 5.0f;

    // 最初の召喚か
    bool m_firstSpawn = true;

    // HP回復
    float m_healHP = 60.0f;
    float m_healAccumulator = 0.0f;


    // ダメージを受けた後、ムキになって視界外でも追跡する残り時間
    float m_enragedChaseTimer = 0.0f;

    // ダメージを受けたときの追跡時間のランダム範囲
    float m_enragedChaseMin = 0.5f;
    float m_enragedChaseMax = 1.5f;


    // プレイヤーHPが半分以下になった後の追跡時間
    float m_executeChaseTimer = 0.0f;

    // 追撃する時間
    float m_executeChaseTime = 10.0f;

    // すでに追撃を開始したか
    bool m_executeChaseStarted = false;

    // HP30%未満になって強制帰還を開始したか
    bool m_forcedReturn = false;
};
