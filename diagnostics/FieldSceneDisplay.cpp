/** @file
 * @brief （概要）フィールドの配置・判定・経路・守備範囲の可視化。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
/** @details （詳細）編集用数値の表記：Slider/Dragの最小・最大は右側ラベルに対応する設定の編集範囲、Dragの直後の小数はマウス移動への感度。
 * %.nfのnは表示小数桁数で保存精度ではない。
 * 色は0～1またはIM_COL32の0～255、単位は各項目の秒・倍率・px表示に従う。
 * 採用範囲の実測根拠は未記録のものを含む。
 */
#include "../scene/FieldScene.h"
#include "../gameplay/field/FieldConstants.h"
#include "../gameplay/session/GameSession.h"
#include "../system/rendering/Renderer.h"
#include "../system/rendering/LineDrawer.h"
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

/** @brief （概要）配置予定点・コリジョン・グリッド・経路・守備範囲を元の順に描く。 */
void FieldScene::DrawFieldDiagnostics()
{
    /** @details （詳細）確認用の線は実際のワールド座標に描き、床と重ならないよう少し上げる。 */
    SetLineWidth(1.5f);
    const auto line = [](const Vector3& a, const Vector3& b, const Color& color)
    {
        Vector3 direction = b-a;
        const float length = direction.Length();
        if (length <= 0.001f) return;
        direction /= length;
        LineDrawerDraw(length,a,direction,color);
    };
    if (m_showPlacementPreview)
    {
        /** @details （詳細）編集中の位置を円と縦線で示す。壁の内部でも確認できるよう深度判定を一時的に外す。 */
        Renderer::SetDepthEnable(false);
        for (std::size_t i=0; i<5; ++i)
        {
            Vector3 position{};
            const PlacementStatus status=CheckPlacement(i,position);
            const Color colors[] = {Color(0.25f,1,0.25f,1),Color(0.1f,1,0.9f,1),
                Color(0.4f,0.65f,1,1),Color(1,0.75f,0.15f,1),Color(0.9f,0.4f,1,1)};
            const Color color = status != PlacementStatus::Valid ? Color(1,0.1f,0.1f,1) :
                colors[i];
            const Vector3 center=position+Vector3(0,3,0);
            const float radius=i>=3 ? 40.0f : (std::max)(m_bodyRadius,12.0f);
            constexpr int segments=32;
            for (int n=0; n<segments; ++n)
            {
                const float a=2.0f*PI*n/segments, b=2.0f*PI*(n+1)/segments;
                line(center+Vector3(std::cos(a)*radius,0,std::sin(a)*radius),
                    center+Vector3(std::cos(b)*radius,0,std::sin(b)*radius),color);
            }
            line(center,center+Vector3(0,i==3 ? kTowerModelHeight : i==4 ? kNexusModelHeight : (std::max)(m_bodyHeight,50.0f),0),color);
        }
        Renderer::SetDepthEnable(true);
    }
    if (m_showCharacterCollision)
    {
        /** @details （詳細）球の3方向の輪を描き、モデルを隠さず判定の大きさを確認できるようにする。 */
        const auto sphere = [&](const Vector3& center, float radius, const Color& color)
        {
            constexpr int segments = 32;
            for (int plane=0; plane<3; ++plane)
            for (int i=0; i<segments; ++i)
            {
                const auto point = [&](int n)
                {
                    const float angle=2.0f*PI*n/segments;
                    const float a=std::cos(angle)*radius, b=std::sin(angle)*radius;
                    return center+(plane==0 ? Vector3(a,0,b) : plane==1 ? Vector3(a,b,0) : Vector3(0,a,b));
                };
                line(point(i),point(i+1),color);
            }
        };
        /** @details （詳細）矢とクリックの判定を、共通の軸とそれぞれの半径で表示する。 */
        const auto capsule = [&](const Vector3& foot, float radius, const Color& color)
        {
            const Vector3 bottom=foot+Vector3(0,m_bodyRadius,0);
            const Vector3 top=foot+Vector3(0,m_bodyHeight-m_bodyRadius,0);
            sphere(bottom,radius,color);
            sphere(top,radius,color);
            for (int n=0; n<4; ++n)
            {
                const float angle=2.0f*PI*n/4;
                const Vector3 offset(std::cos(angle)*radius,0,std::sin(angle)*radius);
                line(bottom+offset,top+offset,color);
            }
        };
        capsule(m_player,m_bodyRadius,Color(0.1f,0.9f,1.0f,1.0f));
        const auto& campaign = GameSession::Campaign();
        for (int i=0; i<2; ++i)
            if (!campaign.guardianDefeated[i])
            {
                capsule(m_guardians[i],m_bodyRadius,Color(1.0f,0.85f,0.1f,1.0f));
                if (AvailableTarget() == i)
                    capsule(m_guardians[i],m_bodyRadius*kGuardianPickRadiusScale,Color(1.0f,0.35f,0.1f,1.0f));
            }
    }
    if (m_showCollision)
    {
        m_floorCollision.DrawDebug(m_player,500.0f,Color(0.1f,0.8f,1.0f,1.0f));
        m_wallCollision.DrawDebug(m_player,500.0f,Color(1.0f,0.2f,0.8f,1.0f));
    }
    if (m_showGrid || m_showBlockedGrid)
    {
        int minX=0, maxX=-1, minZ=0, maxZ=-1;
        /** @details （詳細）周辺のセル番号だけを調べ、全ノードの走査を避ける。 */
        m_navigationGrid.GetBoundsInRadius(m_player,m_gridDisplayRadius,minX,maxX,minZ,maxZ);
        for (int z=minZ; z<=maxZ; ++z)
        for (int x=minX; x<=maxX; ++x)
        {
            const Node* node = m_navigationGrid.GetNode(x,z);
            if (!node || (node->walkable ? !m_showGrid : !m_showBlockedGrid)) continue;
            const float dx=node->worldPos.x-m_player.x, dz=node->worldPos.z-m_player.z;
            if (dx*dx+dz*dz > m_gridDisplayRadius*m_gridDisplayRadius) continue;
            Vector3 p=node->worldPos;
            float floorHeight = 0.0f;
            p.y = m_floorCollision.GetGroundHeight(p.x,p.z,floorHeight) ? floorHeight+3.0f : m_player.y+3.0f;
            const Color color = node->walkable ? Color(0.1f,1.0f,0.2f,1.0f) : Color(1.0f,0.15f,0.15f,1.0f);
            const Vector3 corners[] = {p+Vector3(-9,0,-9),p+Vector3(9,0,-9),
                p+Vector3(9,0,9),p+Vector3(-9,0,9),p+Vector3(-9,0,-9)};
            for (int i=0; i<4; ++i) line(corners[i],corners[i+1],color);
        }
    }
    const auto path = [&](const std::vector<Vector3>& points, const Color& color)
    {
        for (std::size_t i=1; i<points.size(); ++i)
            line(points[i-1]+Vector3(0,5,0),points[i]+Vector3(0,5,0),color);
    };
    /** @details （詳細）探索経路を太く先に描き、重なる短縮経路の縁から黄色が見えるようにする。 */
    if (m_showSearchPath)
    {
        SetLineWidth(3.5f);
        path(m_searchPath,Color(1.0f,0.85f,0.1f,1.0f));
    }
    if (m_showPath)
    {
        /** @details （詳細）青緑は少し高く細く描き、重なった時の深度競合を抑える。 */
        SetLineWidth(1.5f);
        const Vector3 lift(0,5.5f,0);
        const Color moveColor(0.1f,1.0f,1.0f,1.0f);
        /** @details （詳細）移動中に確定した短縮も表示へ反映し、確認用の線と実際に使う区間を一致させる。 */
        for (std::size_t i=m_hasMoveGoal ? m_pathIndex : 0; i+1<m_path.size();)
        {
            const std::size_t next=m_pathShortcutFrom==i && m_pathShortcutTo>i && m_pathShortcutTo<m_path.size()
                ? m_pathShortcutTo : i+1;
            line(m_path[i]+lift,m_path[next]+lift,moveColor);
            i=next;
        }
        /** @details （詳細）経由点が一つでも、現在位置から次の地点までの予定経路を示す。 */
        if (m_hasMoveGoal && m_pathIndex < m_path.size())
            line(m_player+lift,m_path[m_pathIndex]+lift,moveColor);
    }
    SetLineWidth(1.5f);
    if (m_showEnemyPath)
        for (const auto& enemyPath : m_enemyPaths) path(enemyPath,Color(1.0f,0.1f,0.1f,1.0f));
    /** @details （詳細）攻略中の敵ではなく、プルダウンで選んだ敵の範囲を表示する。
     * 配置確認に使えるよう、攻略順待ちや撃破済みの対象も同じ保存座標を基準に表示する。 */
    {
        const int active = m_selectedGuardian;
        if (active >= 0 && active < 2)
        {
            const auto& visibility=m_guardianRangeVisibility[active];
            /** @details （詳細）索敵は水色、攻撃射程は橙、建造物を中心とする守備範囲は薄い赤で描く。 */
            const Vector3 center = m_guardians[active]+Vector3(0,5,0);
            constexpr int segments = 64;
            for (int i=0; i<segments; ++i)
            {
                const float a = 2.0f*PI*i/segments, b = 2.0f*PI*(i+1)/segments;
                if (visibility.attack) line(center+Vector3(std::cos(a)*m_enemyAttackRange,0,std::sin(a)*m_enemyAttackRange),
                    center+Vector3(std::cos(b)*m_enemyAttackRange,0,std::sin(b)*m_enemyAttackRange),
                    Color(1.0f,0.4f,0.1f,1.0f));
                const float vision=m_guardianSettings[active].vision;
                if (visibility.vision) line(center+Vector3(std::cos(a)*vision,0,std::sin(a)*vision),
                    center+Vector3(std::cos(b)*vision,0,std::sin(b)*vision),Color(0.2f,0.8f,1,1));
                const Vector3 structure=m_structures[active]+Vector3(0,5,0);
                const float leash=m_guardianSettings[active].leash;
                if (visibility.leash) line(structure+Vector3(std::cos(a)*leash,0,std::sin(a)*leash),
                    structure+Vector3(std::cos(b)*leash,0,std::sin(b)*leash),Color(1,0.3f,0.3f,0.6f));
            }
        }
    }
}

