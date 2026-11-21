#include "../gameplay/session/GameSession.h"
#include "FieldScene.h"
#include "../system/scenemanager.h"
#include "../system/RuntimePaths.h"
#include "../system/imgui/imgui.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>

namespace
{
    /** @brief （概要）高さの違いに影響されず、守備範囲や射程を比較する。 */
    float DistanceXZ(const Vector3& a,const Vector3& b)
    { const float x=a.x-b.x,z=a.z-b.z; return std::sqrt(x*x+z*z); }
}

void FieldScene::LoadGuardianSettings()
{
    std::ifstream input(RuntimePaths::Settings("field_guardian_ai.txt"));
    int version=0,enabled=0;
    auto settings=m_guardianSettings;
    if (!(input>>version>>enabled) || (version!=1 && version!=2) || (enabled!=0 && enabled!=1)) return;
    for (auto& s:settings)
    {
        if (!(input>>s.vision>>s.speed>>s.chaseSeconds>>s.leash>>s.arrival>>s.repathSeconds>>s.repathDistance)) return;
        FieldGuardianAi::Sanitize(s);
    }
    /** @details （詳細）2体分を読み切った場合だけ反映し、途中までのファイルで片方だけ変わることを防ぐ。 */
    m_guardianSettings=settings;
    m_enemyAttackEnabled=enabled!=0;
    /** @details （詳細）旧形式の行動設定はそのまま使い、新形式にだけ対象選択と範囲表示を追加する。
     * 表示設定が途中までしか読めない場合は、表示だけ初期値を維持する。 */
    if (version==2)
    {
        int selected=0;
        auto visibility=m_guardianRangeVisibility;
        if (!(input>>selected) || selected<0 || selected>=static_cast<int>(visibility.size())) return;
        for (auto& v:visibility)
        {
            int vision=0,attack=0,leash=0;
            if (!(input>>vision>>attack>>leash) || (vision!=0 && vision!=1) ||
                (attack!=0 && attack!=1) || (leash!=0 && leash!=1)) return;
            v.vision=vision!=0; v.attack=attack!=0; v.leash=leash!=0;
        }
        m_selectedGuardian=selected; m_guardianRangeVisibility=visibility;
    }
}

void FieldScene::BeginGuardianRoute(size_t i,bool returning)
{
    auto& r=m_guardianAi[i];
    const size_t count=static_cast<size_t>(m_navigationGrid.GetWidth())*m_navigationGrid.GetHeight();
    r.cost.resize(count); r.parent.resize(count); r.seen.resize(count,0);
    if (++r.epoch==0) { std::fill(r.seen.begin(),r.seen.end(),0); r.epoch=1; }
    r.start=m_guardians[i]; r.goal=returning ? m_guardianHomes[i] : m_player;
    r.lastGoal=r.goal; r.returning=returning; r.seed=0; r.waiting=false; r.probe.active=false;
    r.open.clear(); r.reversed.clear(); m_enemyPaths[i].clear(); r.pathIndex=0;
    r.jobStamp=MakeCertifiedSegment(r.start,r.start).stamp; r.routeStamp.valid=false;
    r.phase=count && m_staticNavigationReady ? GuardianRuntime::Phase::Seeds : GuardianRuntime::Phase::Failed;
    r.retryRemaining=m_guardianSettings[i].repathSeconds;
    ++r.requests;
}

void FieldScene::StepGuardianRoute(size_t i)
{
    auto& r=m_guardianAi[i];
    using Phase=GuardianRuntime::Phase;
    const int width=m_navigationGrid.GetWidth();
    const auto nodeAt=[&](int index) { return m_navigationGrid.GetNode(index%width,index/width); };
    const auto indexOf=[&](Node* node) { return node->z*width+node->x; };
    const auto valid=[&](Node* node)
    {
        if (!node || !node->walkable) return false;
        const size_t index=indexOf(node);
        return index<m_safeNodeCache.size() && m_safeNodeCache[index]==1 &&
            (r.returning || DistanceXZ(node->worldPos,m_structures[i])<m_guardianSettings[i].leash);
    };
    const auto push=[&](int index,float cost,int parent)
    {
        if (r.seen[index]==r.epoch && r.cost[index]<=cost) return;
        r.seen[index]=r.epoch; r.cost[index]=cost; r.parent[index]=parent;
        const float stop=r.returning ? 0.0f : m_enemyAttackRange*0.9f;
        r.open.emplace_back(cost+(std::max)(0.0f,DistanceXZ(nodeAt(index)->worldPos,r.goal)-stop),index);
        std::push_heap(r.open.begin(),r.open.end(),std::greater<NavigationJob::Entry>());
    };
    if (r.probe.active) { StepNavigationProbe(&r.probe); return; }
    if (r.waiting)
    {
        r.waiting=false;
        if (r.phase==Phase::Seeds)
        {
            if (r.probe.safe) push(r.pending,DistanceXZ(r.start,nodeAt(r.pending)->worldPos),-1);
            ++r.seed;
        }
        else if (r.phase==Phase::Connect)
        {
            if (r.probe.safe) { r.trace=r.pending; r.phase=Phase::Trace; }
            else r.phase=Phase::Search;
            return;
        }
    }
    switch (r.phase)
    {
    case Phase::Seeds:
        if (r.seed>=9)
        {
            if (r.open.empty()) { r.phase=Phase::Failed; ++r.failures; }
            else r.phase=Phase::Search;
            return;
        }
        if (Node* source=m_navigationGrid.GetNodeFromWorld(r.start))
        {
            Node* candidate=m_navigationGrid.GetNode(source->x+r.seed%3-1,source->z+r.seed/3-1);
            if (valid(candidate))
            {
                r.pending=indexOf(candidate); r.waiting=true;
                BeginNavigationProbe(r.start,candidate->worldPos,&r.probe);
                return;
            }
        }
        ++r.seed;
        return;
    case Phase::Search:
    {
        if (r.open.empty()) { r.phase=Phase::Failed; ++r.failures; return; }
        std::pop_heap(r.open.begin(),r.open.end(),std::greater<NavigationJob::Entry>());
        const auto entry=r.open.back(); r.open.pop_back();
        Node* current=nodeAt(entry.second);
        if (!valid(current)) return;
        const float stop=r.returning ? 0.0f : m_enemyAttackRange*0.9f;
        const float heuristic=(std::max)(0.0f,DistanceXZ(current->worldPos,r.goal)-stop);
        if (entry.first>r.cost[entry.second]+heuristic+0.001f) return;
        ++r.expanded;
        if (!r.returning && DistanceXZ(current->worldPos,r.goal)<=stop)
        { r.trace=entry.second; r.phase=Phase::Trace; return; }
        if (r.returning && DistanceXZ(current->worldPos,r.goal)<=30.0f)
        {
            r.pending=entry.second; r.waiting=true; r.phase=Phase::Connect;
            BeginNavigationProbe(current->worldPos,r.goal,&r.probe);
            return;
        }
        /** @details （詳細）床・全身・壁を調べ直さず、ロード時に確認済みの8近傍の辺だけを展開する。
         * 建造物による禁止と斜めの角抜けは現在のグリッドでも確認する。 */
        const size_t index=entry.second;
        for (int dz=-1;dz<=1;++dz) for (int dx=-1;dx<=1;++dx)
        {
            if (!dx && !dz) continue;
            Node* next=m_navigationGrid.GetNode(current->x+dx,current->z+dz);
            if (!valid(next) || m_safeEdgeCache[index][(dz+1)*3+dx+1]!=1) continue;
            if (dx && dz)
            {
                Node* x=m_navigationGrid.GetNode(current->x+dx,current->z);
                Node* z=m_navigationGrid.GetNode(current->x,current->z+dz);
                if (!x || !z || !x->walkable || !z->walkable) continue;
            }
            push(indexOf(next),r.cost[index]+DistanceXZ(current->worldPos,next->worldPos),entry.second);
        }
        return;
    }
    case Phase::Trace:
        if (r.trace>=0)
        { r.reversed.push_back(m_groundedNodeCache[r.trace]); r.trace=r.parent[r.trace]; }
        else r.phase=Phase::Finish;
        return;
    case Phase::Finish:
        /** @details （詳細）探索中はその敵を停止させるため、検査した始点と実際の始点が一致する。
         * 復元は別バッファへ行い、未完成の経路を歩かせない。 */
        m_enemyPaths[i].assign(r.reversed.rbegin(),r.reversed.rend());
        m_enemyPaths[i].insert(m_enemyPaths[i].begin(),r.start);
        if (r.returning) m_enemyPaths[i].push_back(r.probe.previous);
        r.pathIndex=1; r.routeStamp=r.jobStamp; r.phase=Phase::Idle;
        return;
    default: return;
    }
}

void FieldScene::UpdateGuardians(float dt)
{
    using State=FieldGuardianAi::State;
    using Phase=GuardianRuntime::Phase;
    RefreshNavigationCache();
    const int active=AvailableTarget();
    /** @details （詳細）敵2体を合計約0.6msの探索予算で処理する。始点などの1点検査だけは途中で分割できない。
     * 重い床・全身検査を伴う始点と終点の接続も、Probeを使って複数フレームへ分割する。 */
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::microseconds(600);
    for (size_t i=0;i<m_guardianAi.size();++i)
    {
        auto& r=m_guardianAi[i]; auto& attack=m_attacks[i+1]; const auto& settings=m_guardianSettings[i];
        r.moving=false; r.sliceMs=0;
        r.retryRemaining=(std::max)(0.0f,r.retryRemaining-dt);
        if (!m_enemyAttackEnabled || active!=static_cast<int>(i)) continue;
        const State previous=r.machine.state;
        FieldGuardianAi::Context context;
        context.active=true;
        context.attackLocked=attack.phase==AttackPhase::Commit || attack.phase==AttackPhase::Recovery;
        context.pathFailed=r.phase==Phase::Failed && previous==State::Chase;
        context.playerDistance=DistanceXZ(m_guardians[i],m_player);
        context.structureDistance=r.leashReached ? settings.leash : DistanceXZ(m_guardians[i],m_structures[i]);
        context.homeDistance=DistanceXZ(m_guardians[i],m_guardianHomes[i]);
        context.attackRange=m_enemyAttackRange;
        r.machine.Update(dt,settings,context);
        const State state=r.machine.state;
        if (state!=previous)
        {
            r.phase=Phase::Idle; r.probe.active=false; r.waiting=false; m_enemyPaths[i].clear(); r.pathIndex=0;
            r.routeStamp.valid=false;
            /** @details （詳細）射程境界で追跡と攻撃が切り替わっても探索の最短間隔は守る。帰還への切り替えだけは直ちに新経路を予約する。 */
            if (state==State::Return) r.retryRemaining=0;
            if (state==State::Return || state==State::Idle) r.leashReached=false;
            /** @details （詳細）攻撃前なら中断し、確定済みの攻撃は既存の攻撃更新で後スキまで終える。 */
            if (state!=State::Attack && attack.phase==AttackPhase::Prepare) attack={};
        }
        if (state==State::Idle) continue;
        if (state==State::Attack)
        {
            if (attack.phase==AttackPhase::Ready) StartAttack(false,static_cast<int>(i));
            continue;
        }
        if (attack.phase!=AttackPhase::Ready) continue;
        const bool returning=state==State::Return;
        const bool searching=r.phase!=Phase::Idle && r.phase!=Phase::Failed;
        if ((searching && !IsTraversalCurrent(r.jobStamp)) ||
            (!m_enemyPaths[i].empty() && !IsTraversalCurrent(r.routeStamp)))
        {
            r.phase=Phase::Idle; r.probe.active=false; m_enemyPaths[i].clear();
            r.retryRemaining=0;
        }
        const bool working=r.phase!=Phase::Idle && r.phase!=Phase::Failed;
        const bool hasPath=r.pathIndex<m_enemyPaths[i].size();
        const bool movedTarget=!returning && DistanceXZ(r.lastGoal,m_player)>=settings.repathDistance;
        /** @details （詳細）毎フレーム探索を予約しない。前の探索を完了させ、最短更新間隔を待ち、
         * 対象が一定距離動いた場合か経路が尽きた場合にだけ再計算する。帰還中の目的地は動かさない。 */
        if (!working && r.retryRemaining<=0 && (!hasPath || movedTarget)) BeginGuardianRoute(i,returning);
        const auto begin=std::chrono::steady_clock::now();
        while (r.phase!=Phase::Idle && r.phase!=Phase::Failed && std::chrono::steady_clock::now()<deadline)
        {
            StepGuardianRoute(i);
        }
        r.sliceMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        r.peakSliceMs=(std::max)(r.peakSliceMs,r.sliceMs);
        if (r.phase!=Phase::Idle || !IsTraversalCurrent(r.routeStamp)) continue;
        /** @details （詳細）経由点を通過しても余った距離を次へ使い、フレームレートで移動速度が変わるのを防ぐ。
         * 失敗した候補座標を反映せず最後の安全位置に留まるため、壁への押し戻しや床なしへの落下は起こさない。 */
        float remaining=settings.speed*dt;
        while (remaining>0 && r.pathIndex<m_enemyPaths[i].size())
        {
            const Vector3 end=m_enemyPaths[i][r.pathIndex];
            const Vector3 start=m_enemyPaths[i][r.pathIndex-1];
            const float distance=DistanceXZ(m_guardians[i],end);
            if (distance<0.001f) { ++r.pathIndex; continue; }
            const float step=(std::min)(remaining,distance);
            Vector3 candidate=m_guardians[i]+(end-m_guardians[i])*(step/distance);
            if (!returning && DistanceXZ(candidate,m_structures[i])>=settings.leash)
            {
                /** @details （詳細）ここでは移動だけを止め、状態の変更は次回のMachine::Updateへ集約する。 */
                r.leashReached=true; m_enemyPaths[i].clear(); r.phase=Phase::Idle; break;
            }
            if (!TryCertifiedFloor(candidate,MakeCertifiedSegment(start,end)))
            { m_enemyPaths[i].clear(); r.phase=Phase::Failed; ++r.failures; break; }
            const Vector3 direction=candidate-m_guardians[i];
            m_guardianTargetYaw[i]=std::atan2(-direction.x,-direction.z);
            m_guardians[i]=candidate; r.moving=true; remaining-=step;
            if (step>=distance) ++r.pathIndex;
            if (!returning && DistanceXZ(m_guardians[i],m_player)<=m_enemyAttackRange) break;
            if (returning && DistanceXZ(m_guardians[i],m_guardianHomes[i])<=settings.arrival) break;
        }
    }
}

void FieldScene::DrawGuardianSettings()
{
    const auto label=[](const char8_t* text) { return reinterpret_cast<const char*>(text); };
    using State=FieldGuardianAi::State;
    ImGui::Separator();
    ImGui::TextUnformatted(label(u8"フィールド守備AI（待機・追跡・攻撃・帰還）"));
    /** @details （詳細）既存の攻撃OFF設定を守備AI全体の停止スイッチとして引き継ぐ。再開しても帰還ロックは解除しない。 */
    if (ImGui::Checkbox(label(u8"守備AIの追跡・攻撃・帰還を有効にする"),&m_enemyAttackEnabled) && !m_enemyAttackEnabled)
    {
        for (size_t i=0;i<m_guardianAi.size();++i)
        {
            if (m_attacks[i+1].phase==AttackPhase::Prepare) m_attacks[i+1]={};
            m_guardianAi[i].moving=false;
        }
    }
    ImGui::TextWrapped(label(u8"初期状態はOFFです。有効にして保存すると次回も有効になります。攻撃射程は上の守護敵の通常攻撃射程で調整・保存します。"));
    /** @brief （概要）守る建造物の名前で調整・描画対象を選ぶ。実際の攻略順や敵AIは切り替えない。 */
    const char* guardianNames[]={label(u8"タワーを守る敵"),label(u8"ネクサスを守る敵")};
    ImGui::Combo(label(u8"調整・可視化する守備敵"),&m_selectedGuardian,guardianNames,2);
    m_selectedGuardian=(std::clamp)(m_selectedGuardian,0,1);
    const size_t i=static_cast<size_t>(m_selectedGuardian);
    {
        ImGui::PushID(static_cast<int>(i));
        auto& s=m_guardianSettings[i]; const auto& r=m_guardianAi[i];
        auto& visibility=m_guardianRangeVisibility[i];
        ImGui::TextUnformatted(i==0 ? label(u8"タワーの守備敵") : label(u8"ネクサスの守備敵"));
        ImGui::Checkbox(label(u8"索敵距離を表示（水色・敵が中心）"),&visibility.vision);
        ImGui::Checkbox(label(u8"攻撃射程を表示（橙・敵が中心）"),&visibility.attack);
        ImGui::Checkbox(label(u8"建造物からの守備範囲を表示（赤・建造物が中心）"),&visibility.leash);
        ImGui::TextWrapped(label(u8"選んだ敵の範囲だけ表示します。表示ON/OFFは敵ごとに保持し、下の保存ボタンで次回にも引き継げます。攻略順待ち・撃破済みでも配置確認用に表示できます。"));
        const char* state=r.machine.state==State::Idle ? label(u8"待機") : r.machine.state==State::Chase ? label(u8"追跡") :
            r.machine.state==State::Attack ? label(u8"攻撃") : label(u8"帰還（到着まで再追跡・再攻撃なし）");
        const auto reason=r.machine.reason;
        const char* why=reason==FieldGuardianAi::ReturnReason::Timeout ? label(u8"追跡時間超過") :
            reason==FieldGuardianAi::ReturnReason::Leash ? label(u8"守備範囲超過") :
            reason==FieldGuardianAi::ReturnReason::NoPath ? label(u8"追跡経路なし") : label(u8"なし");
        const bool defeated=GameSession::Campaign().guardianDefeated[i];
        ImGui::Text(label(u8"状態：%s / %s"),state,defeated ? label(u8"撃破済み") :
            !m_enemyAttackEnabled ? label(u8"AI停止中") : AvailableTarget()!=static_cast<int>(i) ? label(u8"攻略順待ち") : label(u8"行動中"));
        ImGui::Text(label(u8"帰還理由：%s / 追跡通算 %.2f 秒"),why,r.machine.elapsed);
        ImGui::Text(label(u8"建造物から %.1f / 待機場所まで %.1f"),DistanceXZ(m_guardians[i],m_structures[i]),DistanceXZ(m_guardians[i],m_guardianHomes[i]));
        ImGui::SliderFloat(label(u8"索敵距離"),&s.vision,50,1500,"%.0f");
        ImGui::SliderFloat(label(u8"移動速度（追跡・帰還）"),&s.speed,10,500,"%.0f");
        ImGui::SliderFloat(label(u8"最大追跡時間（攻撃を含む）"),&s.chaseSeconds,0.5f,60,"%.1f 秒");
        ImGui::SliderFloat(label(u8"建造物からの守備範囲"),&s.leash,50,2000,"%.0f");
        ImGui::SliderFloat(label(u8"帰還完了距離"),&s.arrival,0.5f,20,"%.1f");
        ImGui::SliderFloat(label(u8"経路の最短更新間隔"),&s.repathSeconds,0.1f,3,"%.2f 秒");
        ImGui::SliderFloat(label(u8"経路を更新する対象移動量"),&s.repathDistance,1,200,"%.0f");
        FieldGuardianAi::Sanitize(s);
        if (DistanceXZ(m_guardianHomes[i],m_structures[i])>=s.leash)
            ImGui::TextWrapped(label(u8"待機場所が守備範囲の外です。守備範囲を広げるか、敵と建造物の配置を調整してください。"));
        const char* route=r.phase==GuardianRuntime::Phase::Failed ? label(u8"接続・到達失敗") :
            r.phase==GuardianRuntime::Phase::Idle ? label(u8"完了・待機") : label(u8"分割探索中");
        ImGui::Text(label(u8"経路：%s / 更新まで %.2f 秒 / 探索 %llu 回 / 失敗 %llu 回"),route,r.retryRemaining,
            static_cast<unsigned long long>(r.requests),static_cast<unsigned long long>(r.failures));
        ImGui::Text(label(u8"展開 %llu ノード / 探索処理 %.3f ms / 最大 %.3f ms"),static_cast<unsigned long long>(r.expanded),r.sliceMs,r.peakSliceMs);
        ImGui::PopID();
    }
    if (ImGui::Button(label(u8"守備AIのパラメータ・有効状態・範囲表示を保存")))
    {
        const auto path=RuntimePaths::Settings("field_guardian_ai.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out.precision(9); out<<2<<' '<<(m_enemyAttackEnabled ? 1 : 0)<<'\n';
        for (const auto& s:m_guardianSettings)
            out<<s.vision<<' '<<s.speed<<' '<<s.chaseSeconds<<' '<<s.leash<<' '<<s.arrival<<' '<<s.repathSeconds<<' '<<s.repathDistance<<'\n';
        out<<m_selectedGuardian<<'\n';
        for (const auto& v:m_guardianRangeVisibility) out<<v.vision<<' '<<v.attack<<' '<<v.leash<<'\n';
        m_guardianSaveFailed=!RuntimePaths::CommitSettings(out,path);
    }
    ImGui::SameLine();
    if (ImGui::Button(label(u8"守備AIパラメータを初期値に戻す"))) m_guardianSettings={};
    if (m_guardianSaveFailed) ImGui::TextUnformatted(label(u8"守備AI設定を保存できませんでした。"));
    ImGui::TextWrapped(label(u8"追跡中の攻撃でも制限時間は進みます。帰還時は攻撃確定・後スキを終えてから移動します。帰還中に被弾した場合の1対1移行は通常どおりです。帰還経路がない場合は瞬間移動せず間隔を空けて再試行します。"));
}
