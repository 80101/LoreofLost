/** @file
 * @brief （概要）グリッド上の同期A*探索と、探索結果・開閉リストの保持。
 */
#pragma once

#include <vector>

class NavigationGrid;
struct Node;

class AStar
{
public:

    /** @brief （概要）グリッドのノードを使い、完了まで同期的に経路を探索する。
     * @return （戻り値）ゴールへ到達できればtrue。失敗時の経路は空。
     * @details （詳細）前回の探索結果を消してから開始する。成功時の点列はゴールから開始点への逆順。
     *          フィールドの時間分割探索とは別の処理で、グリッドの探索用状態も書き換える。 */
    bool FindPath(
        NavigationGrid& grid,
        Node* start,
        Node* goal);

    /** @brief （概要）直前の探索の点列を参照する。
     * @details （詳細）点列内のNodeはグリッドが所有する。グリッドの再構築後に古いポインタを使用しない。 */
    const std::vector<Node*>& GetPath() const
    {
        return m_path;
    }

    const std::vector<Node*>& GetOpenList() const
    {
        return m_openList;
    }

    const std::vector<Node*>& GetClosedList() const
    {
        return m_closedList;
    }

    // ゴールまでの距離計算
    float GetDistance(Node* a, Node* b);

    /** @brief （概要）開始点からの範囲を制限できる同期A*。対象はプレイヤー以外の花・資源の地点も許可する。
     * @param grid （引数）ノードと通行情報を所有するグリッド。探索用状態を書き換える。
     * @param start （引数）開始ノードへの非所有参照。
     * @param goal （引数）目的ノードへの非所有参照。
     * @param searchRange （引数）開始点からのワールド距離の上限。探索ノード数や時間予算ではない。
     * @return （戻り値）到達できればtrue。成功経路はGetPathから逆順で取得する。 */
    bool FindPathEnemy(
        NavigationGrid& grid,
        Node* start,
        Node* goal,
        float searchRange = FLT_MAX);

private:

    std::vector<Node*> m_openList;

    std::vector<Node*> m_closedList;

    std::vector<Node*> m_path;
};