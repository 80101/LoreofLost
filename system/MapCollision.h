#pragma once
#include <vector>
#include "commontypes.h"

class CStaticMesh;

class MapCollision
{
private:

    struct Triangle
    {
        Vector3 v0;
        Vector3 v1;
        Vector3 v2;

        Vector3 normal;
    };

    // 壁のTriangleを入れるSpatial Gridの1セル
    struct WallGridCell
    {
        std::vector<int> triangleIndices;
    };

    std::vector<Triangle> m_floorTriangles;
    std::vector<Triangle> m_wallTriangles;

    // =========================
    // 壁Spatial Grid
    // =========================

    std::vector<WallGridCell> m_wallGrid;

    int m_wallGridWidth = 0;
    int m_wallGridHeight = 0;

    float m_wallGridCellSize = 50.0f;

    float m_wallGridOriginX = 0.0f;
    float m_wallGridOriginZ = 0.0f;


    // ワールド座標 → Spatial GridのX座標
    int GetWallGridX(float x) const;

    // ワールド座標 → Spatial GridのZ座標
    int GetWallGridZ(float z) const;

    // Grid座標 → 配列番号
    int GetWallGridIndex(int x, int z) const;

    // TriangleをSpatial Gridへ登録
    void AddWallTriangleToGrid(
        int triangleIndex,
        const Triangle& tri);


public:

    /** @brief （概要）実際の床・壁判定に登録された三角形の辺を描画する。 */
    void DrawDebug(const Vector3& center, float radius, const Color& color) const;

    bool Build(CStaticMesh* mesh, const Matrix4x4& world, bool includePerimeterWalls = false);

    float GetGroundHeight(const float& x, const float& z) const;

    bool RayTriangle(
        const Vector3& rayOrigin,
        const Vector3& rayDir,
        const Triangle& tri,
        float& t) const;

    Vector3 ResolveWallCollision(
        const Vector3& position,
        float radius) const;

    void ClosestPointTriangle(
        const Vector3& point,
        const Vector3& a,
        const Vector3& b,
        const Vector3& c,
        Vector3& closest) const;

    // 床コリジョンマップとのレイ当たり判定
    bool RayCastGround(
        const Vector3& rayOrigin,
        const Vector3& rayDir,
        Vector3& hitPos) const;

    // 球を壁から押し戻す
    Vector3 ResolveSphere(
        const Vector3& center,
        float radius) const;

    bool GetGroundHeight(
        float x,
        float z,
        float& y) const;

    bool IsBlocked(
        const Vector3& pos,
        float radius = 8.0f) const;

    // 経路探索用 壁にぶつかるか
    bool IsLineWalkable(
        const Vector3& start,
        const Vector3& end,
        float playerradius = 8.0f) const;

};
