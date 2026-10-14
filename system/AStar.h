#pragma once

#include <vector>

class NavigationGrid;
struct Node;

class AStar
{
public:

    // Œo˜H’Tõ
    bool FindPath(
        NavigationGrid& grid,
        Node* start,
        Node* goal);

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

    // ƒS[ƒ‹‚Ü‚Å‚Ì‹——£ŒvZ
    float GetDistance(Node* a, Node* b);

    // “G‚©‚çƒvƒŒƒCƒ„[‚Ö‚ÌŒo˜H’Tõ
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