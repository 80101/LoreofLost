/** @file
 * @brief （概要）固定地形の事前計算・保存キャッシュ・グリッド再構築。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "FieldNavigationDetail.h"
#include "../session/GameSession.h"
#include "../../system/platform/RuntimePaths.h"
#include "../../system/navigation/NavigationCache.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>
#include <sstream>
#include <iomanip>
#include <locale>
using namespace FieldDetail;

/** @brief （概要）地形・グリッド・身体サイズの変更に合わせて計算保証を更新する。 */
void FieldScene::RefreshNavigationCache()
{
    const uint64_t grid=m_navigationGrid.GetRevision(),floor=m_floorCollision.GetRevision(),wall=m_wallCollision.GetRevision();
    const size_t count=static_cast<size_t>(m_navigationGrid.GetWidth())*m_navigationGrid.GetHeight();
    if (floor==m_cachedFloorRevision && wall==m_cachedWallRevision && count==m_safeNodeCache.size() &&
        m_bodyRadius==m_cachedBodyRadius && m_bodyHeight==m_cachedBodyHeight)
    {
        /** @details （詳細）建造物の追加・破壊だけでは固定地形の計算を捨てない。動的な可否は利用時に別途重ねる。 */
        if (grid!=m_cachedGridRevision)
        {
            m_pathShortcutFrom=m_pathShortcutTo=0; m_pathOptimizationIndex=~size_t(0);
            m_cachedGridRevision=grid;
        }
        return;
    }
    m_staticNavigationReady=false;
    m_safeNodeCache.assign(count,0);
    m_clearanceCache.assign(count,0);
    m_safePointCache.clear();
    m_groundedNodeCache.resize(count);
    m_safeEdgeCache.assign(count,{});
    m_cachedGridRevision=grid; m_cachedFloorRevision=floor; m_cachedWallRevision=wall;
    m_cachedBodyRadius=m_bodyRadius; m_cachedBodyHeight=m_bodyHeight;
    m_pathShortcutFrom=m_pathShortcutTo=0;
    m_pathOptimizationIndex=~size_t(0);
    /** @details （詳細）探索用配列はロード・再構築時に確保し、クリック時は世代番号だけを進めて再利用する。 */
    auto& job=m_navigationJob;
    if (job.cost.size()!=count)
    {
        job.cost.resize(count); job.parent.resize(count); job.seen.assign(count,0); job.epoch=0;
        job.open.reserve(count); job.raw.reserve(count); job.reversed.reserve(count); job.smooth.reserve(count);
    }
}

/** @brief （概要）固定地形の安全な停止点と隣接区間を事前計算する。 */
void FieldScene::PrecomputeStaticNavigation()
{
    const auto begin=std::chrono::steady_clock::now();
    m_buildingStaticNavigation=true;
    const int width=m_navigationGrid.GetWidth(),height=m_navigationGrid.GetHeight();
    /** @details （詳細）まず全ノードの床と全身を計算する。次に区間を調べるので、両端の確認は再利用できる。 */
    for (int z=0;z<height;++z)
        for (int x=0;x<width;++x)
        {
            Vector3 point=m_navigationGrid.GetNode(x,z)->worldPos;
            TryGroundPlayerPosition(point);
        }
    for (int z=0;z<height;++z)
        for (int x=0;x<width;++x)
        {
            Node* from=m_navigationGrid.GetNode(x,z);
            const size_t index=static_cast<size_t>(z)*width+x;
            for (int dz=-1;dz<=1;++dz)
                for (int dx=-1;dx<=1;++dx)
                {
                    /** @details （詳細）-1～1のXZオフセットを3×3の0～8へ対応させる。安全キャッシュの0は未確認、1は通行可、2は不可。真偽値へ置換すると未確認を区別できなくなる。 */
                    const int direction=(dz+1)*3+dx+1;
                    Node* to=m_navigationGrid.GetNode(x+dx,z+dz);
                    if (m_safeNodeCache[index]!=1 || !DynamicNeighborOpen(m_navigationGrid,from,to) ||
                        m_safeNodeCache[static_cast<size_t>(to->z)*width+to->x]!=1)
                    {
                        m_safeEdgeCache[index][direction]=2;
                        continue;
                    }
                    CanTraversePlayerSegment(from->worldPos,to->worldPos);
                }
        }
    /** @brief （概要）身体の周囲20単位まで壁がない領域を準備する。
     * @details （詳細）拡張した球が壁に触れなければ、その球に包含される身体も壁に触れない。
     * 余裕がないノードを歩行不可にはしない。そこでは従来の詳細確認を使う。 */
    for (size_t i=0;i<m_safeNodeCache.size();++i)
    {
        if (m_safeNodeCache[i]!=1) continue;
        const auto center=m_groundedNodeCache[i];
        const float axis=(std::max)(0.0f,m_bodyHeight-2*m_bodyRadius);
        const int intervals=(std::max)(1,static_cast<int>(std::ceil(axis/m_bodyRadius)));
        bool clear=true;
        for (int j=0;j<=intervals && clear;++j)
            clear=!m_wallCollision.IsBlocked(center+Vector3(0,m_bodyRadius+axis*j/intervals,0),m_bodyRadius+20.0f);
        m_clearanceCache[i]=clear ? 1 : 0;
    }
    m_buildingStaticNavigation=false;
    m_staticNavigationReady=true;
    m_staticNavigationBuildMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
}

/** @brief （概要）マップと身体の条件からグリッドを復元または再構築する。 */
void FieldScene::RebuildNavigationGrid()
{
    CancelNavigationJob();
    m_routeStamp.valid=false; m_movementSegment.stamp.valid=false; m_standingPoint.stamp.valid=false;
    const auto ioStart=std::chrono::steady_clock::now();
    /** @details （詳細）変換済みコリジョンの内容・範囲・身体と判定規則を照合する。
     * 実行中だけのリビジョン番号をファイル条件には使わない。 */
    std::ostringstream signature;signature.imbue(std::locale::classic());signature<<std::setprecision(9);
    signature<<"{\"floorHash\":\""<<m_floorCollision.GetContentFingerprint()<<"\",\"wallHash\":\""<<m_wallCollision.GetContentFingerprint()
        <<"\",\"mapScale\":"<<m_mapScale<<",\"minX\":"<<m_cameraMin.x<<",\"maxX\":"<<m_cameraMax.x
        <<",\"minZ\":"<<m_cameraMin.z<<",\"maxZ\":"<<m_cameraMax.z<<",\"cellSize\":20,\"bodyRadius\":"<<m_bodyRadius
        <<",\"bodyHeight\":"<<m_bodyHeight<<",\"clearancePadding\":20,\"probeSpacing\":4,\"wallInteriors\":true}";
    const std::string conditions=signature.str();
    const auto cacheDirectory=RuntimePaths::userData/"navigation";
    std::vector<NavigationCache::Cell> cells;
    const double width=(m_cameraMax.x-m_cameraMin.x)/20.0f,height=(m_cameraMax.z-m_cameraMin.z)/20.0f;
    const bool valid=std::isfinite(width)&&std::isfinite(height)&&width>=1&&height>=1&&width<=100000&&height<=100000&&width*height<=4000000;
    const size_t count=valid ? static_cast<size_t>(width)*static_cast<size_t>(height) : 0;
    bool restored=valid && (NavigationCache::Load(cacheDirectory,conditions,count,cells) ||
        NavigationCache::Load(RuntimePaths::root/"assets/SaveDate/navigation",conditions,count,cells));
    if(restored)
    {
        std::vector<float> heights;std::vector<bool> terrain;heights.reserve(count);terrain.reserve(count);
        for(const auto& cell:cells){heights.push_back(cell.height);terrain.push_back(cell.walkable);}
        restored=m_navigationGrid.RestoreStatic(m_wallCollision,m_cameraMin.x,m_cameraMax.x,m_cameraMin.z,m_cameraMax.z,20,heights,terrain);
    }
    m_navigationCacheIoMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-ioStart).count();
    /** @details （詳細）建造物を登録する前の地形だけを復元・保存する。現在の破壊状態は最後に重ねる。 */
    if(!restored)
    {
        if (m_cameraMin.x < m_cameraMax.x && m_cameraMin.z < m_cameraMax.z)
            m_navigationGrid.Build(m_floorCollision,m_wallCollision,m_cameraMin.x,m_cameraMax.x,
                m_cameraMin.z,m_cameraMax.z,20.0f,m_bodyRadius,true);
        m_terrainWalkable.clear();
        for (int z=0; z<m_navigationGrid.GetHeight(); ++z)
            for (int x=0; x<m_navigationGrid.GetWidth(); ++x)
                m_terrainWalkable.push_back(m_navigationGrid.GetNode(x,z)->walkable);
        /** @details （詳細）建造物の通行禁止とは分離し、固定地形と身体サイズの通行情報をロード中にすべて作る。 */
        m_cachedFloorRevision=~uint64_t(0);
        RefreshNavigationCache();
        PrecomputeStaticNavigation();
        cells.clear();cells.reserve(m_terrainWalkable.size());
        for(size_t i=0;i<m_terrainWalkable.size();++i)
        {
            const auto* node=m_navigationGrid.GetNode(static_cast<int>(i)%m_navigationGrid.GetWidth(),static_cast<int>(i)/m_navigationGrid.GetWidth());
            NavigationCache::Cell cell;cell.walkable=m_terrainWalkable[i];cell.height=node->worldPos.y;
            cell.safe=m_safeNodeCache[i];cell.ground=cell.safe==1 ? m_groundedNodeCache[i].y : 0;
            cell.clear=m_clearanceCache[i];cell.edges=m_safeEdgeCache[i];cells.push_back(cell);
        }
        const auto saveStart=std::chrono::steady_clock::now();
        const bool saved=NavigationCache::Save(cacheDirectory,conditions,cells);
        m_navigationCacheIoMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-saveStart).count();
        m_navigationCacheStatus=saved ? reinterpret_cast<const char*>(u8"再生成・保存完了（初回／条件不一致／欠損・破損）") : reinterpret_cast<const char*>(u8"再生成完了・保存失敗（メモリ上の結果を使用）");
    }
    else
    {
        m_cachedFloorRevision=~uint64_t(0);RefreshNavigationCache();
        m_terrainWalkable.resize(count);
        for(size_t i=0;i<count;++i)
        {
            const auto& c=cells[i];const auto* n=m_navigationGrid.GetNode(static_cast<int>(i)%m_navigationGrid.GetWidth(),static_cast<int>(i)/m_navigationGrid.GetWidth());
            m_terrainWalkable[i]=c.walkable;m_safeNodeCache[i]=c.safe;m_clearanceCache[i]=c.clear;m_safeEdgeCache[i]=c.edges;
            m_groundedNodeCache[i]=Vector3(n->worldPos.x,c.ground,n->worldPos.z);
        }
        m_staticNavigationReady=true;m_staticNavigationBuildMs=0;
        m_navigationCacheStatus=reinterpret_cast<const char*>(u8"条件・整合性を検証してファイルから復元");
    }
    for (int i=0; i<2; ++i)
        if (GameSession::Campaign().structureHp[i] > 0)
            m_navigationGrid.AddObstacle(m_structures[i],40.0f);
    /** @details （詳細）構築直後にキャッシュの器を用意し、最初のクリックに初期確保を集中させない。 */
    RefreshNavigationCache();
}


