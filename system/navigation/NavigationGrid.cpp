/** @file
 * @brief （概要）床・壁・障害物から作る歩行グリッドと、その接続・可視化。
 */
#include "NavigationGrid.h"
#include "../collision/MapCollision.h"
#include "../rendering/SphereDrawer.h"
#include <algorithm>
#include <cmath>

bool NavigationGrid::RestoreStatic(MapCollision& wall,float minX,float maxX,float minZ,float maxZ,float cell,
    const std::vector<float>& heights,const std::vector<bool>& walkable)
{
    if(!std::isfinite(cell) || cell<=0 || !std::isfinite(minX) || !std::isfinite(maxX) ||
        !std::isfinite(minZ) || !std::isfinite(maxZ) || maxX<=minX || maxZ<=minZ) return false;
    const double w=(maxX-minX)/cell,h=(maxZ-minZ)/cell;
    /** @details （詳細）各辺100000・総数4000000はキャッシュ復元時の確保量上限。ゲームの歩行範囲ではなく、異常ファイルによる過大確保を拒否する。1未満ではセルを作れない。 */
    if(w<1 || h<1 || w>100000 || h>100000 || w*h>4000000) return false;
    const int width=static_cast<int>(w),height=static_cast<int>(h);
    if(heights.size()!=static_cast<size_t>(width)*height || walkable.size()!=heights.size()) return false;
    std::vector<Node> nodes(heights.size());
    for(size_t i=0;i<nodes.size();++i)
    {
        if(!std::isfinite(heights[i])) return false;
        auto& n=nodes[i]; n.x=static_cast<int>(i)%width;n.z=static_cast<int>(i)/width;
        /** @details （詳細）Buildと同じ演算順にして、拡縮時も中心座標の浮動小数誤差を一致させる。 */
        n.worldPos=Vector3(minX+n.x*cell+cell*0.5f,heights[i],minZ+n.z*cell+cell*0.5f);n.walkable=walkable[i];
    }
    m_nodes.swap(nodes);m_width=width;m_height=height;m_cellSize=cell;m_originX=minX;m_originZ=minZ;m_wall=&wall;++m_revision;
    return true;
}

void NavigationGrid::Build(
    MapCollision& floor,
    MapCollision& wall,
    float minX,
    float maxX,
    float minZ,
    float maxZ,
    float cellSize,
    float playerradius,
    bool fillWallInteriors)
{
    ++m_revision;

    m_wall = &wall;

    m_cellSize = cellSize;

    m_originX = minX;
    m_originZ = minZ;

    m_width =
        (int)((maxX - minX) / cellSize);

    m_height =
        (int)((maxZ - minZ) / cellSize);

    m_nodes.clear();

    m_nodes.resize(m_width * m_height);

    for (int z = 0; z < m_height; z++)
    {
        for (int x = 0; x < m_width; x++)
        {
            Node& node =
                m_nodes[z * m_width + x];

            node.x = x;
            node.z = z;

            /** @details （詳細）0.5セルを加えてノードをセルの中心へ置く。セル境界を表す座標とは用途が異なるため、この半セル補正を床の高さへ適用しない。 */
            float worldX =minX + x * cellSize + cellSize * 0.5f;

            float worldZ =minZ + z * cellSize + cellSize * 0.5f;

            float y;

            node.worldPos = Vector3(worldX, 0.0f, worldZ);

            if (!floor.GetGroundHeight(worldX, worldZ, y))
            {
                node.walkable = false;
            }
            else
            {
                node.worldPos.y = y + 0.5f;

                node.walkable = !wall.IsBlocked(node.worldPos, playerradius);
                /** @details （詳細）表面から半径以上離れた壁の内部も塞ぐ。壁の外縁は従来の半径判定で保護する。 */
                if (fillWallInteriors && node.walkable && wall.IsInsideWallVolume(node.worldPos))
                    node.walkable=false;
            }
        }
    }

    /** @details （詳細）フィールドでは床なし・小さな壁・壁内部の判定を優先する。
     * 周囲が歩けるという理由だけで、これらの歩行不可マスを復活させない。 */
    if (fillWallInteriors) return;

    // 完全に孤立した歩行不可ノードを補正
    std::vector<bool> restoreWalkable(m_nodes.size(), false);

    for (int z = 0; z < m_height; z++)
    {
        for (int x = 0; x < m_width; x++)
        {
            Node& node = m_nodes[z * m_width + x];

            // すでに歩けるなら何もしない
            if (node.walkable)
            {
                continue;
            }

            bool allNeighborsWalkable = true;

            // 周囲8近傍を調べる
            for (int dz = -1; dz <= 1; dz++)
            {
                for (int dx = -1; dx <= 1; dx++)
                {
                    // 自分自身は除外
                    if (dx == 0 && dz == 0)
                    {
                        continue;
                    }

                    Node* neighbor =
                        GetNode(
                            x + dx,
                            z + dz);

                    // グリッド外なら
                    // 完全な8近傍ではないので補正しない
                    if (neighbor == nullptr)
                    {
                        allNeighborsWalkable = false;
                        break;
                    }

                    // 1つでも歩けないノードがあれば
                    // 孤立ノードではない
                    if (!neighbor->walkable)
                    {
                        allNeighborsWalkable = false;
                        break;
                    }
                }

                if (!allNeighborsWalkable)
                {
                    break;
                }
            }

            // 周囲8近傍がすべて歩ける
            if (allNeighborsWalkable)
            {
                restoreWalkable[
                    z * m_width + x
                ] = true;
            }
        }
    }

    // 補正対象をまとめて歩行可能にする
    for (size_t i = 0; i < m_nodes.size(); i++)
    {
        if (restoreWalkable[i])
        {
            m_nodes[i].walkable = true;
        }
    }
}

Node* NavigationGrid::GetNode(int x, int z)
{
    if (x < 0)
    {
        return nullptr;
    }
    if (z < 0)
    {
        return nullptr;
    }
    if (x >= m_width)
    {
        return nullptr;
    }
    if (z >= m_height)
    {
        return nullptr;
    }

    return &m_nodes[z * m_width + x];
}

bool NavigationGrid::GetBoundsInRadius(const Vector3& center, float radius,
    int& minX, int& maxX, int& minZ, int& maxZ) const
{
    /** @details （詳細）円を囲む四角形をセル番号に変換し、配列の範囲内に収める。 */
    if (m_width <= 0 || m_height <= 0 || m_cellSize <= 0.0f || radius < 0.0f) return false;
    const float left = center.x-radius, right = center.x+radius;
    const float nearZ = center.z-radius, farZ = center.z+radius;
    if (right < m_originX || farZ < m_originZ ||
        left >= m_originX+m_width*m_cellSize || nearZ >= m_originZ+m_height*m_cellSize) return false;
    minX = (std::clamp)(static_cast<int>(std::floor((left-m_originX)/m_cellSize)),0,m_width-1);
    maxX = (std::clamp)(static_cast<int>(std::floor((right-m_originX)/m_cellSize)),0,m_width-1);
    minZ = (std::clamp)(static_cast<int>(std::floor((nearZ-m_originZ)/m_cellSize)),0,m_height-1);
    maxZ = (std::clamp)(static_cast<int>(std::floor((farZ-m_originZ)/m_cellSize)),0,m_height-1);
    return true;
}

void NavigationGrid::GetNeighbors(Node* node, std::vector<Node*>& out)
{
    out.clear();


    if (node == nullptr)
    {
        return;
    }

    // 8方向
    static const int dx[8] =
    {
        -1,0,1,
        -1,1,
        -1,0,1
    };

    static const int dz[8] =
    {
        -1,-1,-1,
         0, 0,
         1, 1, 1
    };

    for (int i = 0; i < 8; i++)
    {
        int nx = node->x + dx[i];
        int nz = node->z + dz[i];

        Node* n = GetNode(nx, nz);

        if (n == nullptr)
        {
            continue;
        }

        // --------------------------------
        // 斜め移動か
        // --------------------------------
        bool diagonal =
            (dx[i] != 0 && dz[i] != 0);

        if (diagonal)
        {
            // 横方向
            Node* horizontal =
                GetNode(
                    node->x + dx[i],
                    node->z);

            // 縦方向
            Node* vertical =
                GetNode(
                    node->x,
                    node->z + dz[i]);

            // 横・縦のどちらかが壁なら
            // 斜め移動は禁止
            if (horizontal == nullptr ||
                vertical == nullptr)
            {
                continue;
            }

            if (!horizontal->walkable ||
                !vertical->walkable)
            {
                continue;
            }
        }

        // 最終的な移動先も歩ける必要がある
        if (!n->walkable)
        {
            continue;
        }

        out.push_back(n);
    }
}

void NavigationGrid::DrawOpenList(const std::vector<Node*>& list)
{
    Color blue(0, 0, 1, 1);

    for (auto n : list)
    {
        SRT srt;
        srt.pos = n->worldPos;
        srt.pos.y += 1;

        Box m_Box{ 18.0f,1.0f,18.0f }; 
        m_Box.Draw(srt, blue);
    }
}

void NavigationGrid::DrawClosedList(const std::vector<Node*>& list)
{
    Color cyan(0, 1, 1, 1);

    for (auto n : list)
    {
        SRT srt;
        srt.pos = n->worldPos;
        srt.pos.y += 1.0f;

        m_blockBox.Draw(srt, cyan);
    }
}

void NavigationGrid::DrawPath(const std::vector<Node*>& path)
{
    Color yellow(1, 1, 0, 1);

    Segment seg{ Vector3(), Vector3() };

    seg.SetWidth(4);

    for (size_t i = 0; i + 1 < path.size(); i++)
    {
        seg.SetPoints(
            path[i]->worldPos + Vector3(0, 2, 0),
            path[i + 1]->worldPos + Vector3(0, 2, 0));

        seg.Draw(SRT(), yellow);
    }
}

void NavigationGrid::ResetNodes()
{
    for (auto& node : m_nodes)
    {
        node.gCost = 0.0f;
        node.hCost = 0.0f;
        node.fCost = 0.0f;

        node.parent = nullptr;

        node.open = false;
        node.closed = false;
    }
}

Node* NavigationGrid::GetNodeFromWorld(const Vector3& pos)
{
    int x = (int)((pos.x - m_originX) / m_cellSize);
    int z = (int)((pos.z - m_originZ) / m_cellSize);

    return GetNode(x, z);
}

bool NavigationGrid::IsWalkable(const Vector3& pos)
{
    Node* node = GetNodeFromWorld(pos);

    if (node == nullptr)
        return false;

    return node->walkable;
}

Vector3 NavigationGrid::FindReachablePoint(const Vector3& start, const Vector3& goal)
{
    Vector3 dir = goal - start;

    float length = dir.Length();

    if (length < 0.01f)
    {
        return start;
    }

    dir.Normalize();

    // 一定間隔で歩行可能か確認する
    const float step = m_cellSize * 0.5f;

    // 現在までに確認できた歩行可能地点を保存
    Vector3 lastWalkable = start;

    // スタートからゴール方向へ少しずつ進みながら確認
    for (float d = 0; d <= length; d += step)
    {
        Vector3 pos = start + dir * d;

        // 歩行できない地点に到達したら、そこで探索を終了
        if (!IsWalkable(pos))
        {
            break;
        }

        // 歩行可能な地点を更新
        lastWalkable = pos;
    }

    // 最後に確認した歩行可能地点に対応するノードを取得
    Node* node = GetNodeFromWorld(lastWalkable);

    if (node)
    {
        // 到達可能な地点をゴールとして返す
        return node->worldPos;
    }

    return start;
}

std::vector<Vector3> NavigationGrid::TraceWalkableLine(const Vector3& start, const Vector3& goal, float radius)
{
    std::vector<Vector3> points;
    Vector3 direction=goal-start;
    direction.y=0;
    const float length=direction.Length();
    if (length<0.01f || m_cellSize<=0) return points;
    direction/=length;
    /** @details （詳細）ワールド座標からノードを求める既存関数の端数処理に頼らず、範囲外は明示的に止める。 */
    const auto inside=[&](const Vector3& p)
    {
        return p.x>=m_originX && p.z>=m_originZ &&
            p.x<m_originX+m_width*m_cellSize && p.z<m_originZ+m_height*m_cellSize;
    };
    if (!inside(start) || !IsWalkable(start,radius)) return points;
    Vector3 last=start;
    points.push_back(start);
    std::vector<Node*> neighbors;
    const auto canAdvance=[&](Vector3& next)
    {
        if (!inside(next)) return false;
        Node* from=GetNodeFromWorld(last);
        Node* to=GetNodeFromWorld(next);
        if (!from || !to || !to->walkable) return false;
        next.y=to->worldPos.y;
        if (!IsWalkable(next,radius)) return false;
        if (from==to) return true;
        /** @details （詳細）小刻みに進めても、斜めにセルをまたぐ瞬間にはA*と同じ角抜け禁止条件を確認する。 */
        GetNeighbors(from,neighbors);
        return std::find(neighbors.begin(),neighbors.end(),to)!=neighbors.end();
    };
    const float step=m_cellSize*0.2f;
    float distance=0;
    while (distance<length)
    {
        const float nextDistance=(std::min)(length,distance+step);
        Vector3 next=start+direction*nextDistance;
        if (!canAdvance(next))
        {
            /** @details （詳細）最初に通れない区間だけ二分探索し、壁から1ステップ分離れすぎない位置で止まる。 */
            float low=distance,high=nextDistance;
            for (int i=0;i<12;++i)
            {
                const float middle=(low+high)*0.5f;
                Vector3 candidate=start+direction*middle;
                if (canAdvance(candidate)) low=middle;
                else high=middle;
            }
            Vector3 end=start+direction*low;
            if (canAdvance(end)) points.push_back(end);
            break;
        }
        points.push_back(next);
        last=next;
        distance=nextDistance;
    }
    if (points.size()<2 || (points.back()-points.front()).LengthSquared()<0.0001f) points.clear();
    return points;
}

Node* NavigationGrid::FindAdjacentWalkableNode(Node* node)
{
    if (node == nullptr)
    {
        return nullptr;
    }

    // すでに歩けるならそのまま
    if (node->walkable)
    {
        return node;
    }

    // 指定地点の周囲8方向のノードを取得
    std::vector<Node*> neighbors;
    GetNeighbors(node, neighbors);

    Node* best = nullptr;
    float bestDist = FLT_MAX;

    // 周囲のノードから歩行可能なノードを探す
    for (auto n : neighbors)
    {
        if (!n->walkable)
        {
            continue;
        }

        // 指定地点からの距離を計算
        float dist = (n->worldPos - node->worldPos).Length();

        // 最も近い歩行可能ノードを選択
        if (dist < bestDist)
        {
            bestDist = dist;
            best = n;
        }
    }

    // 最も近い歩行可能ノードを返す
    return best;
}

void NavigationGrid::AddObstacle(const Vector3& center, float radius)
{
    ++m_revision;
    for (auto& node : m_nodes)
    {
        float d =
            (node.worldPos - center).Length();

        if (d < radius)
        {
            node.walkable = false;
        }
    }
}

void NavigationGrid::RemoveObstacle(const Vector3& center, float radius)
{
    ++m_revision;
    for (auto& node : m_nodes)
    {
        float d =
            (node.worldPos - center).Length();

        if (d < radius)
        {
            node.walkable = true;
        }
    }
}

void NavigationGrid::Draw()
{
    //--------------------------------
      // グリッド線
      //--------------------------------

    Color gridColor(0.4f, 0.4f, 0.4f, 1);

    float width =
        m_width * m_cellSize;

    float height =
        m_height * m_cellSize;

    float startX =
        m_originX;

    float startZ =
        m_originZ;

    //-----------------------------
    // 横線
    //-----------------------------

    for (int z = 0; z <= m_height; z++)
    {
        m_horizontal.SetPoints(

            Vector3(
                startX,
                0.2f,
                startZ + z * m_cellSize),

            Vector3(
                startX + width,
                0.2f,
                startZ + z * m_cellSize));

        m_horizontal.Draw(SRT(), gridColor);
    }

    //-----------------------------
    // 縦線
    //-----------------------------

    for (int x = 0; x <= m_width; x++)
    {
        m_vertical.SetPoints(

            Vector3(
                startX + x * m_cellSize,
                0.2f,
                startZ),

            Vector3(
                startX + x * m_cellSize,
                0.2f,
                startZ + height));

        m_vertical.Draw(SRT(), gridColor);
    }

    //--------------------------------
    // 歩けないセルだけ
    //--------------------------------

    Color red(1, 0, 0, 1);

    for (auto& node : m_nodes)
    {
        if (node.walkable)
            continue;

        SRT srt;

        srt.pos = node.worldPos;

        srt.pos.y += 0.2f;

        m_blockBox.Draw(srt, red);
    }
}

void NavigationGrid::DrawPath(const std::vector<Vector3>& path, const int& j)
{
    Color green(0, 1, 0, 1);
    Color red(1, 0, 0, 1);

    Segment seg{ Vector3(), Vector3() };
    seg.SetWidth(4);

    for (size_t i = 0; i + 1 < path.size(); i++)
    {
        seg.SetPoints(
            path[i] + Vector3(0, 2, 0),
            path[i + 1] + Vector3(0, 2, 0));
        switch (j)
        {
        case 0:
            seg.Draw(SRT(), green);
            break;
        case 1:
            seg.Draw(SRT(), red);
            break;
        }
    }
}

void NavigationGrid::Draw(const Vector3& center, float drawRadius)
{
    Color gridColor(0.4f, 0.4f, 0.4f, 1);
    Color red(1, 0, 0, 1);

    float radiusSq = drawRadius * drawRadius;

    //--------------------------------
    // 横線
    //--------------------------------
    for (int z = 0; z <= m_height; z++)
    {
        float worldZ = m_originZ + z * m_cellSize;

        // プレイヤーから遠い線は描画しない
        if (fabs(worldZ - center.z) > drawRadius)
            continue;

        float startX = center.x - drawRadius;
        float endX = center.x + drawRadius;

        m_horizontal.SetPoints(
            Vector3(startX, 0.2f, worldZ),
            Vector3(endX, 0.2f, worldZ));

        m_horizontal.Draw(SRT(), gridColor);
    }

    //--------------------------------
    // 縦線
    //--------------------------------
    for (int x = 0; x <= m_width; x++)
    {
        float worldX = m_originX + x * m_cellSize;

        if (fabs(worldX - center.x) > drawRadius)
            continue;

        float startZ = center.z - drawRadius;
        float endZ = center.z + drawRadius;

        m_vertical.SetPoints(
            Vector3(worldX, 0.2f, startZ),
            Vector3(worldX, 0.2f, endZ));

        m_vertical.Draw(SRT(), gridColor);
    }

    //--------------------------------
    // 歩行不可セル
    //--------------------------------
    for (auto& node : m_nodes)
    {
        if (node.walkable)
            continue;

        Vector3 diff = node.worldPos - center;

        // 半径外は描画しない
        if (diff.x * diff.x + diff.z * diff.z > radiusSq)
            continue;

        SRT srt;
        srt.pos = node.worldPos;
        srt.pos.y += 0.2f;

        m_blockBox.Draw(srt, red);
    }
}

void NavigationGrid::DrawWalkability(const Vector3& center, float drawRadius, bool nearbyOnly, bool showWalkable, bool showBlocked)
{
    if ((!showWalkable && !showBlocked) || m_nodes.empty()) return;
    int minX=0,maxX=m_width-1,minZ=0,maxZ=m_height-1;
    /** @details （詳細）周辺表示では最初に添字範囲を絞り、全セルを毎回走査しない。全体表示では距離制限を適用しない。 */
    if (nearbyOnly && !GetBoundsInRadius(center,drawRadius,minX,maxX,minZ,maxZ)) return;
    const float radiusSquared=drawRadius*drawRadius;
    const Color green(0.15f,1.0f,0.25f,1.0f),red(1.0f,0.15f,0.1f,1.0f);
    for (int z=minZ;z<=maxZ;++z)
    {
        for (int x=minX;x<=maxX;++x)
        {
            const Node& node=m_nodes[static_cast<size_t>(z)*m_width+x];
            if (node.walkable ? !showWalkable : !showBlocked) continue;
            const float dx=node.worldPos.x-center.x,dz=node.worldPos.z-center.z;
            if (nearbyOnly && dx*dx+dz*dz>radiusSquared) continue;
            SRT srt;
            srt.pos=node.worldPos+Vector3(0,0.2f,0);
            /** @details （詳細）セルの90%を占める枠を描き、隣接セルの区切りを残す。高さは登録済みノードを基準にする。 */
            srt.scale=Vector3(m_cellSize/20.0f,1.0f,m_cellSize/20.0f);
            m_blockBox.Draw(srt,node.walkable ? green : red);
        }
    }
}

bool NavigationGrid::IsLineWalkable(const Vector3& start, const Vector3& end, float radius)
{
    Vector3 direction = end - start;

    float distance = direction.Length();

    if (distance < 0.001f)
    {
        return IsWalkable(start, radius);
    }

    // サンプリング間隔
    const float step = m_cellSize * 0.25f;

    int count =
        static_cast<int>(std::ceil(distance / step));

    for (int i = 0; i <= count; i++)
    {
        float t =
            static_cast<float>(i) / count;

        Vector3 pos =
            start + (end - start) * t;

        if (!IsWalkable(pos, radius))
        {
            return false;
        }
    }

    return true;
}

bool NavigationGrid::IsWalkable(const Vector3& pos, float radius)
{
    Node* node = GetNodeFromWorld(pos);

    if (node == nullptr)
    {
        return false;
    }

    // ノード自体が歩行不能
    if (!node->walkable)
    {
        return false;
    }

    // プレイヤーの半径を考慮した壁判定
    if (m_wall != nullptr)
    {
        if (m_wall->IsBlocked(pos, radius))
        {
            return false;
        }
    }

    return true;
}
