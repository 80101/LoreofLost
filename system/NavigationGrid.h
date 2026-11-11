#pragma once

#include <vector>
#include "C3DShape.h"
#include "Node.h"

class MapCollision;

// A*経路探索用グリッド
class NavigationGrid
{
public:

    // グリッドの生成
    void Build(
        MapCollision& floor,
        MapCollision& wall,
        float minX,
        float maxX,
        float minZ,
        float maxZ,
        float cellSize,
        float playerradius);

    void Draw();

    Node* GetNode(int x, int z);

    /** @brief （概要）指定した円を囲むグリッドの添字範囲を取得する。
     * @return （戻り値）範囲がグリッドと重なる場合はtrue。終端の添字も範囲に含む。 */
    bool GetBoundsInRadius(const Vector3& center, float radius,
        int& minX, int& maxX, int& minZ, int& maxZ) const;

    int GetWidth() const
    {
        return m_width;
    }

    int GetHeight() const
    {
        return m_height;
    }

    // 近傍取得
    void GetNeighbors(
        Node* node,
        std::vector<Node*>& out);

    // オープンリストの描画
    void DrawOpenList(const std::vector<Node*>& list);

    // クローズリストの描画
    void DrawClosedList(const std::vector<Node*>& list);

    // 経路の描画
    void DrawPath(const std::vector<Node*>& path);

    // 全ノードの初期化
    void ResetNodes();

    // ワールド座標からノード取得
    Node* GetNodeFromWorld(const Vector3& pos);

    // 歩けるか判定
    bool IsWalkable(const Vector3& pos);
    // 壁の手前で歩けるノードを探す
    Vector3 FindReachablePoint(
        const Vector3& start,
        const Vector3& goal);

    // 壁の近くの8近傍で歩ける場所があるならそこをゴールに指定
    Node* FindAdjacentWalkableNode(Node* node);

    // 障害物による通れない判定追加
    void AddObstacle(
        const Vector3& center,
        float radius);

    // 障害物が消えたことによる通れる判定の追加
    void RemoveObstacle(
        const Vector3& center,
        float radius);

    // Vector3版経路描画（敵用）
    void DrawPath(const std::vector<Vector3>& path, const int& j);

    // グリッドをプレイヤーの回りだけ描画
    void Draw(const Vector3& center, float drawRadius);

    // 2点間を直接歩けるか判定
    bool IsLineWalkable(
        const Vector3& start,
        const Vector3& end,
        float radius);

    // 半径まで含めて歩けるか判定
    bool IsWalkable(
        const Vector3& pos,
        float radius);


private:

    std::vector<Node> m_nodes;

    int m_width = 0;
    int m_height = 0;

    float m_cellSize = 50.0f;

    float m_originX = 0;
    float m_originZ = 0;

    Segment m_horizontal{ Vector3(),Vector3() };
    Segment m_vertical{ Vector3(),Vector3() };

    Box m_blockBox{ 18.0f,1.0f,18.0f };

    MapCollision* m_wall = nullptr;
};
