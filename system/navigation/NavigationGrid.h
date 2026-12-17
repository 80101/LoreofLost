/** @file
 * @brief （概要）床・壁・障害物から作る歩行グリッドと、その接続・可視化。
 */
#pragma once

#include <vector>
#include <cstdint>
#include "../rendering/C3DShape.h"
#include "Node.h"

class MapCollision;

// A*経路探索用グリッド
class NavigationGrid
{
public:
    /** @brief （概要）検証済み固定地形キャッシュからグリッドを復元し、床・壁の全件再検査を省略する。
     * @return （戻り値）寸法と全要素が正常ならtrue。不正時は現在のグリッドを変更しない。
     * @details （詳細）建造物の障害物は復元後に別途登録する。 */
    bool RestoreStatic(MapCollision& wall,float minX,float maxX,float minZ,float maxZ,float cell,
        const std::vector<float>& heights,const std::vector<bool>& walkable);
    /** @brief （概要）グリッド再構築や建造物の追加・破壊で更新される番号。経路キャッシュの更新に使う。 */
    uint64_t GetRevision() const { return m_revision; }

    /** @brief （概要）床と壁から歩行グリッドを生成する。
     * @param fillWallInteriors （引数）trueなら閉じた壁の内部も塞ぎ、孤立した歩行不可マスの自動復元を行わない。
     * @details （詳細）探索フィールドと壁を追加する対戦ステージはtrueを指定する。省略時のfalseは既存の呼び出しとの互換用。 */
    void Build(
        MapCollision& floor,
        MapCollision& wall,
        float minX,
        float maxX,
        float minZ,
        float maxZ,
        float cellSize,
        float playerradius,
        bool fillWallInteriors = false);

    void Draw();

    /** @brief （概要）セルの整数添字からノードへの非所有参照を取得する。
     * @param x （引数）横方向のセル添字。ワールド距離ではない。
     * @param z （引数）奥行き方向のセル添字。ワールド距離ではない。
     * @return （戻り値）範囲内のノード。範囲外ならnullptr。グリッド再構築後は保持した参照を使わない。 */
    Node* GetNode(int x, int z);

    /** @brief （概要）指定した円を囲むグリッドの添字範囲を取得する。
     * @return （戻り値）範囲がグリッドと重なる場合はtrue。終端の添字も範囲に含む。 */
    bool GetBoundsInRadius(const Vector3& center, float radius,
        int& minX, int& maxX, int& minZ, int& maxZ) const;

    int GetWidth() const
    {
        return m_width;
    }

    /** @brief （概要）実座標の移動先をセル内へ補正するためのセル幅をワールド単位で返す。 */
    float GetCellSize() const { return m_cellSize; }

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

    /** @brief （概要）クリック方向へ直進し、最初の障害物の手前までの安全な区間を返す。
     * @param start （引数）プレイヤーの現在位置。
     * @param goal （引数）クリック位置。判定はXZ平面で行う。
     * @param radius （引数）壁との接触に使う身体の半径。
     * @return （戻り値）開始地点から停止地点までの確認済みの点列。進めなければ空。
     * @details （詳細）斜めの角抜けとグリッド外への移動を禁止する。既存のA*探索には影響しない。 */
    std::vector<Vector3> TraceWalkableLine(const Vector3& start, const Vector3& goal, float radius);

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

    /** @brief （概要）登録済みの歩行可能セルを緑、歩行不可セルを赤で描画する。
     * @param center （引数）周辺表示の中心となるワールド座標。
     * @param drawRadius （引数）周辺表示のXZ半径。単位はワールド単位。
     * @param nearbyOnly （引数）trueは半径内のみ、falseは全セルを対象にする。
     * @param showWalkable （引数）歩行可能セルを描画するか。
     * @param showBlocked （引数）歩行不可セルを描画するか。
     * @details （詳細）表示はnode.walkableの記録値。経路探索・床・身体の追加判定や歩行可否の変更は行わない。 */
    void DrawWalkability(const Vector3& center, float drawRadius, bool nearbyOnly, bool showWalkable, bool showBlocked);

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
    uint64_t m_revision=0; ///< @brief （概要）歩行可否が変更された回数。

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
