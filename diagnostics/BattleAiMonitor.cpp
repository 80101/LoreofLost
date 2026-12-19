/** @file
 * @brief （概要）F3で表示する、対戦設定から独立したDebug専用の敵AI監視パネル。
 * @details （詳細）描画時に現在値と既存の判断記録を読むだけで、採点・経路探索・入力指示・設定保存は行わない。
 */
#include "../scene/BattleScene.h"

#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
#include "../gameplay/session/GameSession.h"
#include "../ui/battle/BattleUiText.h"
#include "../system/imgui/imgui.h"
#include <algorithm>
#include <cmath>

namespace {
using BattleUiDetail::UiUtf8;
/** @brief （概要）状態機械の意図を表示名へ変換する。攻撃の準備・確定などの動作段階とは分ける。
 * @param state （引数）現在の行動意図。
 * @return （戻り値）UTF-8の静的な表示文字列。 */
const char* IntentName(AiStateMachine::State state){
    using State=AiStateMachine::State;
    switch(state){
    case State::Attack:return UiUtf8(u8"プレイヤーを攻撃");
    case State::Retreat:return UiUtf8(u8"撤退・自陣へ帰還");
    case State::Resource:return UiUtf8(u8"資源取得・出現待ち");
    case State::Defend:return UiUtf8(u8"迎撃・位置取り");
    case State::Poke:return UiUtf8(u8"Qで牽制");
    case State::ContestResource:return UiUtf8(u8"資源の取得を妨害");
    case State::Dodge:return UiUtf8(u8"Qを回避");
    default:return UiUtf8(u8"未判定");
    }
}
}

void BattleScene::DrawAiMonitor()
{
    /** @details （詳細）キーリピートを使わず1回の押下で切り替える。対戦設定の開閉・前後切替には触れない。 */
    if(ImGui::IsKeyPressed(ImGuiKey_F3,false))m_aiMonitorVisible=!m_aiMonitorVisible;
    if(!m_aiMonitorVisible)return;
    const auto* viewport=ImGui::GetMainViewport();
    if(!viewport||viewport->Size.x<=0||viewport->Size.y<=0)return;
    const BossEnemy* boss=nullptr;
    for(const auto& enemy:m_enemies)if((boss=dynamic_cast<const BossEnemy*>(enemy.get())))break;

    const char* action=IntentName(m_aiStateMachine.GetState());
    const char* reason=m_aiReason.empty() ? UiUtf8(u8"通常判断待ち") : m_aiReason.c_str();
    if(m_practice.Active()){
        action=UiUtf8(u8"練習相手として待機");reason=UiUtf8(u8"通常AIは停止し、現在の課題に必要な動作だけを実行");
        if(m_practice.step==BattlePracticeState::Step::NormalSpacing)
            action=m_practice.counterRemaining>0 ? UiUtf8(u8"練習：反撃を待つ") : UiUtf8(u8"練習：通常攻撃を実行");
        else if(m_practice.step==BattlePracticeState::Step::Spacing)action=UiUtf8(u8"練習：Q回避と反撃");
    }else if(m_enemyFlowerGoal&&boss&&boss->GetHealingFlowerTarget())action=UiUtf8(u8"回復花を取得");
    if(!m_matchStarted){action=UiUtf8(u8"開始待ち");reason=UiUtf8(u8"開戦まで通常AIは動かない");}
    if(m_spacingMatchEnded){action=UiUtf8(u8"決着");reason=UiUtf8(u8"試合終了後は新しい行動を開始しない");}
    if(!boss){action=UiUtf8(u8"対象なし");reason=UiUtf8(u8"監視対象の敵がいない");}
    else if(boss->IsDead()){action=UiUtf8(u8"死亡");reason=UiUtf8(u8"死亡動作・決着処理中");}

    /** @details （詳細）履歴は表示中の行動変更だけを最大3件保持する。0.4は状態見出しを強調する実秒数。
     * ゲームの戦闘時計には依存させず、AIの判断維持時間・停止時間へ影響を与えない。 */
    const double now=ImGui::GetTime();
    if(m_aiMonitorLastAction!=action){
        m_aiMonitorLastAction=action;m_aiMonitorChangedAt=now;
        m_aiMonitorChanges.push_front(action);
        if(m_aiMonitorChanges.size()>3)m_aiMonitorChanges.pop_back();
    }
    const bool highlight=now-m_aiMonitorChangedAt<.4;
    /** @details （詳細）1280×720を基準に初期340×270px、余白12px。メイン画面内に置き、独立したOS窓へ保存しない。
     * 初期化はシーンごとに一度だけ。F3で隠しても手動移動した位置を実行中は保つ。 */
    const float scale=std::clamp((std::min)(viewport->Size.x/1280.f,viewport->Size.y/720.f),.6f,1.3f);
    ImGui::SetNextWindowViewport(viewport->ID);
    if(!m_aiMonitorPositioned){
        ImGui::SetNextWindowPos({viewport->Pos.x+12*scale,viewport->Pos.y+12*scale});
        ImGui::SetNextWindowSize({340*scale,270*scale});m_aiMonitorPositioned=true;
    }
    ImGui::SetNextWindowSizeConstraints({280*scale,180*scale},{430*scale,420*scale});
    ImGui::SetNextWindowBgAlpha(.93f);
    const auto flags=ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|
        ImGuiWindowFlags_NoNavInputs|ImGuiWindowFlags_NoNavFocus|ImGuiWindowFlags_NoDocking;
    if(ImGui::Begin(UiUtf8(u8"敵AIモニター / F3###BattleAiMonitor"),&m_aiMonitorVisible,flags)){
        ImGui::SetWindowFontScale(.85f*scale);
        const int selected=GameSession::Opponent().type;
        const bool direct=GameSession::Campaign().directBattle&&selected>=0&&selected<3;
        const bool behavior=direct||m_spacingSettings.aiBehaviorEnabled;
        const char* types[]={UiUtf8(u8"追撃型"),UiUtf8(u8"資源型"),UiUtf8(u8"迎撃型")};
        const char* legacy[]={UiUtf8(u8"旧AI：標準"),UiUtf8(u8"旧AI：キル優先"),UiUtf8(u8"旧AI：資源優先"),UiUtf8(u8"旧AI：改良型")};
        ImGui::TextUnformatted(m_practice.Active() ? UiUtf8(u8"チュートリアルの補助動作") : behavior ?
            types[std::clamp(direct ? selected : m_spacingSettings.aiBehaviorType,0,2)] : legacy[std::clamp(m_spacingSettings.aiStyle,0,3)]);
        ImGui::Separator();
        ImGui::TextColored(highlight ? ImVec4(1,.82f,.3f,1) : ImVec4(.65f,.88f,1,1),UiUtf8(u8"行動：%s"),action);

        const char* motion=UiUtf8(u8"待機");
        const char* constraint=UiUtf8(u8"行動可能");
        const bool paused=m_gameMenu.Paused();
        const bool stopped=m_debugEnemyStopped&&!m_practice.Active()&&boss&&!boss->IsDead()&&m_matchStarted&&!m_spacingMatchEnded;
        if(boss&&m_matchStarted&&!m_spacingMatchEnded&&!boss->IsDead()){
            Vector3 travel=boss->getPos()-m_enemyFrameStart;travel.y=0;
            if(travel.LengthSquared()>.000001f)motion=UiUtf8(u8"移動中");
            if(boss->IsSpacingAttackRecovery())motion=travel.LengthSquared()>.000001f ? UiUtf8(u8"通常攻撃：後隙・移動中") : UiUtf8(u8"通常攻撃：後隙");
            if(boss->IsSpacingAttackPreparing()){motion=UiUtf8(u8"通常攻撃：準備");constraint=UiUtf8(u8"通常攻撃の動作固定");}
            if(boss->IsSpacingAttackCommitted()){motion=UiUtf8(u8"通常攻撃：確定");constraint=UiUtf8(u8"発射完了まで動作固定");}
            if(m_enemyPoke.recoveryTimer>0){motion=UiUtf8(u8"Q：反動");constraint=UiUtf8(u8"Q反動で行動固定");}
            if(m_enemyPoke.windingUp){motion=UiUtf8(u8"Q：発射準備");constraint=UiUtf8(u8"Qの方向・動作を固定");}
            if(m_aiIntentRemaining>0&&!boss->IsSpacingMatchWindup()&&!m_enemyPoke.windingUp&&m_enemyPoke.recoveryTimer<=0)
                constraint=UiUtf8(u8"行動維持中（再判断前）");
            if(m_hitStop.IsActive()){motion=UiUtf8(u8"ヒットストップ");constraint=UiUtf8(u8"一時的な動作停止");}
        }
        if(!m_matchStarted||m_spacingMatchEnded)constraint=UiUtf8(u8"通常行動の更新停止");
        if(boss&&boss->IsDead())motion=UiUtf8(u8"死亡動作");
        if(stopped){motion=UiUtf8(u8"開発用停止");constraint=UiUtf8(u8"対戦設定の敵停止が有効");}
        if(paused){motion=UiUtf8(u8"一時停止");constraint=UiUtf8(u8"試合中メニューを表示中");}
        ImGui::Text(UiUtf8(u8"動作：%s"),motion);
        const char* target=UiUtf8(u8"なし（位置取り）");
        if(boss){
            using Target=BossEnemy::SpacingAttackTarget;
            switch(boss->GetSpacingAttackTargetForDisplay(m_resource.GetGeneration())){
            case Target::Player:target=UiUtf8(u8"プレイヤー");break;
            case Target::Resource:target=UiUtf8(u8"紫の資源");break;
            case Target::Flower:target=UiUtf8(u8"回復花");break;
            default:break;
            }
        }
        if(m_enemyPoke.windingUp||m_enemyPoke.recoveryTimer>0)target=UiUtf8(u8"固定射線（Q）");
        ImGui::Text(UiUtf8(u8"対象：%s"),target);
        ImGui::TextWrapped(UiUtf8(u8"理由：%s"),reason);
        if(boss&&m_player){
            Vector3 distance=boss->getPos()-m_player->getPos();distance.y=0;
            ImGui::Text(UiUtf8(u8"実距離 %.1f / 通常射程 %.1f"),distance.Length(),m_spacingSettings.attackRange);
            if(boss->CanStartSpacingAttack())ImGui::TextUnformatted(UiUtf8(u8"通常攻撃：使用可能"));
            else ImGui::Text(UiUtf8(u8"通常攻撃：待ち %.2f秒"),(std::max)(0.f,boss->GetSpacingAttackCooldown()));
            ImGui::SameLine();
            if(m_enemyPoke.windingUp)ImGui::TextUnformatted(UiUtf8(u8"/ Q：準備中"));
            else if(m_enemyPoke.recoveryTimer>0)ImGui::TextUnformatted(UiUtf8(u8"/ Q：反動中"));
            else if(m_enemyPoke.cooldownTimer<=0)ImGui::TextUnformatted(UiUtf8(u8"/ Q：使用可能"));
            else ImGui::Text(UiUtf8(u8"/ Q：待ち %.2f秒"),m_enemyPoke.cooldownTimer);
        }
        ImGui::TextWrapped(UiUtf8(u8"制約：%s"),constraint);
        if(ImGui::CollapsingHeader(UiUtf8(u8"詳細・表示中の変更履歴"))){
            ImGui::Text(UiUtf8(u8"行動維持 %.2f秒（戦闘時間）"),(std::max)(0.f,m_aiIntentRemaining));
            if(!m_aiObservations.empty())ImGui::Text(UiUtf8(u8"判断に使う観測：%.2f秒前"),(std::max)(0.f,m_aiTime-m_aiObservations.front().time));
            if(boss){const auto goal=boss->GetSpacingMovementGoal();ImGui::Text(UiUtf8(u8"移動指示 X %.1f / Z %.1f"),goal.x,goal.z);}
            ImGui::TextUnformatted(UiUtf8(u8"表示中の直近3変更（新しい順）"));
            for(const auto& change:m_aiMonitorChanges)ImGui::BulletText("%s",change.c_str());
            /** @details （詳細）固定例・閲覧固定の値は参照せず、実際に通常行動を採点した最新記録だけを使う。
             * 監視のための再採点は行わず、点数は採点時刻付きの過去の判断として明示する。 */
            const AiDiagnosticFrame* scored=nullptr;
            for(auto it=m_aiDiagnosticHistory.rbegin();it!=m_aiDiagnosticHistory.rend();++it)
                if(!it->synthetic&&it->legacyScoresCurrent){scored=&*it;break;}
            if(!m_practice.Active()&&scored&&m_aiUtilityHasResult){
                ImGui::Separator();
                ImGui::Text(UiUtf8(u8"最終採点 %.2f秒 / %.2f秒前"),scored->input.time,(std::max)(0.f,m_aiTime-scored->input.time));
                ImGui::TextUnformatted(UiUtf8(u8"実際の通常判断の点数（現在動作とは別）"));
                for(const auto& score:scored->legacyScores.scores)if(score.available)
                    ImGui::Text("%s: %.3f%s",IntentName(score.state),score.value,
                        score.state==scored->legacyScores.choice ? " *" : "");
            }else ImGui::TextUnformatted(UiUtf8(u8"通常行動の採点記録なし／練習中"));
        }
        ImGui::SetWindowFontScale(1.f);
    }
    ImGui::End();
}
#endif
