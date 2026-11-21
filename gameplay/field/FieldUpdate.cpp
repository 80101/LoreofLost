/** @file
 * @brief （概要）フィールドの更新順と遭遇・攻略の進行。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "FieldConstants.h"
#include "FieldMath.h"
#include "../session/GameSession.h"
#include "../../ui/UiRuntime.h"
#include "../../system/scene/SceneManager.h"
#include "../../system/input/InputManager.h"
#include "../battle/MatchCombatRules.h"
#include "../../system/imgui/imgui.h"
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

/** @brief （概要）入力・守備AI・攻撃・探索・安全移動・着弾を既存の順に更新する。 */
void FieldScene::update(uint64_t delta)
{
    const Vector3 tutorialPreviousPosition=m_player;
    /** @brief （概要）HP演出は描画回数ではなく更新終了時の経過時間で進める。
     * @details （詳細）遭遇演出などの早期returnでも、最新HPの反映後に一度だけ実行する。 */
    const auto finishBars=[this,delta,tutorialPreviousPosition](void*)
    {
        /** @details （詳細）クリックだけではなく、安全判定を通った実際の移動距離で次の案内へ進める。 */
        auto& tutorial=GameSession::Campaign();
        if (tutorial.tutorialStep==FieldCampaignState::TutorialStep::Move)
        {
            tutorial.tutorialMoveDistance+=FlatDistance(tutorialPreviousPosition,m_player);
            if (tutorial.tutorialMoveDistance>=20.0f) tutorial.tutorialStep=FieldCampaignState::TutorialStep::Attack;
        }
        /** @details （詳細）移動・着弾・攻略状態を反映し終えた時点で更新する。早期returnでも暗転中の案内を確実に隠す。 */
        UpdateObjectiveHud((std::min)(0.05f,static_cast<float>(delta)/1000000.0f));
        const auto& campaign=GameSession::Campaign();
        for(size_t i=0;i<m_healthBars.size();++i)
        {
            if(!m_healthBars[i]) continue;
            const int hp=i==0 ? (campaign.encounterPending ? campaign.encounter.playerHp : campaign.playerHp) :
                i<3 ? m_guardianPreviewHp[i-1] : campaign.structureHp[i-3];
            m_healthBars[i]->SetHP(hp);
            m_healthBars[i]->update(delta);
        }
    };
    std::unique_ptr<void,decltype(finishBars)> barUpdate(this,finishBars);
    /** @details （詳細）入力のマイクロ秒を秒へ変換する。長い停止の直後に移動・攻撃が大きく飛ばないよう、1回分を0.05秒に制限する。 */
    const float dt = (std::min)(0.05f, static_cast<float>(delta)/1000000.0f);
    m_time += dt;
    auto& input = CInputManager::GetInstance();
    auto& state = GameSession::Campaign();
    if (m_nexusEndHold >= 0.0f)
    {
        m_nexusEndHold -= dt;
        /** @details （詳細）結果画面への移動は、最後の目標が達成表示から退場するまで待つ。
         * 演出時間を調整しても途中で切れず、パネルを非表示にした場合は待たない。 */
        if (m_nexusEndHold <= 0.0f)
        {
            m_nexusEndHold=0;
            if (m_objectiveHud.IsCompletionAnimationFinished()) SceneManager::SetCurrentScene("ResultScene");
        }
        return;
    }
    if (m_encounterHold >= 0.0f)
    {
        /** @details （詳細）同時命中の確定後、HP減少を見せてから暗転する。 */
        m_encounterHold -= dt;
        if (m_encounterHold <= 0.0f) { m_encounterHold = -1.0f; m_encounterFade = 0.0f; }
        return;
    }
    /** @details （詳細）遭遇確定後は操作を止めて暗転し、暗転完了後に対戦を読み込む。 */
    if (m_encounterFade >= 0.0f)
    {
        m_encounterFade += dt;
        if (m_encounterFade >= 0.45f)
        {
            state.returnX=m_player.x; state.returnZ=m_player.z;
            SceneManager::SetCurrentScene("BattleScene");
        }
        return;
    }
    if (m_returnFade > 0.0f)
    {
        m_returnFade=(std::max)(0.0f,m_returnFade-dt);
        return;
    }
    m_arrowTrail.Advance(dt);
    /** @details （詳細）描画に使うカメラを先に確定し、同じ行列からクリック地点を求める。 */
    const bool settingsCapturingMouse = UiRuntime::WantCaptureMouse() || ImGui::GetIO().WantTextInput;
    /** @details （詳細）ミニマップ操作を先に処理し、同じクリックで背後の敵選択や移動をしない。 */
    const bool miniMapCapturingMouse = UpdateMiniMapInput(settingsCapturingMouse);
    const bool uiCapturingMouse = settingsCapturingMouse || miniMapCapturingMouse;
    UpdateFieldCamera(dt,uiCapturingMouse);
    const bool hasMouseGround = GetMouseGroundPosition(m_mouseWorld);
    m_clickIndicator.update(delta);
    m_hoverTarget = uiCapturingMouse ? -1 : PickTarget();
    m_selectedOutlineRemaining = (std::max)(0.0f,m_selectedOutlineRemaining-dt);
    if (m_selectedTarget != AvailableTarget())
    {
        m_selectedTarget = -1;
        m_selectedOutlineRemaining = 0.0f;
    }

    /** @details （詳細）攻撃時間の更新→最新入力→探索→移動の順に処理する。
     * 新規入力で用意できた区間を同じフレームで歩く。フレーム開始時に攻撃で拘束されていた場合は移動させない。 */
    const bool attackMovementLocked=m_attacks[0].phase==AttackPhase::Prepare || m_attacks[0].phase==AttackPhase::Commit;
    const int target = AvailableTarget();
    m_target = target;
    /** @details （詳細）攻撃段階を進める前に帰還条件を評価し、攻撃前の中断と確定後の維持を区別する。 */
    UpdateGuardians(dt);
    const Vector3 targetPos = target < 0 ? m_player :
        (target < 2 ? m_guardians[target] : m_structures[target-2]);
    AdvanceFieldAttacks(dt);
    if (!uiCapturingMouse && input.IsKeyTriggered(DIK_A)) m_attackMoveArmed = true;
    const bool rightClick = !uiCapturingMouse && input.IsMouseTriggered(CInputManager::MOUSE_RIGHT);
    const bool attackMoveClick = !uiCapturingMouse && m_attackMoveArmed &&
        input.IsMouseTriggered(CInputManager::MOUSE_LEFT);
    if (rightClick || attackMoveClick)
    {
        /** @details （詳細）最新クリックで測定を開始する。移動不要の指示は下で測定対象から除く。 */
        m_clickReactionStart=std::chrono::steady_clock::now();
        m_clickReactionPending=true;
        m_attackMoveArmed = false;
        const int picked = m_hoverTarget;
        if (picked >= 0)
        {
            CancelNavigationJob();
            /** @details （詳細）攻撃前の別対象への指示は中断するが、確定後の矢は発射する。 */
            if (m_attacks[0].phase == AttackPhase::Prepare && m_orderedTarget != picked)
                m_attacks[0] = {};
            m_attackMoveActive = false;
            /** @details （詳細）直接クリックした瞬間から太くし、時間経過でホバー幅へ戻す。 */
            m_selectedTarget = picked;
            m_selectedOutlineRemaining = kSelectedOutlineSeconds;
            m_orderedTarget = picked;
            if (FlatDistance(m_player,targetPos) > m_playerAttackRange)
            {
                /** @details （詳細）建造物は中心が歩行不可のため、射程内の最短地点へ移動する。 */
                if (picked >= 2)
                {
                    if (!SetStructureAttackPath(targetPos)) m_orderedTarget = -1;
                }
                else SetMovePath(targetPos);
            }
            else { m_path.clear(); m_hasMoveGoal = false; m_clickReactionPending=false; }
        }
        else if (hasMouseGround)
        {
            if (m_attacks[0].phase == AttackPhase::Prepare) m_attacks[0] = {};
            m_orderedTarget = -1;
            m_attackMoveActive = attackMoveClick;
            m_attackMoveClickPosition = m_mouseWorld;
            SetMovePath(m_mouseWorld);
            /** @brief （概要）移動先の補正とは別に、クリックした場所自体の歩行可否を知らせる。
             * @details （詳細）床なし・グリッド外・歩行不可は警告マーカーにする。移動ルールは変えず、代替地点にはマーカーを追加しない。 */
            const Node* clickedNode=m_navigationGrid.GetNodeFromWorld(m_mouseWorld);
            float clickedHeight=0;
            const bool blocked=!clickedNode || !clickedNode->walkable ||
                !m_floorCollision.GetGroundHeight(m_mouseWorld.x,m_mouseWorld.z,clickedHeight);
            if (blocked) m_clickIndicator.ShowBlocked(m_mouseWorld,m_cameraBaseHeight);
            else m_clickIndicator.Show(m_mouseWorld,attackMoveClick);
        }
        else m_clickReactionPending=false;
    }
    /** @details （詳細）左クリック待ちの間は対象上でも攻撃移動カーソルを優先する。 */
    if (auto* cursor = SceneManager::GetMouseCursor())
        cursor->SetCursorType(m_attackMoveArmed ? MouseCursor::CursorType::AttackMove :
            (m_hoverTarget >= 0 ? MouseCursor::CursorType::EnemyHover : MouseCursor::CursorType::Normal));
    /** @details （詳細）地面への攻撃移動では、射程内でクリック地点に最も近い対象を指定する。 */
    if (m_attackMoveActive && m_attacks[0].phase != AttackPhase::Commit)
    {
        float bestDistanceSq = FLT_MAX;
        if (target >= 0 && MatchCombat::ConsiderAttackMoveTarget(m_player, m_attackMoveClickPosition,
            targetPos, m_playerAttackRange, bestDistanceSq))
        {
            m_attackMoveActive = false;
            m_orderedTarget = target;
            CancelNavigationJob();
            m_path.clear();
            m_hasMoveGoal = false;
        }
        else if (!m_hasMoveGoal && !HasNavigationJob()) m_attackMoveActive = false;
    }
    if (m_orderedTarget >= 0 && m_orderedTarget != target)
        m_orderedTarget = -1;
    if (m_orderedTarget == target && target >= 0)
    {
        if (FlatDistance(m_player,targetPos) > m_playerAttackRange && !m_hasMoveGoal && !HasNavigationJob())
        {
            if (target >= 2)
            {
                /** @details （詳細）到達できなければ指示を終え、毎フレームの再探索を防ぐ。 */
                if (!SetStructureAttackPath(targetPos)) m_orderedTarget = -1;
            }
            else SetMovePath(targetPos);
        }
        else if (FlatDistance(m_player,targetPos) <= m_playerAttackRange)
        {
            CancelNavigationJob();
            m_hasMoveGoal = false;
            m_path.clear();
            Vector3 shotDirection = targetPos-m_player;
            shotDirection.y = 0.0f;
            if (m_attacks[0].phase == AttackPhase::Ready && shotDirection.LengthSquared() > 0.001f)
            {
                shotDirection.Normalize();
                m_playerTargetYaw = FacingYaw(shotDirection);
                StartAttack(true,target);
                m_hasMoveGoal = false;
            }
        }
    }
    /** @details （詳細）そのフレームの最新入力を処理してから、時間予算内だけ探索を進める。 */
    UpdateNavigationJob();
    MoveFieldPlayer(dt,attackMovementLocked);
    /** @details （詳細）開始地点では1秒に1HP回復し、離れたら端数を消す。 */
    if (FlatDistance(m_player, m_playerStart) < 70.0f && state.playerHp < FieldCampaignState::kCharacterMaxHp)
    {
        m_healProgress += dt;
        if (m_healProgress >= 1.0f) { state.playerHp=(std::min)(FieldCampaignState::kCharacterMaxHp,state.playerHp+100); m_healProgress -= 1.0f; }
    }
    else m_healProgress = 0.0f;


    /** @details （詳細）攻撃による停止を除き、経路がなく計算を待った時間を測る。 */
    if (HasNavigationJob() && m_navigationJob.phase!=NavigationJob::Phase::Smooth && !m_hasMoveGoal &&
        m_attacks[0].phase!=AttackPhase::Prepare && m_attacks[0].phase!=AttackPhase::Commit)
    { m_navigationWaitMs+=dt*1000.0; m_navigationLongestWaitMs=(std::max)(m_navigationLongestWaitMs,m_navigationWaitMs); }
    else m_navigationWaitMs=0;
    /** @details （詳細）移動中は進行方向へ、攻撃中は開始時の向きへ滑らかに回す。帰還中はプレイヤーへ向き直さない。 */
    for (std::size_t i=0; i<m_guardians.size(); ++i)
    {
        m_guardianYaw[i] = SmoothYaw(m_guardianYaw[i],m_guardianTargetYaw[i],dt);
    }
    m_playerYaw = SmoothYaw(m_playerYaw,m_playerTargetYaw,dt);
    UpdateCharacterAnimations(dt);

    UpdateFieldShots(dt,state);

    /** @details （詳細）先着から50ms待ち、両方当たった場合は敵だけを減らす。 */
    if (m_firstImpactTime >= 0.0f && m_time-m_firstImpactTime >= kSimultaneousWindow)
    {
        state.returnX=m_player.x; state.returnZ=m_player.z;
        state.BeginEncounter(m_encounterGuardian,FieldCampaignState::kCharacterMaxHp,m_playerHit,m_enemyHit,m_firstHit);
        /** @details （詳細）先に敵から攻撃された場合も、最初の対戦前に勝利条件を知らせる。 */
        if (state.tutorialStep==FieldCampaignState::TutorialStep::Move || state.tutorialStep==FieldCampaignState::TutorialStep::Attack)
            state.tutorialStep=FieldCampaignState::TutorialStep::BattleIntro;
        m_guardianPreviewHp[m_encounterGuardian]=state.encounter.enemyHp;
        m_encounterHold=0.65f;
    }
}


