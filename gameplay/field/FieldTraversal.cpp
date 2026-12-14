/** @file
 * @brief （概要）通行可否・確認済み区間・床・安全位置とプレイヤー移動。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "FieldConstants.h"
#include "FieldMath.h"
#include "FieldNavigationDetail.h"
#include "../session/GameSession.h"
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

/** @brief （概要）現在の地形と身体条件に対応した確認済み区間を記録する。 */
FieldScene::CertifiedSegment FieldScene::MakeCertifiedSegment(const Vector3& start,const Vector3& end) const
{
    CertifiedSegment segment;
    segment.start=start; segment.end=end;
    segment.stamp={m_navigationGrid.GetRevision(),m_floorCollision.GetRevision(),m_wallCollision.GetRevision(),
        m_bodyRadius,m_bodyHeight,true};
    return segment;
}

/** @brief （概要）記録した通行保証が現在の地形・身体条件で有効か確認する。 */
bool FieldScene::IsTraversalCurrent(const TraversalStamp& stamp) const
{
    return stamp.valid && stamp.grid==m_navigationGrid.GetRevision() &&
        stamp.floor==m_floorCollision.GetRevision() && stamp.wall==m_wallCollision.GetRevision() &&
        stamp.radius==m_bodyRadius && stamp.height==m_bodyHeight;
}

/** @brief （概要）現在位置が確認済みの区間上にあるか調べる。 */
bool FieldScene::IsOnCertifiedSegment(const Vector3& position,const CertifiedSegment& segment) const
{
    if (!IsTraversalCurrent(segment.stamp) || !std::isfinite(position.x) || !std::isfinite(position.z)) return false;
    const Vector3 delta(segment.end.x-segment.start.x,0,segment.end.z-segment.start.z);
    const Vector3 offset(position.x-segment.start.x,0,position.z-segment.start.z);
    /** @details （詳細）0.001は確認済み区間上にいるかを判定する位置誤差（ワールド単位）。大きくしすぎると経路外の位置まで保証範囲に含めてしまう。 */
    constexpr float tolerance=0.001f;
    const float lengthSquared=delta.LengthSquared();
    if (lengthSquared<tolerance*tolerance) return offset.LengthSquared()<=tolerance*tolerance;
    const float t=offset.Dot(delta)/lengthSquared;
    const Vector3 closest=segment.start+delta*(std::clamp)(t,0.0f,1.0f);
    const float dx=position.x-closest.x,dz=position.z-closest.z;
    return dx*dx+dz*dz<=tolerance*tolerance;
}

bool FieldScene::TryCertifiedFloor(Vector3& position,const CertifiedSegment& segment)
{
    if (!IsOnCertifiedSegment(position,segment)) return false;
    Node* node=m_navigationGrid.GetNodeFromWorld(position);
    if (!node || !node->walkable) return false;
    const size_t index=static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
    if (index>=m_terrainWalkable.size() || !m_terrainWalkable[index]) return false;
    float height=0;
    /** @details （詳細）区間の保証は壁との接触検査を省くために使う。斜面の接地高さは候補のXZで毎回取得し、
     *           床の欠落・取得失敗・非有限値では移動を拒否する。すべての確認が済むまで候補位置を書き換えない。 */
    if (!m_floorCollision.GetGroundHeight(position.x,position.z,height) || !std::isfinite(height)) return false;
    position.y=height;
    return true;
}

/** @brief （概要）最後の安全な位置と停止点の保証を記録する。 */
void FieldScene::RecordSafePlayerPosition()
{
    m_standingPoint=MakeCertifiedSegment(m_player,m_player);
    m_hasSafePlayerPosition=true;
}

/** @brief （概要）保存した安全位置を再確認し、危険な移動から復帰する。 */
bool FieldScene::RestoreSafePlayerPosition()
{
    const auto restore=[&](Vector3 position)
    {
        ++m_positionRechecks;
        if (!TryGroundPlayerPosition(position)) return false;
        m_player=position;
        RecordSafePlayerPosition();
        return true;
    };
    if (m_hasSafePlayerPosition)
    {
        Vector3 lastSafe=m_standingPoint.end;
        /** @details （詳細）更新条件が同じなら床だけを確認する。変更済みなら全身の接触を再検査するが、壁からは押し出さない。 */
        if (TryCertifiedFloor(lastSafe,m_standingPoint))
        {
            m_player=lastSafe;
            RecordSafePlayerPosition();
            return true;
        }
        if (restore(lastSafe)) return true;
    }
    /** @details （詳細）地形編集などで以前の安全点も失効した場合の復旧先。開始地点自体も必ず再検査する。 */
    return restore(m_playerStart);
}

/** @brief （概要）床・歩行可否・全身の空間を確認して停止位置を決める。 */
bool FieldScene::TryGroundPlayerPosition(Vector3& position)
{
    /** @details （詳細）中断できない単発判定の最大時間も、早期returnを含めて測る。 */
    struct QueryPeak
    {
        bool enabled; double& peak;
        std::chrono::steady_clock::time_point begin=std::chrono::steady_clock::now();
        ~QueryPeak() { if(enabled) peak=(std::max)(peak,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()); }
    } queryPeak{m_measuringNavigation,m_navigationMetrics.peakGroundMs};
    NavigationTimer timer(m_measuringNavigation,m_navigationMetrics.groundMs);
    if (m_measuringNavigation) ++m_navigationMetrics.nodeChecks;
    if (!std::isfinite(position.x) || !std::isfinite(position.z)) return false;
    RefreshNavigationCache();
    Node* node=m_navigationGrid.GetNodeFromWorld(position);
    if (!node) return false;
    const size_t nodeIndex=static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
    /** @details （詳細）固定ノード中心だけをキャッシュする。実際の移動中の任意位置は省略せず正確に確認する。 */
    const bool centered=node && position.x==node->worldPos.x && position.z==node->worldPos.z;
    const size_t index=centered ? static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x : 0;
    /** @details （詳細）動的な障害物による不可は固定キャッシュへ書かない。破壊後も地形の事前計算を再利用する。 */
    if (!m_buildingStaticNavigation && !node->walkable) return false;
    if (centered && m_safeNodeCache[index])
    {
        if (m_measuringNavigation) ++m_navigationMetrics.nodeCacheHits;
        if (m_safeNodeCache[index]==2) return false;
        position=m_groundedNodeCache[index];
        return true;
    }
    const auto reject=[&]() { if (centered) m_safeNodeCache[index]=2; return false; };
    if (nodeIndex>=m_terrainWalkable.size() || !m_terrainWalkable[nodeIndex]) return reject();
    /** @details （詳細）同じ任意位置への再接続・再短縮は成功済みの判定を再利用する。
     * 建造物による禁止は上で毎回確認済み。固定地形・身体変更ではキャッシュ全体が破棄される。 */
    const auto pointKey=std::make_pair(position.x,position.z);
    if (!m_buildingStaticNavigation)
    {
        const auto found=m_safePointCache.find(pointKey);
        if(found!=m_safePointCache.end())
        {
            if(m_measuringNavigation) ++m_navigationMetrics.pointHits;
            position=found->second;
            return true;
        }
    }
    const auto remember=[&](const Vector3& point)
    {
        if(!m_buildingStaticNavigation)
        {
            /** @details （詳細）上限到達時は追加だけ止める。一括破棄の負荷をクリック中に発生させない。 */
            /** @details （詳細）32768は実座標の安全確認結果キャッシュの登録上限件数。超過時は未登録のまま判定結果を使い、通行を禁止する条件にはしない。 */
            if(m_safePointCache.size()<32768) m_safePointCache.emplace(pointKey,point);
        }
    };
    float groundHeight=0;
    if (m_measuringNavigation) ++m_navigationMetrics.floorQueries;
    if (!m_floorCollision.GetGroundHeight(position.x,position.z,groundHeight) ||
        !std::isfinite(groundHeight)) return reject();
    Vector3 grounded(position.x,groundHeight,position.z);
    /** @details （詳細）実際の床は毎回確認する。水平距離＋高さ差が拡張量以内なら身体の各球が事前確認した球に収まる。
     * 壁際や高さ差の大きい地点では、この省略を使わず下の全身検査へ進む。 */
    if (nodeIndex<m_clearanceCache.size() && m_clearanceCache[nodeIndex] &&
        FlatDistance(grounded,m_groundedNodeCache[nodeIndex])+std::abs(groundHeight-m_groundedNodeCache[nodeIndex].y)<=20.0f)
    {
        if (m_measuringNavigation) ++m_navigationMetrics.clearanceHits;
        position=grounded;
        remember(grounded);
        return true;
    }
    /** @details （詳細）足元に球を置く判定ではなく、押し戻しと同じカプセル軸の球で全身を調べる。
     * グリッドは歩行可否だけを確認し、身体の半径は各球の中心から判定する。 */
    const float axisLength=(std::max)(0.0f,m_bodyHeight-2.0f*m_bodyRadius);
    const int intervals=(std::max)(1,static_cast<int>(std::ceil(axisLength/m_bodyRadius)));
    for (int i=0;i<=intervals;++i)
        if (m_wallCollision.IsBlocked(grounded+Vector3(0,m_bodyRadius+axisLength*i/intervals,0),m_bodyRadius))
            return reject();
    position=grounded;
    remember(grounded);
    if (centered) { m_safeNodeCache[index]=1; m_groundedNodeCache[index]=grounded; }
    return true;
}

/** @brief （概要）短縮と移動に共通の判定で区間の通行可否を確認する。 */
bool FieldScene::CanTraversePlayerSegment(const Vector3& start,const Vector3& end)
{
    if (m_measuringNavigation) ++m_navigationMetrics.segmentChecks;
    RefreshNavigationCache();
    Node* a=m_navigationGrid.GetNodeFromWorld(start);
    Node* b=m_navigationGrid.GetNodeFromWorld(end);
    const bool centered=a && b && start.x==a->worldPos.x && start.z==a->worldPos.z &&
        end.x==b->worldPos.x && end.z==b->worldPos.z && std::abs(a->x-b->x)<=1 && std::abs(a->z-b->z)<=1;
    unsigned char* cached=nullptr;
    if (centered)
    {
        if (!DynamicNeighborOpen(m_navigationGrid,a,b)) return false;
        const size_t index=static_cast<size_t>(a->z)*m_navigationGrid.GetWidth()+a->x;
        cached=&m_safeEdgeCache[index][(b->z-a->z+1)*3+b->x-a->x+1];
        if (*cached)
        {
            if (m_measuringNavigation) ++m_navigationMetrics.edgeCacheHits;
            return *cached==1;
        }
    }
    const auto evaluate=[&]()
    {
        Vector3 previous=start;
        if (!TryGroundPlayerPosition(previous)) return false;
        const int count=(std::max)(1,static_cast<int>(std::ceil(FlatDistance(start,end)/4.0f)));
        std::vector<Node*> neighbors;
        for (int i=1;i<=count;++i)
        {
            Vector3 point=i==count ? end : start+(end-start)*(static_cast<float>(i)/count);
            /** @details （詳細）検査間隔と床・全身判定を維持する。固定の隣接区間だけ、同じ方向の検査結果を再利用する。 */
            if (!TryGroundPlayerPosition(point)) return false;
            Node* from=m_navigationGrid.GetNodeFromWorld(previous);
            Node* to=m_navigationGrid.GetNodeFromWorld(point);
            if (from!=to)
            {
                m_navigationGrid.GetNeighbors(from,neighbors);
                if (std::find(neighbors.begin(),neighbors.end(),to)==neighbors.end()) return false;
            }
            previous=point;
        }
        return true;
    };
    const bool safe=evaluate();
    if (cached && m_buildingStaticNavigation) *cached=safe ? 1 : 2;
    return safe;
}

/** @brief （概要）確認済み経路を移動し、安全性の失敗時は安全位置へ戻す。 */
void FieldScene::MoveFieldPlayer(float dt, bool attackMovementLocked)
{
    /** @details （詳細）移動を拒否した場合も、最新の移動目的を安全な復帰位置から再探索できるようにする。 */
    const bool hadMoveGoal=m_hasMoveGoal;
    const bool hadPendingMove=HasNavigationJob() && m_navigationJob.phase!=NavigationJob::Phase::Smooth;
    bool rejectedMovement=false;
    bool usedCertifiedMovement=false;
    const CertifiedSegment frameSegment=m_movementSegment;
    /** @details （詳細）地形変更・身体サイズ変更・経路外への位置変更では、以前の保証を使って進めない。
     * 新しい接続を分割探索に予約する。現在位置の安全性は下の通常判定で確認する。 */
    if (m_mapReady && m_hasMoveGoal && m_pathIndex<m_path.size() &&
        (!IsTraversalCurrent(m_routeStamp) || !IsOnCertifiedSegment(m_player,frameSegment) ||
            FlatDistance(frameSegment.end,m_path[m_pathIndex])>0.001f))
    {
        m_hasMoveGoal=false;
        if (!HasNavigationJob() || m_navigationJob.phase==NavigationJob::Phase::Smooth)
        {
            if (m_orderedTarget>=2 && m_orderedTarget==AvailableTarget()) SetStructureAttackPath(m_requestedMoveGoal,true);
            else SetMovePath(m_requestedMoveGoal,true);
        }
    }
    /** @brief （概要）1フレームの移動距離を確認済みの各区間へ順番に配分する。
     * @details （詳細）経由点を正確に通過してから残りの距離で次へ進む。角を斜めに省略しない。
     * 毎区間で保証と床を確認し、失敗した場合は下の共通処理で最後の安全位置へ戻す。 */
    const Vector3 reactionPosition=m_player;
    float remainingDistance=(std::max)(0.0f,kMoveSpeed*dt);
    while (!rejectedMovement && m_hasMoveGoal && m_pathIndex<m_path.size() &&
        m_navigationJob.phase!=NavigationJob::Phase::Lead && !attackMovementLocked &&
        m_attacks[0].phase!=AttackPhase::Prepare && m_attacks[0].phase!=AttackPhase::Commit)
    {
        const CertifiedSegment segment=m_movementSegment;
        if (m_mapReady && (!IsTraversalCurrent(m_routeStamp) || !IsTraversalCurrent(segment.stamp) ||
            !IsOnCertifiedSegment(m_player,segment) || FlatDistance(segment.end,m_path[m_pathIndex])>0.001f))
        { rejectedMovement=true; break; }
        Vector3 toGoal=m_path[m_pathIndex]-m_player; toGoal.y=0;
        const float distance=toGoal.Length();
        const bool reachesWaypoint=distance<=remainingDistance;
        if (!reachesWaypoint && remainingDistance<=0) break;
        const float travel=(std::min)(remainingDistance,distance);
        Vector3 candidate;
        if (reachesWaypoint) candidate=m_path[m_pathIndex];
        else
        {
            /** @details （詳細）固定線分の進行率から位置を作り、浮動小数の加算誤差で区間からずれないようにする。 */
            Vector3 direction=segment.end-segment.start; direction.y=0;
            const float lengthSquared=direction.LengthSquared();
            const Vector3 offset(m_player.x-segment.start.x,0,m_player.z-segment.start.z);
            const float progress=lengthSquared>0 ? offset.Dot(direction)/lengthSquared : 0;
            const float next=lengthSquared>0 ? (std::clamp)(progress+travel/std::sqrt(lengthSquared),0.0f,1.0f) : 1;
            candidate=m_mapReady ? segment.start+direction*next : m_player+toGoal*(travel/distance);
        }
        if (m_mapReady && !TryCertifiedFloor(candidate,segment)) { rejectedMovement=true; break; }
        if (distance>0.0001f) m_playerTargetYaw=FacingYaw(toGoal/distance);
        m_player=candidate;
        usedCertifiedMovement=m_mapReady;
        remainingDistance=(std::max)(0.0f,remainingDistance-travel);
        if (!reachesWaypoint) break;
        /** @details （詳細）短縮も始点への到着後だけ使う。各反復で添字が必ず増えるため、重複した経由点でも停止しない。 */
        if (m_pathShortcutFrom==m_pathIndex && m_pathShortcutTo>m_pathIndex && m_pathShortcutTo<m_path.size())
        {
            m_pathIndex=m_pathShortcutTo;
            m_pathShortcutFrom=m_pathShortcutTo=0;
        }
        else ++m_pathIndex;
        if (m_pathIndex>=m_path.size()) m_hasMoveGoal=false;
        else m_movementSegment=MakeCertifiedSegment(candidate,m_path[m_pathIndex]);
    }
    m_usedCertifiedPath=false;
    m_restoredSafePosition=false;
    m_safeRecoveryFailed=false;
    if (m_mapReady)
    {
        Vector3 grounded=m_player;
        /** @details （詳細）確認済み区間・停止点では、壁に押し戻さず床と歩行可否だけを確認する。 */
        if (!rejectedMovement && (usedCertifiedMovement ||
            (m_hasSafePlayerPosition && TryCertifiedFloor(grounded,m_standingPoint))))
        {
            m_player=grounded;
            RecordSafePlayerPosition();
            m_usedCertifiedPath=true;
            ++m_certifiedMovementFrames;
        }
        else if (!rejectedMovement && (!m_hasSafePlayerPosition ||
            (FlatDistance(m_player,m_standingPoint.end)<=0.001f && !IsTraversalCurrent(m_standingPoint.stamp))))
        {
            /** @details （詳細）初回配置と、同じ停止位置で地形・身体だけが変わった場合はその点を再検査する。
             * 経路外へ動かされた別の位置を、新しい安全位置として無条件に採用することはしない。 */
            ++m_positionRechecks;
            Vector3 verified=m_player;
            if (TryGroundPlayerPosition(verified))
            {
                m_player=verified;
                RecordSafePlayerPosition();
                m_movementSegment.stamp.valid=false;
            }
            else rejectedMovement=true;
        }
        else rejectedMovement=true;
        if (rejectedMovement)
        {
            /** @details （詳細）移動を拒否し、保存済みの安全位置へ直接戻す。壁の面に沿って押し出す処理は使わない。
             * 復帰先が更新後の条件で安全かも確認し、古い探索結果を取り消す。 */
            m_movementSegment.stamp.valid=false;
            m_hasMoveGoal=false;
            CancelNavigationJob();
            m_restoredSafePosition=RestoreSafePlayerPosition();
            m_safeRecoveryFailed=!m_restoredSafePosition;
            if (m_restoredSafePosition) ++m_safePositionRestores;
        }
    }
    /** @details （詳細）経路が用意できた時点ではなく、新指示の区間で実際に移動した時点の応答時間を記録する。
     * 旧経路の歩行・危険判定による復帰・攻撃中の停止は、新指示への反応として数えない。 */
    if (m_clickReactionPending && m_routeMatchesClick && !rejectedMovement && FlatDistance(reactionPosition,m_player)>0.001f)
    {
        m_clickReactionLastMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-m_clickReactionStart).count();
        m_clickReactionPeakMs=(std::max)(m_clickReactionPeakMs,m_clickReactionLastMs);
        m_clickReactionPending=false;
    }
    /** @details （詳細）十分に前進できたら連続失敗回数を解除する。失敗時は同じ目的地を最大2回だけ再探索し、
     * 到達不能な指示を毎フレーム探索し続けることを防ぐ。安全な位置への巻き戻しは維持する。 */
    if (FlatDistance(m_player,m_moveRetryOrigin)>=32.0f)
    {
        m_moveRetryCount=0;
        m_moveRetryOrigin=m_player;
    }
    if (rejectedMovement)
    {
        m_hasMoveGoal=false;
        if (!m_safeRecoveryFailed && (hadMoveGoal || hadPendingMove) && m_moveRetryCount<2)
        {
            ++m_moveRetryCount;
            m_moveRetryOrigin=m_player;
            if (m_orderedTarget>=2 && m_orderedTarget==AvailableTarget())
                SetStructureAttackPath(m_requestedMoveGoal,true);
            else SetMovePath(m_requestedMoveGoal,true);
        }
        if (!m_hasMoveGoal && !HasNavigationJob())
        {
            m_orderedTarget=-1;
            m_attackMoveActive=false;
        }
    }
}


/** @brief （概要）編集予定位置の床・グリッド・建造物との重なりを確認する。 */
FieldScene::PlacementStatus FieldScene::CheckPlacement(std::size_t index, Vector3& position)
{
    /** @details （詳細）床がない場合は現在の対応オブジェクトの高さに仮表示する。 */
    const bool player=index==0;
    const bool guardian=index==1 || index==2;
    const std::size_t objectIndex=guardian ? index-1 : player ? 0 : index-3;
    position=player ? m_editPlayerStart : guardian ? m_editGuardians[objectIndex] : m_editStructures[objectIndex];
    float ground = 0.0f;
    if (!m_floorCollision.GetGroundHeight(position.x,position.z,ground))
    {
        position.y = player ? m_player.y : guardian ? m_guardians[objectIndex].y : m_structures[objectIndex].y;
        return PlacementStatus::NoFloor;
    }
    position.y = ground;
    if (position.x < m_cameraMin.x || position.x >= m_cameraMax.x ||
        position.z < m_cameraMin.z || position.z >= m_cameraMax.z)
        return PlacementStatus::OutsideGrid;
    const Node* node = m_navigationGrid.GetNodeFromWorld(position);
    if (!node) return PlacementStatus::OutsideGrid;
    const std::size_t cell=static_cast<std::size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
    const float radius=guardian || player ? m_bodyRadius : 40.0f;
    /** @details （詳細）地形と壁を確認し、保存予定の建造物も他の配置から避ける。 */
    if (cell>=m_terrainWalkable.size() || !m_terrainWalkable[cell] || m_wallCollision.IsBlocked(position,radius))
        return PlacementStatus::Blocked;
    for (std::size_t i=0; i<m_editStructures.size(); ++i)
    {
        if (!guardian && !player && i==objectIndex) continue;
        if (GameSession::Campaign().structureHp[i] <= 0) continue;
        if (FlatDistance(position,m_editStructures[i]) < radius+40.0f)
            return PlacementStatus::StructureOverlap;
    }
    return PlacementStatus::Valid;
}
