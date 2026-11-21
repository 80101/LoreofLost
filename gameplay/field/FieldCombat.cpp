/** @file
 * @brief （概要）攻撃段階・モーション・追尾矢と遭遇用命中記録。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "FieldMath.h"
#include "../session/GameSession.h"
#include "../../system/collision/Collision.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>
using namespace FieldDetail;

/** @brief （概要）守護敵と建造物の攻略状態から攻撃可能な対象を取得する。 */
int FieldScene::AvailableTarget() const
{
    const auto& state = GameSession::Campaign();
    if (!state.guardianDefeated[0]) return 0;
    if (state.structureHp[0] > 0) return 2;
    if (!state.guardianDefeated[1]) return 1;
    if (state.structureHp[1] > 0) return 3;
    return -1;
}

/** @brief （概要）開始時の攻撃時間・対象・向きを確定する。 */
void FieldScene::StartAttack(bool player, int target)
{
    if (target < 0) return;
    const int actor = player ? 0 : target+1;
    if (actor < 0 || actor >= static_cast<int>(m_characters.size()) ||
        m_attacks[actor].phase != AttackPhase::Ready)
        return;
    /** @details （詳細）1対1と同じく攻撃開始時に周期から3つの秒数を確定する。 */
    const auto& timing = m_attackTimings[player ? 0 : 1];
    auto& attack = m_attacks[actor];
    attack.phase = AttackPhase::Prepare;
    attack.target = target;
    attack.prepare = timing.cycle*timing.prepare;
    attack.commit = timing.cycle*timing.commit;
    attack.recovery = timing.cycle-attack.prepare-attack.commit;
    attack.remaining = attack.prepare;
    if (!player)
    {
        /** @details （詳細）攻撃開始時に照準方向を確定し、攻撃終了まで更新しない。 */
        const Vector3 direction = m_player-m_guardians[target];
        if (direction.x*direction.x+direction.z*direction.z > 0.0001f)
            m_guardianTargetYaw[target] = FacingYaw(direction);
    }
    if (player) { CancelNavigationJob(); m_path.clear(); m_hasMoveGoal = false; }
}

/** @brief （概要）攻撃段階と実際の移動に合わせて各モデルを再生する。 */
void FieldScene::UpdateCharacterAnimations(float dt)
{
    if (!m_archerReady) return;
    for (int actor=0; actor<3; ++actor)
    {
        const auto& attack = m_attacks[actor];
        const bool drawing = attack.phase == AttackPhase::Prepare || attack.phase == AttackPhase::Commit;
        const bool recovering = attack.phase == AttackPhase::Recovery;
        const bool running = !drawing && (actor == 0 ? m_hasMoveGoal : m_guardianAi[actor-1].moving);
        const aiAnimation* clip = drawing && m_attackClip ? m_attackClip :
            recovering && !running && m_recoilClip ? m_recoilClip :
            running && m_runClip ? m_runClip : m_idleClip;
        if (!clip) continue;
        const float drawDuration = attack.prepare+attack.commit;
        /** @details （詳細）後スキ中に移動しても、歩行には攻撃の再生時間を適用しない。 */
        const bool walkingClip = running && clip == m_runClip;
        const float duration = drawing ? drawDuration : recovering && !walkingClip ? attack.recovery : 0.0f;
        if (clip != m_playingClips[actor])
        {
            /** @details （詳細）攻撃への入り・反動への接続・待機への戻りを対戦と同じ補間設定でつなぐ。 */
            const float blend = drawing ? (std::min)(m_attackEntryBlend,drawDuration) :
                recovering ? (std::min)(m_attackExitBlend,attack.recovery) :
                (m_playingClips[actor] == m_runClip || m_playingClips[actor] == m_idleClip ?
                    m_locomotionBlend : m_attackExitBlend);
            /** @details （詳細）歩行は後スキの残り時間に関係なく通常速度でループする。 */
            m_characters[actor].PlayAnimation(clip,walkingClip || (!drawing && !recovering),
                duration > 0.0f ? ClipSpeed(clip,duration) : 1.0f,
                running,blend);
            m_playingClips[actor] = clip;
        }
        m_characters[actor].Update(dt);
        /** @details （詳細）引く動作は攻撃前＋攻撃確定、反動は後スキの進行率に直接同期する。 */
        if (drawing && drawDuration > 0.0f)
        {
            const float left = attack.phase == AttackPhase::Prepare ? attack.remaining+attack.commit : attack.remaining;
            m_characters[actor].SetNormalizedTime((std::clamp)(1.0f-left/drawDuration,0.0f,1.0f));
        }
        else if (recovering && attack.recovery > 0.0f && !running)
            m_characters[actor].SetNormalizedTime((std::clamp)(1.0f-attack.remaining/attack.recovery,0.0f,1.0f));
    }
}

/** @brief （概要）通常攻撃モーションの発射時刻から追尾矢を生成する。 */
void FieldScene::Fire(bool player, int target, const Vector3& direction, float firstFrameTime)
{
    if (target < 0) return;
    /** @details （詳細）敵への発射を確認しても、着弾するまで案内は閉じない。 */
    if (player && target < 2 && GameSession::Campaign().tutorialStep==FieldCampaignState::TutorialStep::Attack)
        GameSession::Campaign().tutorialArrowFired=true;
    Shot shot{};
    shot.fromPlayer = player;
    shot.order = ++m_nextShotOrder;
    shot.target = target;
    shot.position = player ? m_player + Vector3(0,25,0) : m_guardians[target] + Vector3(0,25,0);
    shot.direction = direction;
    shot.life = 1.0f;
    shot.firstFrameTime = firstFrameTime;
    m_shots.push_back(shot);
}

/** @brief （概要）通常攻撃の準備・確定・発射・後スキを元の順序で進める。 */
void FieldScene::AdvanceFieldAttacks(float dt)
{
    /** @details （詳細）攻撃前に対象が射程を出ると不発にする。攻撃確定後は射程外でも発射する。 */
    for (int actor=0; actor<3; ++actor)
    {
        auto& attack = m_attacks[actor];
        if (attack.phase == AttackPhase::Ready) continue;
        const bool fromPlayer = actor == 0;
        const int attackedTarget = attack.target;
        if (attackedTarget != AvailableTarget())
        {
            if (attack.phase == AttackPhase::Recovery)
            {
                attack.remaining -= dt;
                if (attack.remaining <= 0.0f) attack = {};
            }
            else attack = {};
            continue;
        }
        const Vector3 source = fromPlayer ? m_player : m_guardians[attackedTarget];
        const Vector3 destination = fromPlayer ?
            (attackedTarget < 2 ? m_guardians[attackedTarget] : m_structures[attackedTarget-2]) : m_player;
        if (attack.phase == AttackPhase::Prepare &&
            FlatDistance(source,destination) > (fromPlayer ? m_playerAttackRange : m_enemyAttackRange))
        {
            attack = {};
            continue;
        }
        float remainingStep = dt;
        for (int transition=0; transition<3 && attack.phase != AttackPhase::Ready; ++transition)
        {
            const float consumed = (std::min)(remainingStep,attack.remaining);
            attack.remaining -= consumed;
            remainingStep -= consumed;
            if (attack.remaining > 0.000001f) break;
            if (attack.phase == AttackPhase::Prepare)
            {
                attack.phase = AttackPhase::Commit;
                attack.remaining = attack.commit;
            }
            else if (attack.phase == AttackPhase::Commit)
            {
                /** @details （詳細）1対1と同じ攻撃確定終了時に矢を生成し、飛行後は必中で追尾する。 */
                Vector3 direction = destination-source; direction.y = 0.0f;
                if (direction.LengthSquared() > 0.001f)
                {
                    direction.Normalize();
                    Fire(fromPlayer,attackedTarget,direction,remainingStep);
                }
                attack.phase = AttackPhase::Recovery;
                attack.remaining = attack.recovery;
            }
            else attack = {};
            if (remainingStep <= 0.0f) break;
        }
    }
}

/** @brief （概要）発射済みの追尾矢を進め、建造物ダメージと遭遇命中を記録する。 */
void FieldScene::UpdateFieldShots(float dt, FieldCampaignState& state)
{
    for (auto& shot : m_shots)
    {
        if (shot.life <= 0) continue;
        if (shot.target != AvailableTarget()) { shot.life = 0; continue; }
        const Vector3 previous = shot.position;
        const Vector3 targetPosition = shot.fromPlayer ?
            (shot.target < 2 ? m_guardians[shot.target] : m_structures[shot.target-2]) : m_player;
        const bool characterTarget = !shot.fromPlayer || shot.target < 2;
        const Vector3 impact = targetPosition + Vector3(0,characterTarget ? m_bodyHeight*0.5f : 25.0f,0);
        Vector3 travel = impact-previous;
        const float distance = travel.Length();
        /** @details （詳細）発射したフレームだけ残り時間を使い、矢が発射前から飛んだ扱いにならないようにする。 */
        const float flightTime = shot.firstFrameTime >= 0.0f ? shot.firstFrameTime : dt;
        shot.firstFrameTime = -1.0f;
        const float step = 600.0f*flightTime;
        /** @details （詳細）発射後は現在の対象位置へ向きを更新する。壁で止めず、到達時に必ず命中させる。 */
        if (distance > 0.001f) { travel /= distance; shot.direction = travel; }
        float hitDistance = (std::max)(0.0f,distance-18.0f);
        bool hit = distance <= step+18.0f;
        if (characterTarget)
        {
            /** @details （詳細）移動区間とカプセルを照合し、高速の矢が通り抜けても命中する。 */
            const auto capsule=GM31::GE::Collision::SetBoundingCapsule(
                targetPosition+Vector3(0,m_bodyRadius,0),
                targetPosition+Vector3(0,m_bodyHeight-m_bodyRadius,0),m_bodyRadius);
            GM31::GE::Collision::BoundingSphere point{};
            point.center=previous; point.radius=0.0f;
            if (GM31::GE::Collision::CollisionSphereCapsule(point,capsule)) { hit=true; hitDistance=0.0f; }
            else hit = distance > 0.001f &&
                GM31::GE::Collision::CollisionRayCapsule(previous,shot.direction,capsule,hitDistance) &&
                hitDistance <= step;
        }
        const float fraction = step > 0.0f ? (std::clamp)(hitDistance/step,0.0f,1.0f) : 0.0f;
        shot.position = hit ? previous+shot.direction*hitDistance : previous+shot.direction*step;
        m_arrowTrail.Track(shot.order,previous,shot.position,shot.fromPlayer);
        if (!hit) continue;
        shot.life = 0;
        if (shot.fromPlayer && shot.target >= 2)
        {
            state.DamageStructure(shot.target-2, 100);
            if (state.structureHp[shot.target-2] == 0)
                m_navigationGrid.RemoveObstacle(m_structures[shot.target-2],40.0f);
            if (state.structureHp[1] == 0) m_nexusEndHold=0.8f;
        }
        else
        {
            const float impactTime = m_time-flightTime+flightTime*fraction;
            if (m_firstImpactTime < 0.0f || impactTime < m_firstImpactTime)
            {
                m_firstImpactTime = impactTime;
                m_firstHit = shot.fromPlayer ? FieldCampaignState::FirstHit::Player : FieldCampaignState::FirstHit::Enemy;
            }
            if (shot.fromPlayer) m_playerHit = true;
            else m_enemyHit = true;
            m_encounterGuardian = shot.target;
        }
    }
    m_shots.erase(std::remove_if(m_shots.begin(), m_shots.end(),
        [](const Shot& shot) { return shot.life <= 0; }), m_shots.end());

}

