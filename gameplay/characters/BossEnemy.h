/** @file
 * @brief （概要）対戦相手の行動指定・移動・通常攻撃と攻撃状態の管理。
 */
#pragma once

#include "Enemy.h"
#include <algorithm>

class BossEnemy : public enemy
{
public:
    struct SpacingTuning
    {
        float tellDuration = 0.35f;
        float reverseTellDuration = 0.25f;
        float movementSampleInterval = 0.2f;
        float movementThreshold = 5.0f;
        float retreatMaxDuration = 1.65f;
        float retreatMaxDistance = 90.0f;
        float retreatCommitDuration = 0.65f;
        float pursueMaxDuration = 2.5f;
        float pursueMaxDistance = 180.0f;
    };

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
    void SetPrototypePlan(const Vector3& goal, bool attackPlayer)
    {
        const Vector3 delta = goal - m_prototypeGoal;
        if (delta.LengthSquared() > 400.0f) m_repathTimer = 0.0f;
        m_prototypeGoal = goal;
        m_prototypeAttackPlayer = attackPlayer;
    }
    void SetPrototypeResourceTarget(const Vector3& position, int generation, bool attack)
    {
        m_prototypeResourcePosition = position;
        m_prototypeResourceGeneration = generation;
        m_prototypeAttackResource = attack;
    }
    /** @brief （概要）共通評価AIの目的地を反映し、再判断時は古い経路を破棄する。
     * @param goal （引数）評価した移動先。
     * @param attackPlayer （引数）通常攻撃の開始を許可するか。
     * @param replan （引数）新しい判断へ切り替わったか。
     */
    void SetCommonCandidatePlan(const Vector3& goal, bool attackPlayer, bool replan)
    {
        SetPrototypePlan(goal, attackPlayer);
        Vector3 delta = goal - getPos(); delta.y = 0;
        if (replan || delta.LengthSquared() < 1.0f)
        {
            SetPath({});
            m_repathTimer = 0.0f;
        }
    }
    /** @brief （概要）回復花への次の通常攻撃候補を渡す。開始済みの攻撃対象は上書きしない。 */
    void SetHealingFlowerTarget(DamageTarget* target) { m_desiredFlowerTarget=target; }
    DamageTarget* GetHealingFlowerTarget() const { return IsSpacingAttackDraw() ? m_firingFlowerTarget : m_desiredFlowerTarget; }
    DamageTarget* GetHealingFlowerAttackRequest() const { return m_flowerAttackRequest; }
    int GetHealingFlowerRequestGeneration() const { return m_flowerRequestGeneration; }
    void ClearHealingFlowerAttackRequest() { m_flowerAttackRequest=nullptr; }
    bool IsSpacingResourceWindup() const { return IsSpacingMatchWindup() && (m_prototypeFiringResource || m_firingFlowerTarget); }
    enum class SpacingAttackTarget { None, Player, Resource, Flower };
    SpacingAttackTarget GetSpacingAttackTargetForDisplay(int resourceGeneration) const
    {
        if (!m_spacingMatchMode || m_dead) return SpacingAttackTarget::None;
        // An attack already in progress keeps its target until release, even if the AI replans.
        if (IsSpacingAttackDraw())
        {
            if(m_firingFlowerTarget) return SpacingAttackTarget::Flower;
            if (!m_prototypeFiringResource) return SpacingAttackTarget::Player;
            return m_resourceAttackGeneration == resourceGeneration
                ? SpacingAttackTarget::Resource : SpacingAttackTarget::None;
        }
        if (m_spacingSkillLocked) return SpacingAttackTarget::None;
        if(m_desiredFlowerTarget && !m_desiredFlowerTarget->IsDead()) return SpacingAttackTarget::Flower;
        // Match the same player-first priority used by UpdatePrototypeMatch.
        if (m_prototypeAttackPlayer) return SpacingAttackTarget::Player;
        if (m_prototypeAttackResource && m_prototypeResourceGeneration == resourceGeneration)
            return SpacingAttackTarget::Resource;
        return SpacingAttackTarget::None;
    }
    bool IsResourceAttackRequest() const { return m_resourceAttackRequest; }
    int GetResourceAttackGeneration() const { return m_resourceAttackGeneration; }
    void ClearResourceAttackRequest() { m_resourceAttackRequest = false; }
    float GetAttackReleaseOffset() const { return m_attackReleaseOffset; }
    float GetSpacingAttackCooldown() const { return m_attackTimer; }
    /** @brief （概要）現在の通常攻撃開始時に確定した周期を返す。 */
    float GetSpacingAttackCycle() const { return m_activePrepareDuration+m_activeCommitDuration+m_activeRecoveryDuration; }
    bool CanStartSpacingAttack() const
    {
        return m_attackPhase == AttackPhase::Ready && m_attackTimer <= 0.0f && !m_spacingSkillLocked;
    }
    void SetSpacingTuning(const SpacingTuning& tuning) { m_spacingTuning = tuning; }
    void ConfigureSpacingMatch(int hp, float range, float interval)
    {
        m_spacingMatchMode = true;
        m_maxHP = (std::max)(1, hp);
        m_hp = m_maxHP;
        m_attackRange = (std::max)(0.0f, range);
        m_attackInterval = (std::max)(0.05f, interval);
        m_attackTimer = 0.5f;
        GetHPBar()->SetMaxHP(m_maxHP);
        GetHPBar()->SetHP(m_hp);
    }
    void ResetSpacingMatch(const SRT& start, int hp, float range, float interval);
    void SetSpacingAttackInterval(float interval) { m_attackInterval = (std::max)(0.05f, interval); }
    void SetSpacingAttackRange(float range) { m_attackRange = (std::max)(0.0f, range); }
    void SetSpacingMovementSpeed(float speed) { m_moveSpeed = (std::max)(0.0f, speed); }
    void SetSpacingProjectileSpeed(float speed) { m_projectileSpeed = (std::max)(0.0f, speed); }
    void SetSpacingMaxHP(int hp) { const int newMaxHP = (std::max)(1, hp); if (newMaxHP > m_maxHP) m_hp += newMaxHP - m_maxHP; m_maxHP = newMaxHP; m_hp = (std::min)(m_hp, m_maxHP); GetHPBar()->SetMaxHP(m_maxHP); GetHPBar()->SetHP(m_hp); }
    void SetSpacingAttackPhaseRatios(float prepare, float commit, float recovery);
    float GetSpacingAttackDrawDuration() const { return m_activePrepareDuration + m_activeCommitDuration; }
    float GetSpacingAttackRecoilDuration() const { return m_activeRecoveryDuration; }
    float GetSpacingAttackRecoveryRemaining() const { return m_attackPhase == AttackPhase::Recovery ? m_attackPhaseTimer : 0.0f; }
    bool IsSpacingAttackDraw() const { return m_attackPhase == AttackPhase::Windup || m_attackPhase == AttackPhase::Committed; }
    /** @brief （概要）共通評価AIが中止可能な「攻撃前」かを調べる。 */
    bool IsSpacingAttackPreparing() const { return m_attackPhase == AttackPhase::Windup; }
    /** @brief （概要）対象消失や危険でも発射まで保護する「攻撃確定」かを調べる。 */
    bool IsSpacingAttackCommitted() const { return m_attackPhase == AttackPhase::Committed; }
    /** @brief （概要）攻撃前だけを不発にする。確定後・後スキ・Qの待ち時間には触れない。
     * @details （詳細）共通評価AIからだけ呼ぶ。攻撃前の射程外キャンセルと同じく、通常攻撃の待ち時間を残さない。
     */
    void CancelSpacingAttackPreparation()
    {
        if (!IsSpacingAttackPreparing()) return;
        m_attackPhase = AttackPhase::Ready;
        m_attackPhaseTimer = 0.0f;
        m_attackTimer = 0.0f;
    }
    bool IsSpacingAttackRecovery() const { return m_attackPhase == AttackPhase::Recovery; }
    unsigned long long GetSpacingAttackSequence() const { return m_spacingAttackSequence; }
    /** @brief （概要）プレイヤーが準備中に射程から離れた通常攻撃の累積件数。Q・資源攻撃・任意中止は含めない。 */
    unsigned long long GetSpacingEscapeSequence() const { return m_spacingEscapeSequence; }
    float GetSpacingAttackDrawProgress() const { const float total = m_activePrepareDuration + m_activeCommitDuration; return total <= 0.0f ? 1.0f : std::clamp(1.0f - ((m_attackPhase == AttackPhase::Windup ? m_attackPhaseTimer + m_activeCommitDuration : m_attackPhaseTimer) / total), 0.0f, 1.0f); }
    float GetSpacingAttackRecoilProgress() const { return m_activeRecoveryDuration <= 0.0f ? 1.0f : std::clamp(1.0f - m_attackPhaseTimer / m_activeRecoveryDuration, 0.0f, 1.0f); }
    void SetSpacingSkillLock(bool locked) { m_spacingSkillLocked = locked; }
    bool IsSpacingMatchReady() const { return m_attackPhase != AttackPhase::Windup && m_attackPhase != AttackPhase::Committed; }
    bool IsSpacingMatchWindup() const { return m_attackPhase == AttackPhase::Windup || m_attackPhase == AttackPhase::Committed; }
    const SpacingTuning& GetSpacingTuning() const { return m_spacingTuning; }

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
        if (m_spacingMatchMode) return true;
        return m_attackPhase == AttackPhase::Ready && m_spacingActive &&
            (m_spacingAction == SpacingAction::Retreat ||
             m_spacingAction == SpacingAction::Pursue);
    }

    bool IsAttackRecoveryActive() const override
    {
        if (m_spacingMatchMode) return false;
        return m_attackPhase == AttackPhase::Recovery;
    }

    bool IsMovementLocked() const override
    {
        if (m_spacingMatchMode) return m_spacingSkillLocked || m_attackPhase == AttackPhase::Windup || m_attackPhase == AttackPhase::Committed;
        if (m_state == EnemyState::Return)
        {
            return false;
        }

        return m_spacingSkillLocked || m_spacingAction == SpacingAction::RetreatTell ||
            m_spacingAction == SpacingAction::ReverseTell ||
            m_spacingAction == SpacingAction::RetreatHold ||
            m_attackPhase == AttackPhase::Windup ||
            m_attackPhase == AttackPhase::Recovery;
    }

    // 再配置中か取得
    bool IsRepositioning() const override
    {
        if (m_spacingMatchMode) return true;
        return m_attackPhase == AttackPhase::Ready && m_spacingActive &&
            (m_spacingAction == SpacingAction::Retreat ||
             m_spacingAction == SpacingAction::Pursue);
    }

    // ムキになってるか
    bool IsEnragedChasing() const override 
    { 
        return m_enragedChaseTimer > 0.0f || m_spacingActive;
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
        m_attackPhase = AttackPhase::Ready;
        m_attackPhaseTimer = 0.0f;
        ResetSpacing();
    }

    // 帰還完了時に呼ばれる
    void OnEndReturn() override
    {
        m_forcedReturn = false;
        ResetSpacing();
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
    float m_attackReleaseOffset = 0.0f;
    enum class AttackPhase { Ready, Windup, Committed, Recovery };
    enum class SpacingAction { None, RetreatTell, Retreat, RetreatHold, ReverseTell, Pursue };
    enum class PlayerMovementIntent { Neutral, Approaching, Retreating };

    // 攻撃間隔
    float m_attackInterval = 3.0f;

    // 攻撃タイマー
    float m_attackTimer = 0.0f;
    AttackPhase m_attackPhase = AttackPhase::Ready;
    float m_attackPhaseTimer = 0.0f;
    float m_attackWindupDuration = 0.6f;
    float m_attackRecoveryDuration = 0.8f;
    float m_attackCommitDuration = 0.08f;
    float m_attackPrepareRatio = 0.30f;
    float m_attackCommitRatio = 0.20f;
    float m_attackRecoveryRatio = 0.50f;
    float m_activePrepareDuration = 0.12f;
    float m_activeCommitDuration = 0.08f;
    float m_activeRecoveryDuration = 0.20f;
    unsigned long long m_spacingAttackSequence = 0;
    unsigned long long m_spacingEscapeSequence = 0; ///< @brief （概要）更新内のキャンセルを描画段階の比較に頼らず通知する件数。
    Vector3 m_spacingAttackPlayerStart=Vector3::Zero; ///< @brief （概要）準備開始時のプレイヤー位置。敵が離れただけの失敗を成功扱いしない。
    Vector3 m_attackTargetPosition;
    Vector3 m_prototypeGoal;
    bool m_prototypeAttackPlayer = false;
    bool m_prototypeAttackResource = false;
    bool m_prototypeFiringResource = false;
    bool m_resourceAttackRequest = false;
    DamageTarget* m_desiredFlowerTarget=nullptr; ///< @brief （概要）次に通常攻撃したい花。BattleSceneが寿命を保持する。
    DamageTarget* m_firingFlowerTarget=nullptr; ///< @brief （概要）準備開始時に確定した花。AIの再判断でも発射まで保持する。
    DamageTarget* m_flowerAttackRequest=nullptr; ///< @brief （概要）実際の攻撃確定から発生した矢生成要求。
    int m_flowerRequestGeneration=0; ///< @brief （概要）発射要求の世代。現在の成長状態から推測し直さない。
    int m_prototypeResourceGeneration = 0;
    int m_resourceAttackGeneration = 0;
    Vector3 m_prototypeResourcePosition;
    void UpdatePrototypeMatch(float dt);
    SpacingAction m_spacingAction = SpacingAction::None;
    float m_spacingActionTimer = 0.0f;
    SpacingTuning m_spacingTuning;
    bool m_spacingActive = false;
    bool m_spacingPlayerWasHit = false;
    bool m_hasSpacingPlayerSample = false;
    float m_spacingObservationTimer = 0.0f;
    float m_spacingRetreatCommitTimer = 0.0f;
    Vector3 m_lastSpacingPlayerPosition;
    Vector3 m_spacingRetreatStart;
    Vector3 m_spacingRetreatGoal;
    Vector3 m_spacingPursuitStart;
    void BeginSpacingRetreat();
    void BeginSpacingPursuit(bool showReversalTell = true);
    void ResetSpacing();

    // 弾速
    float m_projectileSpeed = 100.0f;

    // 攻撃要求
    bool m_attackRequest = false;

    // 倒されてリスポーン待ちか
    bool m_dead = false;
    bool m_spacingMatchMode = false;
    bool m_spacingSkillLocked = false;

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
