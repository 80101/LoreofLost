/** @file
 * @brief （概要）対戦の経路探索・短縮と移動先決定。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../../scene/BattleScene.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>

/** @brief （概要）現在位置から移動先まで探索し、短縮した経路をプレイヤーへ渡す。 */
void BattleScene::MovePlayerWithPath(const Vector3& goal)
{
	m_smoothPath.clear();
	auto clearCurrentPath = [this]()
	{
		m_player->StopDestination(m_player->getPos());
		m_player->SetPath({});
	};

	m_startNode =
		m_navigationGrid.GetNodeFromWorld(
			m_player->getPos());

	m_goalNode =
		m_navigationGrid.GetNodeFromWorld(goal);

	if (!m_startNode || !m_goalNode)
	{
		clearCurrentPath();
		return;
	}

	if (!m_startNode->walkable)
	{
		// 開始ノードが歩行不能なら近くの歩行可能ノードを使う
		m_startNode = m_navigationGrid.FindAdjacentWalkableNode(m_startNode);
	}

	if (!m_playerAstar.FindPath(
		m_navigationGrid,
		m_startNode,
		m_goalNode))
	{
		clearCurrentPath();
		return;
	}

	std::vector<Vector3> path;

	for (auto node : m_playerAstar.GetPath())
	{
		path.push_back(node->worldPos);
	}

	std::reverse(path.begin(), path.end());

	// 経路をスムーズ化
	path = SmoothPath(path, m_player->GetWorldBoundingSphere().radius);

	// スムーズ化後の経路を保存
	m_smoothPath = path;

	m_player->SetPath(path);
}

/** @brief （概要）従来の通行可否判定に従って探索経路を短縮する。 */
std::vector<Vector3> BattleScene::SmoothPath(const std::vector<Vector3>& path, const float& radius)
{
	if (path.size() <= 2)
	{
		return path;
	}

	std::vector<Vector3> smoothPath;

	int current = 0;

	smoothPath.push_back(path[current]);

	while (current < static_cast<int>(path.size()) - 1)
	{
		int farthest = current + 1;

		// 現在地点から、できるだけ遠くの地点へ
		// 直接移動できるか調べる
		for (int i = current + 1;
			i < static_cast<int>(path.size());
			i++)
		{
			if (m_navigationGrid.IsLineWalkable(
				path[current],
				path[i],
				radius))
			{
				farthest = i;
			}
			else
			{
				// これより先は調べない
				break;
			}
		}

		smoothPath.push_back(path[farthest]);

		current = farthest;
	}

	return smoothPath;
}

/** @brief （概要）敵の状態と移動先に対応した経路を更新する。 */
void BattleScene::MoveEnemyWithPath(enemy* e)
{
	Node* start = m_navigationGrid.GetNodeFromWorld(e->getPos());

	// 行動選択が決めた目的地を、経路探索が実際に歩ける経路へ変換する。
	Vector3 goalPos = m_player->getPos();

	if (auto* boss = dynamic_cast<BossEnemy*>(e))
	{
		if (e->GetState() != EnemyState::Return)
		{
			goalPos = boss->GetSpacingMovementGoal();
		}
	}

	// 帰還中は持ち場へ向かう
	if (e->GetState() == EnemyState::Return)
	{
		goalPos = e->GetHomePosition();
	}

	Node* goal = m_navigationGrid.GetNodeFromWorld(goalPos);

	// 目的地が歩行不可なら近傍の歩行可能ノードを取得
	goal = m_navigationGrid.FindAdjacentWalkableNode(goal);

	if (!goal)
	{
		// それでも歩行不可能ならノードを直接入れる
		goal = m_navigationGrid.GetNodeFromWorld(goalPos);
		goal = m_navigationGrid.FindAdjacentWalkableNode(goal);
	}

	if (!start || !goal)
	{
		return;
	}

	// 最大経路探索範囲
	float searchRange = 300.0f;
	if (dynamic_cast<BossEnemy*>(e)) searchRange = 2500.0f;

	if (e->GetState() == EnemyState::Return)
	{
		searchRange = 1000.0f;
	}

	if (!m_enemyAster.FindPathEnemy(
		m_navigationGrid,
		start,
		goal,
		searchRange))
	{
		return;
	}

	std::vector<Vector3> path;

	for (auto node : m_enemyAster.GetPath())
	{
		path.push_back(node->worldPos);
	}

	std::reverse(path.begin(), path.end());

	path = SmoothPath(path, e->GetWorldBoundingSphere().radius);


	e->SetPath(path);
}

/** @brief （概要）クリック位置の周辺から従来の規則で歩行可能な移動先を決める。 */
Vector3 BattleScene::ResolveMoveGoal(const Vector3& clickPos)
{
	if (m_navigationGrid.IsWalkable(clickPos))
	{
		return clickPos;
	}

	Node* node =
		m_navigationGrid.GetNodeFromWorld(clickPos);

	Node* nearNode =
		m_navigationGrid.FindAdjacentWalkableNode(node);

	if (nearNode)
	{
		return nearNode->worldPos;
	}

	return m_navigationGrid.FindReachablePoint(
		m_player->getPos(),
		clickPos);
}

