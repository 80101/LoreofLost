/** @file
 * @brief （概要）グリッド上の同期A*探索と、探索結果・開閉リストの保持。
 */
#include "AStar.h"
#include "NavigationGrid.h"
#include "Node.h"

bool AStar::FindPath(
    NavigationGrid& grid,
    Node* start,
    Node* goal)
{
    // 前回の探索結果を消す
    m_openList.clear();
    m_closedList.clear();
    m_path.clear();

    // スタート・ゴールが無い
    if (start == nullptr || goal == nullptr)
    {
        return false;
    }

    // 歩けない場所
    if (!start->walkable || !goal->walkable)
    {
        return false;
    }

    // 全ノードの初期化
    grid.ResetNodes();

    start->gCost = 0.0f;
    start->hCost = GetDistance(start, goal);
    start->fCost = start->hCost;

    start->open = true;

    m_openList.push_back(start);



    while (!m_openList.empty())
    {
        int bestIndex = 0;

        for (int i = 1; i < (int)m_openList.size(); i++)
        {
            if (m_openList[i]->fCost < m_openList[bestIndex]->fCost)
            {
                bestIndex = i;
            }
        }

        Node* current = m_openList[bestIndex];

        m_openList.erase(m_openList.begin() + bestIndex);


        current->open = false;
        current->closed = true;

        m_closedList.push_back(current);


        // ゴールに到達したら終了
        if (current == goal)
        {
            Node* node = goal;

            while (node != nullptr)
            {
                m_path.push_back(node);
                node = node->parent;
            }

            return true;
        }


        std::vector<Node*> neighbors;
        grid.GetNeighbors(current, neighbors);

        for (auto n : neighbors)
        {
            // 歩けない場所は無視
            if (!n->walkable)
            {
                continue;
            }

            // すでにClosedなら無視
            if (n->closed)
            {
                continue;
            }


            float newG = current->gCost + GetDistance(current, n);

            if (!n->open)
            {
                n->parent = current;

                n->gCost = newG;
                n->hCost = GetDistance(n, goal);
                n->fCost = n->gCost + n->hCost;

                n->open = true;
                m_openList.push_back(n);
            }
            else if (newG < n->gCost)
            {
                // より短い経路が見つかった
                n->parent = current;

                n->gCost = newG;
                n->fCost = n->gCost + n->hCost;
            }
        }
    }

    return false;
}

float AStar::GetDistance(Node* a, Node* b)
{
    float dx = a->worldPos.x - b->worldPos.x;
    float dz = a->worldPos.z - b->worldPos.z;

    return sqrtf(dx * dx + dz * dz);
}

bool AStar::FindPathEnemy(NavigationGrid& grid, Node* start, Node* goal, float searchRange)
{
    // 前回の探索結果を消す
    m_openList.clear();
    m_closedList.clear();
    m_path.clear();

    // スタート・ゴールが無い
    if (start == nullptr || goal == nullptr)
    {
        return false;
    }

    // 歩けない場所
    if (!start->walkable || !goal->walkable)
    {
        return false;
    }

    // 全ノードの初期化
    grid.ResetNodes();

    start->gCost = 0.0f;
    start->hCost = GetDistance(start, goal);
    start->fCost = start->hCost;

    start->open = true;

    m_openList.push_back(start);



    while (!m_openList.empty())
    {
        int bestIndex = 0;

        for (int i = 1; i < (int)m_openList.size(); i++)
        {
            if (m_openList[i]->fCost < m_openList[bestIndex]->fCost)
            {
                bestIndex = i;
            }
        }

        Node* current = m_openList[bestIndex];

        m_openList.erase(m_openList.begin() + bestIndex);


        current->open = false;
        current->closed = true;

        m_closedList.push_back(current);


        // ゴールに到達したら終了
        if (current == goal)
        {
            Node* node = goal;

            while (node != nullptr)
            {
                m_path.push_back(node);
                node = node->parent;
            }

            return true;
        }


        std::vector<Node*> neighbors;
        grid.GetNeighbors(current, neighbors);

        for (auto n : neighbors)
        {
            // スタート地点から探索範囲外なら調べない
            float dist = (n->worldPos - start->worldPos).Length();

            if (dist > searchRange)
            {
                continue;
            }

            // 歩けない場所は無視
            if (!n->walkable)
            {
                continue;
            }

            // すでにClosedなら無視
            if (n->closed)
            {
                continue;
            }


            float newG = current->gCost + GetDistance(current, n);

            if (!n->open)
            {
                n->parent = current;

                n->gCost = newG;
                n->hCost = GetDistance(n, goal);
                n->fCost = n->gCost + n->hCost;

                n->open = true;
                m_openList.push_back(n);
            }
            else if (newG < n->gCost)
            {
                // より短い経路が見つかった
                n->parent = current;

                n->gCost = newG;
                n->fCost = n->gCost + n->hCost;
            }
        }
    }

    return false;
}
