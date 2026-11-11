#include	"meshmanager.h"
#include	"SceneClassFactory.h"
#include    "MapCollision.h"
#include    "CStaticMesh.h"
#include    "LineDrawer.h"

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

    // =========================
    // 壁Spatial Gridを作る
    // =========================

    // A plane has no vertical triangles. Use its outside edges as invisible walls.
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

    return true;
}

float MapCollision::GetGroundHeight(const float& x, const float& z) const
{
    Vector3 origin(x, 10000, z);

    Vector3 dir(0, -1, 0);

    float nearest = FLT_MAX;

    bool hit = false;

    for (const auto& tri : m_floorTriangles)
    {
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
        return origin.y - nearest;
    }

    return 0.0f;
}

bool MapCollision::RayTriangle(const Vector3& rayOrigin, const Vector3& rayDir, const Triangle& tri, float& t) const
{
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

Vector3 MapCollision::ResolveSphere(const Vector3& center, float radius) const
{
    Vector3 result = center;

    for (const auto& tri : m_wallTriangles)
    {
        Vector3 closest;

        ClosestPointTriangle(
            result,
            tri.v0,
            tri.v1,
            tri.v2,
            closest);

        Vector3 diff = result - closest;

        float dist = diff.Length();

        if (dist < radius)
        {
            if (dist > 0.0001f)
            {
                diff.Normalize();
                result += diff * (radius - dist);
            }
        }
    }

    return result;
}

bool MapCollision::GetGroundHeight(float x, float z, float& y) const
{
    Vector3 origin(x, 10000, z);

    Vector3 dir(0, -1, 0);

    float nearest = FLT_MAX;

    bool hit = false;

    for (const auto& tri : m_floorTriangles)
    {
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
