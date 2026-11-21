/** @file
 * @brief （概要）探索グリッドの座標・通行可否と探索中のコスト・親ノード。
 */
#pragma once
#include "../core/CommonTypes.h"

// A*経路探索用のグリッドの１マス
struct Node
{
    int x = 0;
    int z = 0;

    Vector3 worldPos;

    bool walkable = true;

    /** @details （詳細）x・zはグリッド添字、worldPosはワールド座標。
     *           以下のコスト・親・開閉状態は探索の作業領域。同じノード群へ複数の同期探索を同時に書き込まない。 */
    float gCost = 0.0f;
    float hCost = 0.0f;
    float fCost = 0.0f;

    Node* parent = nullptr;

    bool open = false;
    bool closed = false;

    float dangerCost = 0.0f;

    float GetFCost() const
    {
        return gCost + hCost + dangerCost;
    }
};