/** @file
 * @brief （概要）床高さの取得、壁接触と三角形の空間分割。歩行経路の生成は呼び出し側が担当する。
 */
#include	"../resources/MeshManager.h"
#include	"../scene/SceneClassFactory.h"
#include    "MapCollision.h"
#include    "../rendering/CStaticMesh.h"
#include    "../rendering/LineDrawer.h"
#include <chrono>

std::vector<std::array<Vector3, 3>> MapCollision::GetGroundTriangles(const Vector3& center, float radius) const
{
    std::vector<std::array<Vector3, 3>> result;
    for (const auto& t : m_floorTriangles)
    {
        if ((std::max)({t.v0.x,t.v1.x,t.v2.x}) < center.x-radius ||
            (std::min)({t.v0.x,t.v1.x,t.v2.x}) > center.x+radius ||
            (std::max)({t.v0.z,t.v1.z,t.v2.z}) < center.z-radius ||
            (std::min)({t.v0.z,t.v1.z,t.v2.z}) > center.z+radius) continue;
        result.push_back({t.v0,t.v1,t.v2});
    }
    return result;
}

void MapCollision::DrawDebug(const Vector3& center, float radius, const Color& color) const
{
    /** @details （詳細）近くの三角形を描き、地面と重なる線を少し上げる。 */
    const auto draw = [&](const std::vector<Triangle>& triangles)
    {
        for (const auto& tri : triangles)
        {
            const float minX = (std::min)({tri.v0.x,tri.v1.x,tri.v2.x});
            const float maxX = (std::max)({tri.v0.x,tri.v1.x,tri.v2.x});
            const float minZ = (std::min)({tri.v0.z,tri.v1.z,tri.v2.z});
            const float maxZ = (std::max)({tri.v0.z,tri.v1.z,tri.v2.z});
            if (maxX < center.x-radius || minX > center.x+radius ||
                maxZ < center.z-radius || minZ > center.z+radius) continue;
            const Vector3 points[] = {tri.v0,tri.v1,tri.v2,tri.v0};
            for (int i=0; i<3; ++i)
            {
                Vector3 direction = points[i+1]-points[i];
                const float length = direction.Length();
                if (length <= 0.001f) continue;
                direction /= length;
                LineDrawerDraw(length,points[i]+Vector3(0,2,0),direction,color);
            }
        }
    };
    draw(m_floorTriangles); draw(m_wallTriangles);
}

int MapCollision::GetWallGridX(float x) const
{
    return static_cast<int>(
        std::floor(
            (x - m_wallGridOriginX) / m_wallGridCellSize));
}

int MapCollision::GetWallGridZ(float z) const
{
    return static_cast<int>(
        std::floor(
            (z - m_wallGridOriginZ) / m_wallGridCellSize));
}

int MapCollision::GetWallGridIndex(int x, int z) const
{
    if (x < 0 || x >= m_wallGridWidth ||
        z < 0 || z >= m_wallGridHeight)
    {
        return -1;
    }

    return z * m_wallGridWidth + x;
}

void MapCollision::AddWallTriangleToGrid(
    int triangleIndex,
    const Triangle& tri)
{
    float minX = std::min({
        tri.v0.x,
        tri.v1.x,
        tri.v2.x
        });

    float maxX = std::max({
        tri.v0.x,
        tri.v1.x,
        tri.v2.x
        });

    float minZ = std::min({
        tri.v0.z,
        tri.v1.z,
        tri.v2.z
        });

    float maxZ = std::max({
        tri.v0.z,
        tri.v1.z,
        tri.v2.z
        });


    int minGridX = GetWallGridX(minX);
    int maxGridX = GetWallGridX(maxX);

    int minGridZ = GetWallGridZ(minZ);
    int maxGridZ = GetWallGridZ(maxZ);


    for (int z = minGridZ; z <= maxGridZ; z++)
    {
        for (int x = minGridX; x <= maxGridX; x++)
        {
            int index = GetWallGridIndex(x, z);

            if (index < 0)
            {
                continue;
            }

            m_wallGrid[index].triangleIndices.push_back(triangleIndex);
        }
    }
}

bool MapCollision::Build(CStaticMesh* mesh, const Matrix4x4& world, bool includePerimeterWalls)
{
    ++m_revision;
    m_floorGrid.clear();
    m_floorGridWidth=m_floorGridHeight=0;
    m_floorTriangles.clear();
    m_wallTriangles.clear();
    m_wallGrid.clear();
    m_wallGridWidth = 0;
    m_wallGridHeight = 0;

    if (!mesh)
    {
        return false;
    }

    const auto& vertices = mesh->GetVertices();
    const auto& indices = mesh->GetIndices();


    int debugCount = 0;


    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        Triangle tri;


        tri.v0 = Vector3::Transform(
            vertices[indices[i]].Position,
            world);

        tri.v1 = Vector3::Transform(
            vertices[indices[i + 1]].Position,
            world);

        tri.v2 = Vector3::Transform(
            vertices[indices[i + 2]].Position,
            world);



        Vector3 edge1 = tri.v1 - tri.v0;
        Vector3 edge2 = tri.v2 - tri.v0;


        tri.normal = edge1.Cross(edge2);
        tri.normal.Normalize();



        if (fabs(tri.normal.y) > 0.2f)
        {
            m_floorTriangles.push_back(tri);
        }
        else
        {
            m_wallTriangles.push_back(tri);
        }
    }

    BuildFloorGrid();
    // =========================
    // 壁Spatial Gridを作る
    // =========================

    /** @details （詳細）床だけの平面モデルでは外周から落ちないように境界壁を補う。明示的な壁があるモデルには重ねて生成しない。 */
    if (includePerimeterWalls && m_wallTriangles.empty() && !m_floorTriangles.empty())
    {
        float minX = FLT_MAX, maxX = -FLT_MAX;
        float minY = FLT_MAX, maxY = -FLT_MAX;
        float minZ = FLT_MAX, maxZ = -FLT_MAX;
        const auto expandBounds = [&](const Vector3& point)
        {
            minX = (std::min)(minX, point.x);
            maxX = (std::max)(maxX, point.x);
            minY = (std::min)(minY, point.y);
            maxY = (std::max)(maxY, point.y);
            minZ = (std::min)(minZ, point.z);
            maxZ = (std::max)(maxZ, point.z);
        };
        for (const auto& tri : m_floorTriangles)
        {
            expandBounds(tri.v0);
            expandBounds(tri.v1);
            expandBounds(tri.v2);
        }

        const float bottomY = minY - 100.0f;
        const float topY = maxY + 100.0f;
        const auto addTriangle = [&](const Vector3& a, const Vector3& b, const Vector3& c)
        {
            Triangle tri{};
            tri.v0 = a;
            tri.v1 = b;
            tri.v2 = c;
            tri.normal = (b - a).Cross(c - a);
            tri.normal.Normalize();
            m_wallTriangles.push_back(tri);
        };
        const auto addSide = [&](float x0, float z0, float x1, float z1)
        {
            const Vector3 a(x0, bottomY, z0);
            const Vector3 b(x1, bottomY, z1);
            const Vector3 c(x1, topY, z1);
            const Vector3 d(x0, topY, z0);
            addTriangle(a, b, c);
            addTriangle(a, c, d);
        };
        addSide(minX, minZ, maxX, minZ);
        addSide(maxX, minZ, maxX, maxZ);
        addSide(maxX, maxZ, minX, maxZ);
        addSide(minX, maxZ, minX, minZ);
    }
    if (m_wallTriangles.empty())
    {
        return true;
    }


    BuildWallGrid();
    return true;
}

void MapCollision::AppendWallTriangles(const std::vector<std::array<Vector3,3>>& triangles)
{
    if (triangles.empty()) return;
    for(const auto& p:triangles)
    {
        Vector3 normal=(p[1]-p[0]).Cross(p[2]-p[0]);
        if(normal.LengthSquared()<=1.e-8f) continue; // @brief （概要）面積0の面を除外し、法線の正規化を保護する。
        normal.Normalize();m_wallTriangles.push_back({p[0],p[1],p[2],normal});
    }
    ++m_revision;
    BuildWallGrid();
}

void MapCollision::BuildWallGrid()
{
    m_wallGrid.clear();m_wallGridWidth=m_wallGridHeight=0;
    if(m_wallTriangles.empty()) return;
    // 壁全体の範囲を取得
    float minX = FLT_MAX;
    float maxX = -FLT_MAX;

    float minZ = FLT_MAX;
    float maxZ = -FLT_MAX;

    for (const auto& tri : m_wallTriangles)
    {
        minX = std::min({
            minX,
            tri.v0.x,
            tri.v1.x,
            tri.v2.x
            });

        maxX = std::max({
            maxX,
            tri.v0.x,
            tri.v1.x,
            tri.v2.x
            });

        minZ = std::min({
            minZ,
            tri.v0.z,
            tri.v1.z,
            tri.v2.z
            });

        maxZ = std::max({
            maxZ,
            tri.v0.z,
            tri.v1.z,
            tri.v2.z
            });
    }

    m_wallGridOriginX =
        std::floor(minX / m_wallGridCellSize)
        * m_wallGridCellSize;

    m_wallGridOriginZ =
        std::floor(minZ / m_wallGridCellSize)
        * m_wallGridCellSize;

    m_wallGridWidth =
        static_cast<int>(
            std::ceil(
                (maxX - m_wallGridOriginX) /
                m_wallGridCellSize)) + 1;

    m_wallGridHeight =
        static_cast<int>(
            std::ceil(
                (maxZ - m_wallGridOriginZ) /
                m_wallGridCellSize)) + 1;

    m_wallGrid.resize(
        m_wallGridWidth *
        m_wallGridHeight);


    // =========================
    // TriangleをGridへ登録
    // =========================
    for (int i = 0; i < static_cast<int>(m_wallTriangles.size()); i++)
    {
        AddWallTriangleToGrid(i, m_wallTriangles[i]);
    }

}

float MapCollision::GetGroundHeight(const float& x, const float& z) const
{
    float height=0;
    GetGroundHeight(x,z,height);
    return height;
}

void MapCollision::BuildFloorGrid()
{
    if (m_floorTriangles.empty()) return;
    float minX=FLT_MAX,minZ=FLT_MAX,maxX=-FLT_MAX,maxZ=-FLT_MAX;
    for (const auto& tri : m_floorTriangles)
        for (const Vector3& p : {tri.v0,tri.v1,tri.v2})
        {
            minX=(std::min)(minX,p.x); maxX=(std::max)(maxX,p.x);
            minZ=(std::min)(minZ,p.z); maxZ=(std::max)(maxZ,p.z);
        }
    m_floorGridOriginX=std::floor(minX/m_floorGridCellSize)*m_floorGridCellSize;
    m_floorGridOriginZ=std::floor(minZ/m_floorGridCellSize)*m_floorGridCellSize;
    m_floorGridWidth=static_cast<int>(std::floor((maxX-m_floorGridOriginX)/m_floorGridCellSize))+1;
    m_floorGridHeight=static_cast<int>(std::floor((maxZ-m_floorGridOriginZ)/m_floorGridCellSize))+1;
    m_floorGrid.resize(static_cast<size_t>(m_floorGridWidth)*m_floorGridHeight);
    for (int i=0;i<static_cast<int>(m_floorTriangles.size());++i)
    {
        const auto& t=m_floorTriangles[i];
        const int left=static_cast<int>(std::floor(((std::min)({t.v0.x,t.v1.x,t.v2.x})-m_floorGridOriginX)/m_floorGridCellSize));
        const int right=static_cast<int>(std::floor(((std::max)({t.v0.x,t.v1.x,t.v2.x})-m_floorGridOriginX)/m_floorGridCellSize));
        const int nearZ=static_cast<int>(std::floor(((std::min)({t.v0.z,t.v1.z,t.v2.z})-m_floorGridOriginZ)/m_floorGridCellSize));
        const int farZ=static_cast<int>(std::floor(((std::max)({t.v0.z,t.v1.z,t.v2.z})-m_floorGridOriginZ)/m_floorGridCellSize));
        for (int z=nearZ;z<=farZ;++z)
            for (int x=left;x<=right;++x)
                m_floorGrid[z*m_floorGridWidth+x].triangleIndices.push_back(i);
    }
}

bool MapCollision::RayTriangle(const Vector3& rayOrigin, const Vector3& rayDir, const Triangle& tri, float& t) const
{
    /** @details （詳細）0.000001はこの交差計算で平行・退化を区別する許容値。後段の式で比較する量に依存するため、単純な位置距離の許容差として共有しない。 */
    const float EPSILON = 0.000001f;

    Vector3 edge1 = tri.v1 - tri.v0;
    Vector3 edge2 = tri.v2 - tri.v0;

    Vector3 h = rayDir.Cross(edge2);
    float a = edge1.Dot(h);

    if (fabs(a) < EPSILON)
        return false;

    float f = 1.0f / a;

    Vector3 s = rayOrigin - tri.v0;

    float u = f * s.Dot(h);

    if (u < 0 || u > 1)
        return false;

    Vector3 q = s.Cross(edge1);

    float v = f * rayDir.Dot(q);

    if (v < 0 || u + v > 1)
        return false;

    t = f * edge2.Dot(q);

    return t > EPSILON;
}

Vector3 MapCollision::ResolveWallCollision(const Vector3& position, float radius) const
{
    Vector3 result = position;


    int centerX =
        GetWallGridX(result.x);

    int centerZ =
        GetWallGridZ(result.z);


    int cellRange = static_cast<int>(std::ceil(radius / m_wallGridCellSize)) + 1;

    for (int z = centerZ - cellRange; z <= centerZ + cellRange; z++)
    {
        for (int x = centerX - cellRange; x <= centerX + cellRange; x++)
        {
            int gridIndex = GetWallGridIndex(x, z);

            if (gridIndex < 0)
            {
                continue;
            }

            const auto& cell = m_wallGrid[gridIndex];

            for (int triangleIndex : cell.triangleIndices)
            {
                const auto& tri = m_wallTriangles[triangleIndex];

                Vector3 nearest;

                ClosestPointTriangle(
                    result,
                    tri.v0,
                    tri.v1,
                    tri.v2,
                    nearest);

                Vector3 diff = result - nearest;

                float len = diff.Length();

                if (len < radius)
                {
                    if (len > 0.0001f)
                    {
                        diff.Normalize();

                        result += diff * (radius - len);
                    }
                }
            }
        }
    }


    return result;
}

void MapCollision::ClosestPointTriangle(const Vector3& point, const Vector3& a, const Vector3& b, const Vector3& c, Vector3& closest) const
{
    Vector3 ab = b - a;
    Vector3 ac = c - a;
    Vector3 ap = point - a;

    float d1 = ab.Dot(ap);
    float d2 = ac.Dot(ap);

    // 頂点A
    if (d1 <= 0.0f && d2 <= 0.0f)
    {
        closest = a;
        return;
    }

    Vector3 bp = point - b;
    float d3 = ab.Dot(bp);
    float d4 = ac.Dot(bp);

    // 頂点B
    if (d3 >= 0.0f && d4 <= d3)
    {
        closest = b;
        return;
    }

    float vc = d1 * d4 - d3 * d2;

    // 辺AB
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
    {
        float v = d1 / (d1 - d3);
        closest = a + ab * v;
        return;
    }

    Vector3 cp = point - c;
    float d5 = ab.Dot(cp);
    float d6 = ac.Dot(cp);

    // 頂点C
    if (d6 >= 0.0f && d5 <= d6)
    {
        closest = c;
        return;
    }

    float vb = d5 * d2 - d1 * d6;

    // 辺AC
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
    {
        float w = d2 / (d2 - d6);
        closest = a + ac * w;
        return;
    }

    float va = d3 * d6 - d5 * d4;

    // 辺BC
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
    {
        Vector3 bc = c - b;
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        closest = b + bc * w;
        return;
    }

    // 面内部
    float denom = 1.0f / (va + vb + vc);
    float v = vb * denom;
    float w = vc * denom;

    closest = a + ab * v + ac * w;
}

bool MapCollision::IsInsideWallVolume(const Vector3& position) const
{
    struct Crossing { float distance; int direction; };
    std::vector<Crossing> crossings;
    const Vector3 up(0,1,0);
    const auto examine=[&](const Triangle& tri)
    {
        /** @details （詳細）0.000001は法線Y成分がほぼ0の面を除く無次元の閾値。上向きの内部判定レイとほぼ平行な面を交差対象から外す。 */
        if (std::abs(tri.normal.y)<0.000001f ||
            position.x<(std::min)({tri.v0.x,tri.v1.x,tri.v2.x}) ||
            position.x>(std::max)({tri.v0.x,tri.v1.x,tri.v2.x}) ||
            position.z<(std::min)({tri.v0.z,tri.v1.z,tri.v2.z}) ||
            position.z>(std::max)({tri.v0.z,tri.v1.z,tri.v2.z})) return;
        float distance;
        if (RayTriangle(position,up,tri,distance))
            crossings.push_back({distance,tri.normal.y>0 ? 1 : -1});
    };
    /** @details （詳細）壁モデルの天面・底面はBuildで床側の配列に分類されるため、両方の配列が必要。
     * 傾いた側面は、そのXZ位置を含む空間グリッドのセルだけを確認する。 */
    for (const auto& tri : m_floorTriangles) examine(tri);
    const int index=GetWallGridIndex(GetWallGridX(position.x),GetWallGridZ(position.z));
    if (index>=0)
        for (int triangleIndex : m_wallGrid[index].triangleIndices) examine(m_wallTriangles[triangleIndex]);
    std::sort(crossings.begin(),crossings.end(),[](const Crossing& a,const Crossing& b)
        { return a.distance<b.distance; });
    int winding=0;
    for (size_t i=0;i<crossings.size();)
    {
        const float distance=crossings[i].distance;
        int direction=0;
        /** @details （詳細）三角形の共有辺に当たっても、同じ面への命中を二重に数えない。
         * 向き付きで数えることで、同じ向きの閉じた壁が重なっても内部を空洞扱いしない。 */
        /** @details （詳細）0.001ワールド単位以内のレイ距離を同じ交差としてまとめる。大きくすると薄い別面まで統合し得るため、法線成分の誤差閾値とは別に扱う。 */
        while (i<crossings.size() && std::abs(crossings[i].distance-distance)<0.001f)
            direction+=crossings[i++].direction;
        winding+=(direction>0 ? 1 : (direction<0 ? -1 : 0));
    }
    return winding!=0;
}

bool MapCollision::RayCastGround(const Vector3& rayOrigin, const Vector3& rayDir, Vector3& hitPos) const
{
    float nearest = FLT_MAX;
    bool hit = false;

    for (const auto& tri : m_floorTriangles)
    {
        float t;

        if (RayTriangle(rayOrigin, rayDir, tri, t))
        {
            if (t < nearest)
            {
                nearest = t;
                hit = true;
            }
        }
    }

    if (!hit)
    {
        return false;
    }

 
    hitPos = rayOrigin + rayDir * nearest;
 
    return true;
}

void MapCollision::CollectNearbyWallTriangles(const Vector3& center,float radius,std::vector<int>& indices,
    Vector2* coveredMinimum,Vector2* coveredMaximum) const
{
    indices.clear();
    /** @details （詳細）セル境界の丸めで候補を落とさないよう、検索範囲だけを少し広げる。実際の接触判定の半径は変えない。 */
    /** @details （詳細）0.001は候補検索の範囲に足すワールド距離。球がセル境界に接している場合の候補取りこぼしを抑える。 */
    const float extent=radius+0.001f;
    const float left=center.x-extent,right=center.x+extent;
    const float nearZ=center.z-extent,farZ=center.z+extent;
    /** @details （詳細）今回集めるセルの全範囲を記録する。セル内で少し押されても、同じ候補を再利用できる。 */
    if (coveredMinimum) *coveredMinimum=Vector2(
        m_wallGridOriginX+std::floor((left-m_wallGridOriginX)/m_wallGridCellSize)*m_wallGridCellSize,
        m_wallGridOriginZ+std::floor((nearZ-m_wallGridOriginZ)/m_wallGridCellSize)*m_wallGridCellSize);
    if (coveredMaximum) *coveredMaximum=Vector2(
        m_wallGridOriginX+(std::floor((right-m_wallGridOriginX)/m_wallGridCellSize)+1)*m_wallGridCellSize,
        m_wallGridOriginZ+(std::floor((farZ-m_wallGridOriginZ)/m_wallGridCellSize)+1)*m_wallGridCellSize);
    if (m_wallGrid.empty()) return;
    if (right<m_wallGridOriginX || farZ<m_wallGridOriginZ ||
        left>=m_wallGridOriginX+m_wallGridWidth*m_wallGridCellSize ||
        nearZ>=m_wallGridOriginZ+m_wallGridHeight*m_wallGridCellSize) return;
    const int minX=(std::max)(0,GetWallGridX(left));
    const int maxX=(std::min)(m_wallGridWidth-1,GetWallGridX(right));
    const int minZ=(std::max)(0,GetWallGridZ(nearZ));
    const int maxZ=(std::min)(m_wallGridHeight-1,GetWallGridZ(farZ));
    for (int z=minZ;z<=maxZ;++z)
        for (int x=minX;x<=maxX;++x)
        {
            const auto& cell=m_wallGrid[z*m_wallGridWidth+x];
            indices.insert(indices.end(),cell.triangleIndices.begin(),cell.triangleIndices.end());
        }
    std::sort(indices.begin(),indices.end());
    indices.erase(std::unique(indices.begin(),indices.end()),indices.end());
}

void MapCollision::EnsureWallQuery(const Vector3& center,float radius,WallQuery& query,WallPushMetrics& metrics) const
{
    if (query.valid && query.revision==m_revision &&
        center.x-radius>=query.minimum.x && center.x+radius<=query.maximum.x &&
        center.z-radius>=query.minimum.y && center.z+radius<=query.maximum.y) return;
    const auto begin=std::chrono::steady_clock::now();
    CollectNearbyWallTriangles(center,radius,query.indices,&query.minimum,&query.maximum);
    query.valid=true; query.revision=m_revision;
    ++metrics.queries;
    metrics.candidateMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
}

void MapCollision::PrepareCapsuleWallQuery(const Vector3& foot,float radius,WallQuery& query,WallPushMetrics& metrics) const
{
    query.valid=false;
    EnsureWallQuery(foot,radius,query,metrics);
}

Vector3 MapCollision::ResolveSphereWithCandidates(const Vector3& center,float radius,WallQuery& query,WallPushMetrics& metrics) const
{
    if (radius<=0 || !std::isfinite(radius) || !std::isfinite(center.x) ||
        !std::isfinite(center.y) || !std::isfinite(center.z)) return center;
    ++metrics.spheres;
    Vector3 result=center;
    int nextTriangle=0;
    while (true)
    {
        EnsureWallQuery(result,radius,query,metrics);
        const auto begin=std::chrono::steady_clock::now();
        bool needsQuery=false;
        for (auto it=std::lower_bound(query.indices.begin(),query.indices.end(),nextTriangle);it!=query.indices.end();++it)
        {
            const int index=*it; nextTriangle=index+1;
            const auto& tri=m_wallTriangles[index];
            Vector3 closest;
            ++metrics.triangleTests;
            ClosestPointTriangle(result,tri.v0,tri.v1,tri.v2,closest);
            Vector3 diff=result-closest;
            const float distance=diff.Length();
            if (distance<radius && distance>0.0001f)
            {
                diff.Normalize(); result+=diff*(radius-distance);
                /** @details （詳細）全ての候補セルの内側なら再検索せず、そのまま次の三角形へ進む。
                 * 外へ出た場合だけ番号順の続きから再開し、従来の押し戻し順を保つ。 */
                if (result.x-radius<query.minimum.x || result.x+radius>query.maximum.x ||
                    result.z-radius<query.minimum.y || result.z+radius>query.maximum.y)
                { needsQuery=true; break; }
            }
        }
        metrics.contactMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        if (!needsQuery) break;
    }
    return result;
}

Vector3 MapCollision::ResolveSphere(const Vector3& center, float radius) const
{
    if (radius<=0 || !std::isfinite(radius) || !std::isfinite(center.x) ||
        !std::isfinite(center.y) || !std::isfinite(center.z)) return center;
    Vector3 result = center;
    std::vector<int> candidates;
    int nextTriangle=0;
    while (true)
    {
        CollectNearbyWallTriangles(result,radius,candidates);
        bool moved=false;
        /** @details （詳細）元の全三角形ループと同じ番号順で処理する。
         * 補正後の再検索でも、既に通過した番号は再判定しないため、同じ面を何度も押して挙動を変えない。 */
        for (auto it=std::lower_bound(candidates.begin(),candidates.end(),nextTriangle);it!=candidates.end();++it)
        {
            const int index=*it;
            nextTriangle=index+1;
            const auto& tri=m_wallTriangles[index];
            Vector3 closest;
            ClosestPointTriangle(result,tri.v0,tri.v1,tri.v2,closest);
            Vector3 diff=result-closest;
            const float dist=diff.Length();
            if (dist<radius && dist>0.0001f)
            {
                diff.Normalize();
                result+=diff*(radius-dist);
                moved=true;
                /** @details （詳細）角などで押されて検索範囲が変わったら、移動先の周囲を取り直す。
                 * 最初の位置の候補だけでは、新しく近づいた壁を見落とす可能性がある。 */
                break;
            }
        }
        if (!moved) break;
    }
    return result;
}

bool MapCollision::GetGroundHeight(float x, float z, float& y) const
{
    if (!std::isfinite(x) || !std::isfinite(z)) return false;
    const int cellX=static_cast<int>(std::floor((x-m_floorGridOriginX)/m_floorGridCellSize));
    const int cellZ=static_cast<int>(std::floor((z-m_floorGridOriginZ)/m_floorGridCellSize));
    if (cellX<0 || cellZ<0 || cellX>=m_floorGridWidth || cellZ>=m_floorGridHeight) return false;
    Vector3 origin(x, 10000, z);

    Vector3 dir(0, -1, 0);

    float nearest = FLT_MAX;

    bool hit = false;

    /** @details （詳細）XZセルは候補を絞るためだけに使う。セル内の三角形へ下向きレイを当て、
     *           始点Y=10000から最初に当たる床を選ぶ。セルがあっても床が存在するとは限らない。 */
    for (int index : m_floorGrid[cellZ*m_floorGridWidth+cellX].triangleIndices)
    {
        const auto& tri=m_floorTriangles[index];
        float t;

        if (RayTriangle(origin, dir, tri, t))
        {
            if (t < nearest)
            {
                nearest = t;
                hit = true;
            }
        }
    }

    if (hit)
    {
        y = origin.y - nearest;
        return true;
    }

    return false;
}

bool MapCollision::IsBlocked(
    const Vector3& position,
    float radius) const
{
    int centerX = GetWallGridX(position.x);
    int centerZ = GetWallGridZ(position.z);


    // 半径を考慮して、何セル分検索するか
    int cellRange = static_cast<int>(std::ceil(radius / m_wallGridCellSize)) + 1;

    for (int z = centerZ - cellRange; z <= centerZ + cellRange; z++)
    {
        for (int x = centerX - cellRange; x <= centerX + cellRange; x++)
        {
            int gridIndex = GetWallGridIndex(x, z);

            if (gridIndex < 0)
            {
                continue;
            }

            const auto& cell = m_wallGrid[gridIndex];

            for (int triangleIndex : cell.triangleIndices)
            {
                const auto& tri =
                    m_wallTriangles[triangleIndex];


                Vector3 closest;

                ClosestPointTriangle(
                    position,
                    tri.v0,
                    tri.v1,
                    tri.v2,
                    closest);


                Vector3 diff =
                    position - closest;


                float dist =
                    diff.Length();


                if (dist < radius)
                {
                    return true;
                }
            }
        }
    }


    return false;
}

bool MapCollision::IsLineWalkable(
    const Vector3& start,
    const Vector3& end,
    float playerradius) const
{
    Vector3 direction = end - start;

    float distance = direction.Length();

    if (distance < 0.001f)
    {
        return true;
    }

    const float step = 5.0f;

    int count = static_cast<int>(std::ceil(distance / step));

    for (int i = 0; i <= count; i++)
    {
        float t = static_cast<float>(i) / count;

        Vector3 pos = start + (end - start) * t;

        if (IsBlocked(pos, playerradius))
        {
            return false;
        }
    }

    return true;
}
#include <bit>

uint64_t MapCollision::GetContentFingerprint() const
{
    uint64_t hash=14695981039346656037ull;
    const auto word=[&](uint32_t value) { for(int i=0;i<4;++i) {hash^=(value>>(i*8))&255;hash*=1099511628211ull;} };
    /** @details （詳細）構造体のパディングは保存せず、頂点の各成分を決まった順に集計する。 */
    for(const auto* triangles:{&m_floorTriangles,&m_wallTriangles})
    {
        word(static_cast<uint32_t>(triangles->size()));
        for(const auto& t:*triangles) for(const auto& p:{t.v0,t.v1,t.v2})
        {word(std::bit_cast<uint32_t>(p.x));word(std::bit_cast<uint32_t>(p.y));word(std::bit_cast<uint32_t>(p.z));}
    }
    return hash;
}
