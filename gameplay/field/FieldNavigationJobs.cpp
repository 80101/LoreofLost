/** @file
 * @brief （概要）時間予算で進む探索・補助接続・先行区間の延長。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "FieldMath.h"
#include "FieldNavigationDetail.h"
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

/** @brief （概要）進行中の探索を取り消し、古い結果を採用しないようにする。 */
void FieldScene::CancelNavigationJob()
{
    if(m_navigationJob.phase==NavigationJob::Phase::AuxSearch || m_navigationJob.phase==NavigationJob::Phase::AuxTrace)
    { m_connectionStatus=ConnectionStatus::Cancelled; ++m_auxCancellations; }
    m_navigationJob.phase=NavigationJob::Phase::Idle;
    m_navigationJob.probe.active=false;
    m_navigationJob.waiting=false;
    m_navigationJob.leading=false;
    m_navigationJob.extensionProbe.active=false;
    m_navigationJob.extensionWaiting=false;
}

/** @brief （概要）最新の移動目的を優先して分割探索と先行区間を準備する。 */
bool FieldScene::BeginNavigationJob(const Vector3& goal,bool structure,bool retry)
{
    const Vector3 requested=goal;
    /** @details （詳細）ほぼ同じ連打は進行中の探索を利用する。対象・地形・身体が変わった指示は再利用しない。 */
    if (!retry && HasNavigationJob() && m_navigationJob.phase!=NavigationJob::Phase::Smooth &&
        m_navigationJob.structure==structure && m_navigationJob.target==(structure ? AvailableTarget() : m_orderedTarget) &&
        FlatDistance(requested,m_navigationJob.goal)<0.5f &&
        m_navigationJob.gridRevision==m_navigationGrid.GetRevision() &&
        m_navigationJob.floorRevision==m_floorCollision.GetRevision() && m_navigationJob.wallRevision==m_wallCollision.GetRevision() &&
        m_navigationJob.radius==m_bodyRadius && m_navigationJob.height==m_bodyHeight)
    { ++m_reusedNavigationRequests; return true; }
    CancelNavigationJob();
    RefreshNavigationCache();
    m_connectionStatus=ConnectionStatus::Normal;
    m_connectionAttempts=m_connectionSuccesses=m_auxExpanded=m_auxChecks=0;
    m_auxSearchMs=0;
    m_navigationMetrics={};
    m_navigationFrames=0;
    m_navigationLastSliceMs=0;
    m_requestedMoveGoal=requested;
    if (!retry) { m_moveRetryCount=0; m_moveRetryOrigin=m_player; m_routeMatchesClick=false; }
    if (!std::isfinite(requested.x) || !std::isfinite(requested.z) ||
        !m_navigationGrid.GetNodeFromWorld(m_player)) return false;
    auto& job=m_navigationJob;
    job.start=m_player; job.goal=requested; job.structure=structure;
    job.target=structure ? AvailableTarget() : m_orderedTarget;
    job.gridRevision=m_navigationGrid.GetRevision();
    job.floorRevision=m_floorCollision.GetRevision(); job.wallRevision=m_wallCollision.GetRevision();
    job.radius=m_bodyRadius; job.height=m_bodyHeight;
    job.candidateCount=0; job.candidateIndex=0; job.waiting=false; job.leadRestarts=0;
    job.leading=false; job.leadBlocked=false; job.extensionProbe.active=false; job.extensionWaiting=false;
    job.open.clear(); job.raw.clear(); job.reversed.clear(); job.smooth.clear();
    job.auxPath.clear(); job.auxUsed=false;
    if (structure) job.candidateCount=1;
    else if (Node* end=m_navigationGrid.GetNodeFromWorld(requested))
    {
        if (end->walkable) job.candidates[job.candidateCount++]=end;
        else
        {
            for (int dz=-1;dz<=1;++dz)
                for (int dx=-1;dx<=1;++dx)
                {
                    if (dx==0 && dz==0) continue;
                    Node* node=m_navigationGrid.GetNode(end->x+dx,end->z+dz);
                    if (node && node->walkable) job.candidates[job.candidateCount++]=node;
                }
            std::stable_sort(job.candidates.begin(),job.candidates.begin()+job.candidateCount,
                [&](const Node* a,const Node* b) { return FlatDistance(a->worldPos,requested)<FlatDistance(b->worldPos,requested); });
        }
    }
    /** @details （詳細）新しい指示では短い先行区間を最初に調べる。危険で止まった指示の再探索では先行を繰り返さない。 */
    /** @details （詳細）旧区間は回り道の予備として保持するが、新規指示は必ず短い方向転換の確認を優先する。 */
    Vector3 oldDirection=m_movementSegment.end-m_player; oldDirection.y=0;
    Vector3 newDirection=requested-m_player; newDirection.y=0;
    const bool retain=m_hasMoveGoal && IsTraversalCurrent(m_routeStamp) && IsOnCertifiedSegment(m_player,m_movementSegment) &&
        oldDirection.Dot(newDirection)>0;
    if (!retain) m_hasMoveGoal=false;
    job.phase=retry ? NavigationJob::Phase::Goal : NavigationJob::Phase::Lead;
    return true;
}

/** @brief （概要）通常のクリック地点への分割探索を予約する。 */
void FieldScene::SetMovePath(const Vector3& goal,bool retry)
{
    BeginNavigationJob(goal,false,retry);
}

/** @brief （概要）建造物を攻撃できる到達地点への探索を予約する。 */
bool FieldScene::SetStructureAttackPath(const Vector3& target,bool retry)
{
    return BeginNavigationJob(target,true,retry);
}

/** @brief （概要）安全区間を少しずつ確認するための検査状態を作る。 */
void FieldScene::BeginNavigationProbe(const Vector3& start,const Vector3& end,NavigationJob::Probe* target)
{
    auto& probe=target ? *target : m_navigationJob.probe;
    probe.start=start; probe.end=end; probe.previous=start;
    probe.cursor=0; probe.count=(std::max)(1,static_cast<int>(std::ceil(FlatDistance(start,end)/4.0f)));
    probe.safe=false; probe.active=true; probe.cacheNode=-1;
    if (m_measuringNavigation) ++m_navigationMetrics.segmentChecks;
    Node* a=m_navigationGrid.GetNodeFromWorld(start);
    Node* b=m_navigationGrid.GetNodeFromWorld(end);
    if (a && b && start.x==a->worldPos.x && start.z==a->worldPos.z &&
        end.x==b->worldPos.x && end.z==b->worldPos.z && std::abs(a->x-b->x)<=1 && std::abs(a->z-b->z)<=1)
    {
        if (!DynamicNeighborOpen(m_navigationGrid,a,b)) { probe.active=false; return; }
        probe.cacheNode=a->z*m_navigationGrid.GetWidth()+a->x;
        probe.cacheDirection=(b->z-a->z+1)*3+b->x-a->x+1;
        const auto cached=m_safeEdgeCache[probe.cacheNode][probe.cacheDirection];
        if (cached)
        {
            if (m_measuringNavigation) ++m_navigationMetrics.edgeCacheHits;
            probe.safe=cached==1; probe.active=false;
            if (probe.safe) probe.previous=m_groundedNodeCache[b->z*m_navigationGrid.GetWidth()+b->x];
        }
    }
}

/** @brief （概要）区間検査を一段階だけ進める。 */
void FieldScene::StepNavigationProbe(NavigationJob::Probe* target)
{
    auto& probe=target ? *target : m_navigationJob.probe;
    /** @details （詳細）終点は補間の丸め誤差を入れず元の座標を使い、隣接区間とノード中心のキャッシュを一致させる。 */
    Vector3 point=probe.cursor==probe.count ? probe.end :
        probe.start+(probe.end-probe.start)*(static_cast<float>(probe.cursor)/probe.count);
    bool valid=TryGroundPlayerPosition(point);
    if (valid && probe.cursor>0)
    {
        Node* from=m_navigationGrid.GetNodeFromWorld(probe.previous);
        Node* to=m_navigationGrid.GetNodeFromWorld(point);
        if (from!=to)
        {
            std::vector<Node*> neighbors;
            m_navigationGrid.GetNeighbors(from,neighbors);
            valid=std::find(neighbors.begin(),neighbors.end(),to)!=neighbors.end();
        }
    }
    if (valid) probe.previous=point;
    if (!valid || probe.cursor==probe.count)
    {
        probe.active=false; probe.safe=valid;
        if (probe.cacheNode>=0 && m_buildingStaticNavigation) m_safeEdgeCache[probe.cacheNode][probe.cacheDirection]=valid ? 1 : 2;
    }
    else ++probe.cursor;
}

/** @brief （概要）探索の完成を待つ間の安全な先行区間を延長する。 */
bool FieldScene::StepLeadExtension()
{
    auto& job=m_navigationJob;
    if (!job.leading || job.leadBlocked) return false;
    auto& probe=job.extensionProbe;
    if (job.extensionWaiting)
    {
        if (probe.active) { StepNavigationProbe(&probe); return true; }
        job.extensionWaiting=false;
        /** @details （詳細）元の終点から連続して確認できた分だけ延長する。途中で障害物に当たれば、それ以降は探索経路を待つ。 */
        if (m_path.size()==1 && FlatDistance(m_moveGoal,job.extensionStart)<0.01f &&
            FlatDistance(job.extensionStart,probe.previous)>0.1f)
        {
            /** @details （詳細）延長前後が同じ直線なら、安全確認済みの2区間を1本の保証へ結合する。
             * 押し戻しなどで直線からずれていた場合は保証を作らず、移動側で再確認する。 */
            const auto extended=MakeCertifiedSegment(m_movementSegment.start,probe.previous);
            if (IsTraversalCurrent(m_movementSegment.stamp) &&
                FlatDistance(m_movementSegment.end,job.extensionStart)<=0.001f &&
                IsOnCertifiedSegment(m_movementSegment.end,extended) && IsOnCertifiedSegment(m_player,m_movementSegment))
                m_movementSegment=extended;
            else { job.leadBlocked=true; return true; }
            m_path[0]=probe.previous; m_pathIndex=0;
            m_moveGoal=probe.previous; m_hasMoveGoal=true;
            if (m_searchPath.size()==2) m_searchPath.back()=probe.previous;
        }
        if (!probe.safe) job.leadBlocked=true;
        return true;
    }
    /** @details （詳細）移動速度145に対して最大約0.66秒分の確認済み経路を先に確保する。
     * 1回の延長は32単位に限定し、到着直前にまとめて重い確認を行わない。 */
    const float room=96.0f-FlatDistance(m_player,m_moveGoal);
    if (m_path.size()!=1 || room<0.1f) return false;
    Vector3 direction=job.goal-m_moveGoal; direction.y=0;
    const float distance=direction.Length();
    const float remaining=job.target>=0 ? (std::max)(0.0f,distance-m_playerAttackRange) : distance;
    const float advance=(std::min)({32.0f,remaining,room});
    if (distance<0.1f || advance<0.1f) { job.leadBlocked=true; return false; }
    job.extensionStart=m_moveGoal; job.extensionWaiting=true;
    BeginNavigationProbe(job.extensionStart,job.extensionStart+direction*(advance/distance),&probe);
    return true;
}

/** @brief （概要）フレームの時間予算内で最新クリックへの探索を進める。 */
void FieldScene::UpdateNavigationJob()
{
    if (!HasNavigationJob())
    {
        if (!m_hasMoveGoal || m_pathIndex+1>=m_path.size() || m_pathOptimizationIndex==m_pathIndex) return;
        /** @details （詳細）採用済みの経路を歩きながら、次の経由点の先だけを順次短縮する。新しい指示がある場合はここに入らない。 */
        auto& pending=m_navigationJob;
        pending.phase=NavigationJob::Phase::Smooth; pending.waiting=false; pending.probe.active=false;
        pending.target=m_orderedTarget; pending.structure=m_orderedTarget>=2;
        pending.goal=m_requestedMoveGoal;
        pending.gridRevision=m_navigationGrid.GetRevision(); pending.floorRevision=m_floorCollision.GetRevision();
        pending.wallRevision=m_wallCollision.GetRevision(); pending.radius=m_bodyRadius; pending.height=m_bodyHeight;
    }
    auto& job=m_navigationJob;
    if (job.target>=0 && job.target!=AvailableTarget())
    {
        CancelNavigationJob(); m_hasMoveGoal=false; m_orderedTarget=-1;
        return;
    }
    /** @details （詳細）フレームをまたぐ間に建造物・地形・身体が変われば、古い探索結果を採用せず再予約する。 */
    if (job.gridRevision!=m_navigationGrid.GetRevision() || job.floorRevision!=m_floorCollision.GetRevision() ||
        job.wallRevision!=m_wallCollision.GetRevision() || job.radius!=m_bodyRadius || job.height!=m_bodyHeight)
    {
        const Vector3 goal=job.goal;
        const bool structure=job.structure;
        BeginNavigationJob(goal,structure,true);
        return;
    }
    using Clock=std::chrono::steady_clock;
    const auto begin=Clock::now();
    /** @details （詳細）安全経路が尽きそうな場合だけ最大2msを使う。通常は1ms、短縮は移動開始後の余裕で処理する。 */
    const bool urgent=job.phase!=NavigationJob::Phase::Smooth &&
        (!m_hasMoveGoal || FlatDistance(m_player,m_movementSegment.end)<32.0f);
    /** @details （詳細）通常1000・経路不足時2000は1更新の探索予算（マイクロ秒）。
     * 先行区間延長の250もマイクロ秒。
     * いずれもCPU処理を譲る目安で、フレーム時間や経路完成時間を保証する値ではない。
     */
    const auto deadline=begin+std::chrono::microseconds(urgent ? 2000 : 1000);
    m_measuringNavigation=true;
    ++m_navigationFrames;
    if (job.phase==NavigationJob::Phase::Smooth && job.waiting && job.smoothIndex!=m_pathIndex)
    {
        job.probe.active=false; job.waiting=false;
    }
    /** @details （詳細）先行区間の補充に最大0.25msを配分し、残りは本経路の探索に使う。両方で共通の約1ms予算を守る。 */
    const auto extensionDeadline=begin+std::chrono::microseconds(250);
    {
        NavigationTimer timer(true,m_navigationMetrics.searchMs);
        while (Clock::now()<extensionDeadline && StepLeadExtension()) {}
    }
    /** @details （詳細）細かな256操作制限を撤廃し、実際の経過時間で譲る。計算済みの辺なら予算内で多くのノードを進められる。
     * 約1msは協調的な予算であり、単一の地形判定を途中で強制停止するものではない。 */
    while (HasNavigationJob() && Clock::now()<deadline)
    {
        const bool smoothing=job.phase==NavigationJob::Phase::Smooth;
        NavigationTimer auxiliary(job.phase==NavigationJob::Phase::AuxSearch || job.phase==NavigationJob::Phase::AuxTrace,m_auxSearchMs);
        NavigationTimer timer(true,smoothing ? m_navigationMetrics.smoothingMs : m_navigationMetrics.searchMs);
        if (job.probe.active) StepNavigationProbe();
        else StepNavigationJob();
    }
    m_measuringNavigation=false;
    m_navigationLastSliceMs=static_cast<float>(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
    m_navigationPeakSliceMs=(std::max)(m_navigationPeakSliceMs,m_navigationLastSliceMs);
    m_navigationMetrics.totalMs+=m_navigationLastSliceMs;
    m_navigationPeakMs=(std::max)(m_navigationPeakMs,m_navigationMetrics.totalMs);
}

/** @brief （概要）接続・補助探索・主探索・復元・短縮を現在の段階から進める。 */
void FieldScene::StepNavigationJob()
{
    using Phase=NavigationJob::Phase;
    auto& job=m_navigationJob;
    const int width=m_navigationGrid.GetWidth();
    const auto indexOf=[width](const Node* node) { return node->z*width+node->x; };
    const auto nodeAt=[&](int index) { return m_navigationGrid.GetNode(index%width,index/width); };
    const auto distanceAt=[&](int index) { return job.seen[index]==job.epoch ? job.cost[index] : FLT_MAX; };
    const auto heuristic=[&](const Node* node)
        { return job.structure ? 0.0f : FlatDistance(node->worldPos,job.candidates[job.candidateIndex]->worldPos); };
    const auto push=[&](int index,float cost,int parent)
    {
        job.seen[index]=job.epoch; job.cost[index]=cost; job.parent[index]=parent;
        job.open.emplace_back(cost+heuristic(nodeAt(index)),index);
        std::push_heap(job.open.begin(),job.open.end(),std::greater<NavigationJob::Entry>());
    };
    const auto fail=[&]()
    {
        m_hasMoveGoal=false;
        m_orderedTarget=-1;
        m_attackMoveActive=false;
        CancelNavigationJob();
    };
    const auto startRoute=[&]()
    {
        job.leading=false; job.extensionProbe.active=false; job.extensionWaiting=false;
        /** @details （詳細）A*の隣接区間は既に安全確認済み。全体の短縮を待たず、現在位置との接続を確認して採用する。 */
        /** @details （詳細）まず現在位置から直接接続し、次の経由点までの迂回を必須にしない。 */
        job.joinViaWaypoint=false;
        job.connectStart=m_player;
        job.waiting=false;
        job.joinCursor=0; job.joinBest=0; job.joinDistance=FLT_MAX;
        job.phase=Phase::JoinScan;
    };
    switch (job.phase)
    {
    case Phase::Lead:
        if (!job.waiting)
        {
            Vector3 direction=job.goal-m_player; direction.y=0;
            const float distance=direction.Length();
            /** @details （詳細）最初は8単位だけ確認して方向転換を優先する。残りは先行延長と本探索で補う。
             * 直接攻撃の指示では攻撃射程の内側まで踏み込まない。 */
            const float limit=job.target>=0 ? (std::max)(0.0f,distance-m_playerAttackRange) : distance;
            const float advance=(std::min)(8.0f,limit);
            if (distance<0.1f || advance<0.1f) { m_hasMoveGoal=false; job.phase=Phase::Goal; return; }
            job.anchor=m_player; job.waiting=true;
            BeginNavigationProbe(job.anchor,job.anchor+direction*(advance/distance));
            return;
        }
        job.waiting=false;
        if (FlatDistance(m_player,job.anchor)>0.01f)
        {
            if (++job.leadRestarts>=2) job.phase=Phase::Goal;
            return;
        }
        /** @details （詳細）区間途中で壁を検出した場合も、その直前まで確認できた短い範囲だけを使う。
         * 新しい指示の区間へ切り替え、古い指示の経路を後から採用しない。実際の歩行中の安全確認も継続する。 */
        m_pathShortcutFrom=m_pathShortcutTo=0; m_pathOptimizationIndex=~size_t(0);
        if (FlatDistance(job.anchor,job.probe.previous)>0.1f)
        {
            m_path.clear(); m_path.push_back(job.probe.previous); m_pathIndex=0;
            m_moveGoal=job.probe.previous; m_hasMoveGoal=true;
            m_pathShortcutFrom=m_pathShortcutTo=0;
            m_searchPath.clear(); m_searchPath.push_back(job.anchor); m_searchPath.push_back(job.probe.previous);
            job.leading=true; job.leadBlocked=!job.probe.safe;
            m_movementSegment=MakeCertifiedSegment(job.anchor,job.probe.previous);
            m_routeStamp=m_movementSegment.stamp;
            m_routeMatchesClick=true;
        }
        job.phase=Phase::Goal;
        return;
    case Phase::Goal:
        if (job.candidateIndex>=job.candidateCount)
        {
            if (job.structure) { fail(); return; }
            job.rayDirection=job.goal-job.start; job.rayDirection.y=0;
            job.rayLength=job.rayDirection.Length();
            if (job.rayLength<0.1f) { fail(); return; }
            job.rayDirection/=job.rayLength;
            job.rayDistance=0; job.rayLast=job.start;
            job.raw.clear(); job.raw.push_back(job.start); job.smooth.clear(); job.smooth.push_back(job.start);
            job.waiting=false; job.phase=Phase::Fallback;
            return;
        }
        if (!job.structure)
        {
            Vector3 goal=job.candidates[job.candidateIndex]->worldPos;
            if (!TryGroundPlayerPosition(goal)) { ++job.candidateIndex; return; }
        }
        ++m_navigationMetrics.searches;
        ++job.epoch;
        job.open.clear(); job.seed=0; job.waiting=false; job.phase=Phase::Seeds;
        job.auxUsed=false; job.auxPath.clear();
        return;
    case Phase::Seeds:
        if (job.waiting)
        {
            if (job.probe.safe) { push(job.next,FlatDistance(job.start,nodeAt(job.next)->worldPos),-1); ++m_connectionSuccesses; }
            job.waiting=false; ++job.seed;
        }
        if (job.seed>=9)
        {
            if(!job.open.empty()) { job.phase=Phase::Search; return; }
            /** @details （詳細）中心への直線が全て失敗した時だけ、現在位置を原点とした細かい局所探索へ移る。
             * 配列確保は不要で、各辺の安全確認は既存の分割Probeへ渡す。 */
            job.auxParent.fill(-2); job.auxHead=0; job.auxTail=1; job.auxCurrent=-1;
            const int origin=NavigationJob::auxCount/2;
            job.auxQueue[0]=origin; job.auxParent[origin]=-1; job.auxCost[origin]=0;
            job.waiting=false; m_connectionStatus=ConnectionStatus::Auxiliary;
            job.phase=Phase::AuxSearch;
            return;
        }
        if (Node* start=m_navigationGrid.GetNodeFromWorld(job.start))
        {
            Node* node=m_navigationGrid.GetNode(start->x+job.seed%3-1,start->z+job.seed/3-1);
            if (node && node->walkable)
            {
                job.next=indexOf(node); job.waiting=true;
                ++m_connectionAttempts;
                BeginNavigationProbe(job.start,node->worldPos);
                return;
            }
        }
        ++job.seed;
        return;
    case Phase::AuxSearch:
    {
        const auto point=[&](int index)
        { return job.start+Vector3((index%NavigationJob::auxWidth-10)*4.0f,0,(index/NavigationJob::auxWidth-10)*4.0f); };
        if(job.waiting)
        {
            job.waiting=false;
            if(job.probe.safe)
            {
                if(job.auxPending<0)
                {
                    /** @details （詳細）通常グリッドへ接続できた。局所の親を復元した後に本探索を再開する。 */
                    push(job.next,job.auxCost[job.auxCurrent]+FlatDistance(point(job.auxCurrent),nodeAt(job.next)->worldPos),-1);
                    job.auxTrace=job.auxCurrent; job.auxPath.clear(); job.auxUsed=true;
                    m_connectionStatus=ConnectionStatus::Connected; job.phase=Phase::AuxTrace;
                    return;
                }
                const int next=job.auxPending;
                job.auxParent[next]=job.auxCurrent;
                job.auxCost[next]=job.auxCost[job.auxCurrent]+FlatDistance(point(job.auxCurrent),point(next));
                job.auxQueue[job.auxTail++]=next;
            }
        }
        if(job.auxCurrent<0)
        {
            if(job.auxHead>=job.auxTail)
            {
                m_connectionStatus=ConnectionStatus::Exhausted;
                ++job.candidateIndex; job.phase=Phase::Goal; return;
            }
            job.auxCurrent=job.auxQueue[job.auxHead++]; job.auxNeighbor=-1; ++m_auxExpanded;
        }
        if(job.auxNeighbor<0)
        {
            job.auxNeighbor=0;
            Node* node=m_navigationGrid.GetNodeFromWorld(point(job.auxCurrent));
            if(node && node->walkable)
            {
                job.next=indexOf(node); job.auxPending=-1; job.waiting=true; ++m_auxChecks;
                BeginNavigationProbe(point(job.auxCurrent),node->worldPos); return;
            }
        }
        if(job.auxNeighbor>=9) { job.auxCurrent=-1; return; }
        const int direction=job.auxNeighbor++;
        const int dx=direction%3-1,dz=direction/3-1;
        const int x=job.auxCurrent%NavigationJob::auxWidth+dx,z=job.auxCurrent/NavigationJob::auxWidth+dz;
        if((dx==0 && dz==0) || x<0 || z<0 || x>=NavigationJob::auxWidth || z>=NavigationJob::auxWidth) return;
        const int next=z*NavigationJob::auxWidth+x;
        if(job.auxParent[next]!=-2) return;
        /** @details （詳細）失敗した辺は別の方向から到達できる可能性があるため、その点自体を禁止しない。
         * 成功した点だけ訪問済みにし、壁の反対側へ直線で飛ばすことはしない。 */
        job.auxPending=next; job.waiting=true; ++m_auxChecks;
        BeginNavigationProbe(point(job.auxCurrent),point(next));
        return;
    }
    case Phase::AuxTrace:
        if(job.auxTrace>=0)
        {
            const int index=job.auxTrace;
            job.auxPath.push_back(job.start+Vector3((index%NavigationJob::auxWidth-10)*4.0f,0,(index/NavigationJob::auxWidth-10)*4.0f));
            job.auxTrace=job.auxParent[index];
        }
        else { std::reverse(job.auxPath.begin(),job.auxPath.end()); job.phase=Phase::Search; }
        return;
    case Phase::Search:
        if (job.open.empty()) { ++job.candidateIndex; job.phase=Phase::Goal; return; }
        {
            std::pop_heap(job.open.begin(),job.open.end(),std::greater<NavigationJob::Entry>());
            const auto entry=job.open.back(); job.open.pop_back();
            Node* node=nodeAt(entry.second);
            if (entry.first>distanceAt(entry.second)+heuristic(node)+0.001f) return;
            ++m_navigationMetrics.expandedNodes;
            const bool destination=job.structure ? FlatDistance(node->worldPos,job.goal)<=m_playerAttackRange
                : node==job.candidates[job.candidateIndex];
            if (destination)
            {
                job.trace=entry.second; job.reversed.clear(); job.phase=Phase::Trace;
                return;
            }
            job.current=entry.second;
            m_navigationGrid.GetNeighbors(node,job.neighbors);
            job.neighborIndex=0; job.waiting=false; job.phase=Phase::Edge;
        }
        return;
    case Phase::Edge:
        if (job.waiting)
        {
            const float cost=distanceAt(job.current)+FlatDistance(nodeAt(job.current)->worldPos,nodeAt(job.next)->worldPos);
            if (job.probe.safe && cost<distanceAt(job.next)) push(job.next,cost,job.current);
            job.waiting=false; ++job.neighborIndex;
        }
        if (job.neighborIndex>=job.neighbors.size()) { job.phase=Phase::Search; return; }
        {
            Node* next=job.neighbors[job.neighborIndex];
            const float cost=distanceAt(job.current)+FlatDistance(nodeAt(job.current)->worldPos,next->worldPos);
            if (cost>=distanceAt(indexOf(next))) { ++job.neighborIndex; return; }
            job.next=indexOf(next); job.waiting=true;
            BeginNavigationProbe(nodeAt(job.current)->worldPos,next->worldPos);
        }
        return;
    case Phase::Trace:
        if (job.trace>=0)
        {
            job.reversed.push_back(nodeAt(job.trace)->worldPos);
            job.trace=job.parent[job.trace];
        }
        else
        {
            /** @details （詳細）安全確認済みの補助折れ線を先頭へ残す。グリッド中心まで直線化すると壁を横切るため省略しない。 */
            job.raw=job.auxUsed ? job.auxPath : std::vector<Vector3>{}; job.smooth=job.raw;
            job.reverseIndex=job.reversed.size(); job.phase=Phase::Reverse;
        }
        return;
    case Phase::Reverse:
        if (job.reverseIndex>0)
        {
            const Vector3 point=job.reversed[--job.reverseIndex];
            job.raw.push_back(point); job.smooth.push_back(point);
        }
        else if (job.raw.empty()) fail();
        else startRoute();
        return;
    case Phase::Smooth:
        /** @details （詳細）移動開始後は、次の経由点を始点とする短縮だけを先読みする。
         * 安全確認中も現在の経路で歩き続け、未確認の角を切らない。全経路の短縮完了を待たない。 */
        if (!m_hasMoveGoal || m_pathIndex+1>=m_path.size()) { CancelNavigationJob(); return; }
        if (job.waiting && job.smoothIndex!=m_pathIndex)
        {
            job.waiting=false;
        }
        if (!job.waiting)
        {
            job.smoothIndex=m_pathIndex;
            m_pathOptimizationIndex=m_pathIndex;
            /** @details （詳細）直近の曲がり角を優先し、遠方31点分の詳細検査を繰り返さない。 */
            job.smoothCandidate=(std::min)(m_pathIndex+7,m_path.size()-1);
            job.waiting=true;
            BeginNavigationProbe(m_path[job.smoothIndex],m_path[job.smoothCandidate]);
            return;
        }
        if (job.probe.safe)
        {
            m_pathShortcutFrom=job.smoothIndex; m_pathShortcutTo=job.smoothCandidate;
            job.waiting=false;
            /** @details （詳細）同じ区間を毎フレーム再確認しない。経由点に着くまで次の短縮は保留する。 */
            job.phase=Phase::Idle;
        }
        else if (job.smoothCandidate>job.smoothIndex+1)
        {
            job.smoothCandidate=job.smoothIndex+(job.smoothCandidate-job.smoothIndex)/2;
            BeginNavigationProbe(m_path[job.smoothIndex],m_path[job.smoothCandidate]);
        }
        else { job.waiting=false; job.phase=Phase::Idle; }
        return;
    case Phase::Fallback:
        if (job.waiting)
        {
            job.waiting=false;
            if (job.probe.safe)
            {
                job.rayDistance=(std::min)(job.rayLength,job.rayDistance+4.0f);
                job.rayLast=job.probe.previous; job.raw.push_back(job.rayLast); job.smooth.push_back(job.rayLast);
                if (job.rayDistance>=job.rayLength) { startRoute(); return; }
            }
            else
            {
                job.rayLow=job.rayDistance;
                job.rayHigh=(std::min)(job.rayLength,job.rayDistance+4.0f);
                job.refinements=0; job.phase=Phase::Refine;
                return;
            }
        }
        job.waiting=true;
        BeginNavigationProbe(job.rayLast,job.start+job.rayDirection*(std::min)(job.rayLength,job.rayDistance+4.0f));
        return;
    case Phase::Refine:
        if (job.waiting)
        {
            const float middle=(job.rayLow+job.rayHigh)*0.5f;
            if (job.probe.safe) { job.rayLow=middle; job.rayLast=job.probe.previous; }
            else job.rayHigh=middle;
            ++job.refinements; job.waiting=false;
        }
        if (job.refinements>=12)
        {
            if (FlatDistance(job.start,job.rayLast)<=0.1f) { fail(); return; }
            job.raw.push_back(job.rayLast); job.smooth.push_back(job.rayLast); startRoute(); return;
        }
        job.waiting=true;
        BeginNavigationProbe(job.rayLast,job.start+job.rayDirection*((job.rayLow+job.rayHigh)*0.5f));
        return;
    case Phase::JoinScan:
        /** @details （詳細）先行移動前の始点へ引き返さないよう、現在位置に近い経由点を1個ずつ探す。 */
        if (job.joinCursor<job.smooth.size())
        {
            const float distance=FlatDistance(job.connectStart,job.smooth[job.joinCursor]);
            if (distance<job.joinDistance) { job.joinDistance=distance; job.joinBest=job.joinCursor; }
            ++job.joinCursor;
        }
        else
        {
            job.connectIndex=(std::min)(job.joinBest+1,job.smooth.size()-1);
            job.connectFallback=job.joinBest;
            job.phase=Phase::Connect;
        }
        return;
    case Phase::Connect:
        /** @details （詳細）歩行中は次の経由点から完成経路へつなぐ。接続の確認中も旧経路で歩行する。 */
        if (job.waiting)
        {
            job.waiting=false;
            if (job.probe.safe) { job.phase=Phase::Commit; return; }
            /** @details （詳細）近い前方点と最寄り点の両方がつながらなければ、遠い点を延々調べず現在位置から再探索する。 */
            job.connectIndex=job.smooth.size();
        }
        if (job.connectIndex>=job.smooth.size())
        {
            if (job.connectFallback<job.smooth.size())
            {
                job.connectIndex=job.connectFallback; job.connectFallback=job.smooth.size();
                job.waiting=true; BeginNavigationProbe(job.connectStart,job.smooth[job.connectIndex]);
                return;
            }
            if (m_moveRetryCount>=2) { fail(); return; }
            ++m_moveRetryCount;
            const Vector3 goal=job.goal; const bool structure=job.structure;
            BeginNavigationJob(goal,structure,true);
            return;
        }
        job.waiting=true;
        BeginNavigationProbe(job.connectStart,job.smooth[job.connectIndex]);
        return;
    case Phase::Commit:
        /** @details （詳細）旧経路の次の点までを残して接続する。既にその点を通過した場合は現在の次の点へ合流し直す。 */
        if (job.joinViaWaypoint && (!IsTraversalCurrent(m_routeStamp) ||
            !IsOnCertifiedSegment(m_player,m_movementSegment) || FlatDistance(m_movementSegment.end,job.connectStart)>0.001f))
        { startRoute(); return; }
        if (!job.joinViaWaypoint && FlatDistance(m_player,job.connectStart)>0.01f &&
            !IsOnCertifiedSegment(m_player,MakeCertifiedSegment(job.connectStart,job.smooth[job.connectIndex])))
        {
            /** @details （詳細）接続検査中に曲がった場合だけ、次の経由点を予備の合流点にする。
             * 検査済み接続線上を進んだだけなら、その残り区間へ直ちに切り替えられる。 */
            job.joinViaWaypoint=m_hasMoveGoal && IsTraversalCurrent(m_routeStamp) && IsOnCertifiedSegment(m_player,m_movementSegment);
            job.connectStart=job.joinViaWaypoint ? m_movementSegment.end : m_player;
            job.joinCursor=0; job.joinBest=0; job.joinDistance=FLT_MAX; job.waiting=false; job.phase=Phase::JoinScan;
            return;
        }
        if (job.joinViaWaypoint)
        {
            job.smooth.insert(job.smooth.begin()+job.connectIndex,job.connectStart);
            job.connectStart=m_player;
        }
        job.connectStart=m_player;
        m_searchPath.swap(job.raw); m_path.swap(job.smooth);
        m_pathIndex=job.connectIndex; m_hasMoveGoal=m_pathIndex<m_path.size();
        if (m_hasMoveGoal) m_moveGoal=m_path.back();
        if (m_hasMoveGoal)
        {
            /** @details （詳細）接続検査の始点と終点を移動側へ渡す。A*の残りの隣接区間も同じ条件で確認済み。 */
            m_movementSegment=MakeCertifiedSegment(job.connectStart,m_path[m_pathIndex]);
            m_routeStamp=m_movementSegment.stamp;
            m_routeMatchesClick=true;
        }
        m_pathShortcutFrom=m_pathShortcutTo=0;
        m_pathOptimizationIndex=~size_t(0);
        job.waiting=false; job.phase=Phase::Smooth;
        return;
    case Phase::Idle: return;
    }
}


