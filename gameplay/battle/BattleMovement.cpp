/** @file
 * @brief （概要）対戦の経路探索・短縮と移動先決定。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../../scene/BattleScene.h"
#include "BattleMoveGoal.h"
#include "BattleNavigationStore.h"
#include "../../system/platform/RuntimePaths.h"
#include <sstream>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
#include <bit>
#include <chrono>

/** @brief （概要）現在位置から移動先まで探索し、短縮した経路をプレイヤーへ渡す。 */
void BattleScene::MovePlayerWithPath(const Vector3& goal)
{
	const auto routeStart=std::chrono::steady_clock::now();
	const auto finishRoute=[&](void*){
		m_wallClickCache.lastRouteMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-routeStart).count();
		m_wallClickCache.peakRouteMs=(std::max)(m_wallClickCache.peakRouteMs,m_wallClickCache.lastRouteMs);
	};
	std::unique_ptr<void,decltype(finishRoute)> routeTimer(this,finishRoute);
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

	/** @details （詳細）探索ノードはセル中心なので、そのまま終点にするとクリック表示と停止地点がずれる。
	 *          最後の区間だけ実座標へ接続する。高さは床から求め、身体が壁に重なる地点は終点に採用しない。 */
	const float radius = m_player->GetWorldBoundingSphere().radius;
	Vector3 exactGoal = goal;
	float goalHeight = 0.0f;
	if (!path.empty() && std::isfinite(goal.x) && std::isfinite(goal.z) &&
		m_floorCollision.GetGroundHeight(goal.x, goal.z, goalHeight) && std::isfinite(goalHeight))
	{
		exactGoal.y = goalHeight;
		/** @brief （概要）終点へつなぐ短い区間の床・グリッド・身体の壁接触を確認する。
		 * @param from （引数）経由点または現在位置。XZを接続の始点に使う。
		 * @return （戻り値）区間全体が歩行可能ならtrue。
		 * @details （詳細）確認間隔はワールド単位で最大5。各点を実際の接地後と同じ球中心へ変換する。 */
		const auto canConnect = [&](const Vector3& from)
		{
			Vector3 offset = exactGoal - from;
			offset.y = 0.0f;
			const int samples = (std::max)(1, static_cast<int>(std::ceil(offset.Length() / 5.0f)));
			for (int i = 0; i <= samples; ++i)
			{
				Vector3 point = from + offset * (static_cast<float>(i) / samples);
				float height = 0.0f;
				if (!m_floorCollision.GetGroundHeight(point.x, point.z, height) || !std::isfinite(height)) return false;
				point.y = height + radius;
				if (!m_navigationGrid.IsWalkable(point, radius)) return false;
			}
			return true;
		};
		/** @details （詳細）SetPathは先頭の開始セルを飛ばす。残りが終点だけの場合も、実際の現在位置から確認する。 */
		const Vector3 from = path.size() > 2 ? path[path.size() - 2] : m_player->getPos();
		if (canConnect(from)) path.back() = exactGoal;
		else if (path.size() > 1 && canConnect(path.back())) path.push_back(exactGoal);
	}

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

bool BattleScene::WallClickSafePoint(BattleMoveGoal::Point p)
{
	auto& cache=m_wallClickCache;
	const uint64_t key=(static_cast<uint64_t>(std::bit_cast<uint32_t>(p.x))<<32)|std::bit_cast<uint32_t>(p.z);
	if(auto it=cache.points.find(key);it!=cache.points.end()){++cache.pointHits;return it->second;}
	++cache.pointChecks;
	float y=0;
	const bool safe=std::isfinite(p.x)&&std::isfinite(p.z)&&
		p.x>=m_mapMinX&&p.x<m_mapMaxX&&p.z>=m_mapMinZ&&p.z<m_mapMaxZ&&
		m_floorCollision.GetGroundHeight(p.x,p.z,y)&&std::isfinite(y)&&
		m_navigationGrid.IsWalkable(Vector3(p.x,y+cache.radius,p.z),cache.radius);
	/** @details （詳細）上限では新規登録だけを止める。クリック中の一括解放による負荷を発生させない。 */
	if(cache.points.size()<65536)cache.points.emplace(key,safe);
	return safe;
}

bool BattleScene::WallClickCanMove(BattleMoveGoal::Point a,BattleMoveGoal::Point b)
{
	if(!WallClickSafePoint(a)||!WallClickSafePoint(b))return false;
	const int samples=(std::max)(1,static_cast<int>(std::ceil(std::sqrt(BattleMoveGoal::DistanceSquared(a,b))/5.f)));
	for(int i=0;i<=samples;++i){const float t=static_cast<float>(i)/samples;
		if(!WallClickSafePoint({a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t}))return false;}
	return true;
}

void BattleScene::PrepareWallClickCache()
{
	if(!m_player||m_navigationGrid.GetWidth()<=0||m_navigationGrid.GetHeight()<=0)return;
	auto& cache=m_wallClickCache;
	const float radius=m_player->GetWorldBoundingSphere().radius;
	if(cache.Matches(m_navigationGrid.GetRevision(),m_floorCollision.GetRevision(),m_wallCollision.GetRevision(),radius))return;
	const auto begin=std::chrono::steady_clock::now();
	cache.ready=false;cache.points.clear();cache.points.reserve(8192);cache.radius=radius;
	std::vector<BattleMoveGoal::Point> positions;
	const int width=m_navigationGrid.GetWidth(),height=m_navigationGrid.GetHeight();
	positions.reserve(static_cast<size_t>(width)*height);
	/** @details （詳細）実行中の更新番号は別起動と比較できないため、永続識別には実座標・歩行フラグと
	 * 床・壁の三角形内容を使う。座標と半径は丸めずfloatのビット値を記録する。 */
	uint64_t gridHash=14695981039346656037ull;
	const auto hashWord=[&](uint32_t word){for(int i=0;i<4;++i){gridHash^=(word>>(8*i))&255;gridHash*=1099511628211ull;}};
	for(int z=0;z<height;++z)for(int x=0;x<width;++x){
		const auto* node=m_navigationGrid.GetNode(x,z);const Vector3 p=node->worldPos;
		positions.push_back({p.x,p.z});
		for(float value:{p.x,p.y,p.z})hashWord(std::bit_cast<uint32_t>(value));
		hashWord(node->walkable?1u:0u);
	}
	std::ostringstream signature;
	signature.imbue(std::locale::classic());
	signature<<"{\"rulesVersion\":"<<BattleNavigationStore::Version<<",\"floorHash\":\""<<m_floorCollision.GetContentFingerprint()
		<<"\",\"wallHash\":\""<<m_wallCollision.GetContentFingerprint()<<"\",\"gridHash\":\""<<gridHash
		<<"\",\"width\":"<<width<<",\"height\":"<<height<<",\"cellBits\":"<<std::bit_cast<uint32_t>(m_navigationGrid.GetCellSize())
		<<",\"radiusBits\":"<<std::bit_cast<uint32_t>(radius)<<",\"sampleStepBits\":"<<std::bit_cast<uint32_t>(5.f)<<",\"boundsBits\":[";
	bool first=true;for(float value:{m_mapMinX,m_mapMaxX,m_mapMinZ,m_mapMaxZ}){if(!first)signature<<',';first=false;signature<<std::bit_cast<uint32_t>(value);}signature<<"]}";
	cache.identityMs=BattleNavigationStore::Milliseconds(begin);
	const auto result=BattleNavigationStore::Acquire(signature.str(),positions,width,
		RuntimePaths::userData/"navigation",RuntimePaths::root/"assets/SaveDate/navigation",[&](){
			// @details （詳細）復元できなかった場合だけ従来と同じ床・身体・隣接判定を全件実行する。
			std::vector<bool> safe;safe.reserve(positions.size());
			for(auto point:positions)safe.push_back(WallClickSafePoint(point));
			std::vector<Node*> nodes;
			cache.Build(positions,safe,[&](int index,std::vector<int>& output){
				m_navigationGrid.GetNeighbors(m_navigationGrid.GetNode(index%width,index/width),nodes);
				output.clear();for(Node* n:nodes)output.push_back(n->z*width+n->x);
			},[&](auto a,auto b){return WallClickCanMove(a,b);});
			return cache.data;
		});
	if(!result.data)return;
	cache.Attach(result.data);
	cache.buildMs=result.buildMs;cache.ioMs=result.ioMs;
	switch(result.source){
	case BattleNavigationStore::Source::Memory:cache.source="メモリ共有";break;
	case BattleNavigationStore::Source::UserFile:cache.source="ユーザー保存ファイル";break;
	case BattleNavigationStore::Source::BundledFile:cache.source="同梱ファイル（assets）";break;
	default:cache.source=result.saved?"再生成・ユーザー保存完了":"再生成・保存失敗（メモリで継続）";break;
	}

	cache.grid=m_navigationGrid.GetRevision();cache.floor=m_floorCollision.GetRevision();cache.wall=m_wallCollision.GetRevision();
	cache.ready=true;
	cache.acquireMs=BattleNavigationStore::Milliseconds(begin);
}

/** @brief （概要）事前分類した到達領域と距離下限を使い、壁付近の補正先を同じ更新内で決める。
 * @param clickPos （引数）壁内・範囲外も含むクリック座標。単位はワールド単位。
 * @return （戻り値）現在位置から接続できる安全地点。
 * @details （詳細）処理時間はsteady_clockによる実測ms。入力を翌フレームへ保留せず、古いクリックの計算結果も保持しない。 */
Vector3 BattleScene::ResolveMoveGoal(const Vector3& clickPos)
{
	const auto begin=std::chrono::steady_clock::now();
	auto& cache=m_wallClickCache;
	cache.pointChecks=cache.pointHits=cache.available=cache.refined=0;
	const auto finish=[&](void*){
		cache.lastResolveMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
		cache.peakResolveMs=(std::max)(cache.peakResolveMs,cache.lastResolveMs);
	};
	std::unique_ptr<void,decltype(finish)> timer(this,finish);
	if(!m_useWallClickCache)return ResolveMoveGoalLegacy(clickPos);
	PrepareWallClickCache();
	const Vector3 start=m_player->getPos();
	if(!cache.ready||!std::isfinite(clickPos.x)||!std::isfinite(clickPos.z))return start;
	/** @details （詳細）任意位置は丸めずビット単位で再利用する。キャッシュの一括破棄は地形・身体条件の変更時だけ行う。 */
	using BattleMoveGoal::Point;
	const Point origin{start.x,start.z},click{clickPos.x,clickPos.z};
	if(WallClickSafePoint(click))return clickPos;
	if(!WallClickSafePoint(origin))return start;
	auto& seeds=cache.seeds;seeds.clear();
	if(Node* node=m_navigationGrid.GetNodeFromWorld(start))
		for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
			Node* next=m_navigationGrid.GetNode(node->x+x,node->z+z);
			if(!next)continue;
			const int index=next->z*m_navigationGrid.GetWidth()+next->x;
			if(cache.data->region[index]>=0&&WallClickCanMove(origin,cache.data->centers[index]))seeds.push_back(index);
		}
	cache.Prepare(seeds,click,m_navigationGrid.GetCellSize());
	const Point goal=cache.Resolve(origin,click,m_navigationGrid.GetCellSize(),[&](auto a,auto b){return WallClickCanMove(a,b);});
	float y=0;
	if(!m_floorCollision.GetGroundHeight(goal.x,goal.z,y)||!std::isfinite(y))return start;
	return Vector3(goal.x,y,goal.z);
}

/** @brief （概要）最適化前の全域探索を、比較と変更取り消し用に保持する。 */
Vector3 BattleScene::ResolveMoveGoalLegacy(const Vector3& clickPos)
{
	using BattleMoveGoal::Point;
	const Vector3 start=m_player->getPos();
	if(!std::isfinite(clickPos.x)||!std::isfinite(clickPos.z))return start;
	const float radius=m_player->GetWorldBoundingSphere().radius;
	const auto safePoint=[&](Point p){
		float y=0;
		return p.x>=m_mapMinX&&p.x<m_mapMaxX&&p.z>=m_mapMinZ&&p.z<m_mapMaxZ &&
			m_floorCollision.GetGroundHeight(p.x,p.z,y)&&std::isfinite(y)&&
			m_navigationGrid.IsWalkable(Vector3(p.x,y+radius,p.z),radius);
	};
	if(safePoint({clickPos.x,clickPos.z}))return clickPos;
	/** @details （詳細）壁への入力だけ補助探索する。各区間を最大5ワールド単位で調べ、床欠落・身体の接触を拒否する。 */
	const auto canMove=[&](Point a,Point b){
		if(!safePoint(a)||!safePoint(b))return false;
		const int samples=(std::max)(1,static_cast<int>(std::ceil(std::sqrt(BattleMoveGoal::DistanceSquared(a,b))/5.f)));
		for(int i=0;i<=samples;++i){const float t=static_cast<float>(i)/samples;
			if(!safePoint({a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t}))return false;}
		return true;
	};
	const Point origin{start.x,start.z};
	if(!safePoint(origin))return start;
	std::vector<Node*> reachable,neighbors;
	std::vector<Point> centers;
	std::vector<bool> seen(static_cast<size_t>(m_navigationGrid.GetWidth())*m_navigationGrid.GetHeight(),false);
	const auto add=[&](Node* node,Point from){
		if(!node||!node->walkable)return;
		const size_t index=static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
		if(seen[index]||!canMove(from,{node->worldPos.x,node->worldPos.z}))return;
		seen[index]=true;reachable.push_back(node);centers.push_back({node->worldPos.x,node->worldPos.z});
	};
	/** @details （詳細）壁際で現在セルの中心へ接続できなくても、周囲の安全な中心から探索を開始できる。 */
	if(Node* node=m_navigationGrid.GetNodeFromWorld(start))
		for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x)add(m_navigationGrid.GetNode(node->x+x,node->z+z),origin);
	for(size_t i=0;i<reachable.size();++i){
		Node* node=reachable[i];m_navigationGrid.GetNeighbors(node,neighbors);
		for(Node* next:neighbors)add(next,{node->worldPos.x,node->worldPos.z});
	}
	const Point goal=BattleMoveGoal::Resolve(origin,{clickPos.x,clickPos.z},centers,m_navigationGrid.GetCellSize(),canMove);
	float height=0;
	if(!m_floorCollision.GetGroundHeight(goal.x,goal.z,height))return start;
	return Vector3(goal.x,height,goal.z);
}

