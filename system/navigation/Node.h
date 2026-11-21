#pragma once
#include "../core/CommonTypes.h"

// A*経路探索用のグリッドの１マス
struct Node
{
    int x = 0;
    int z = 0;

    Vector3 worldPos;

    bool walkable = true;

    // A*経路探索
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