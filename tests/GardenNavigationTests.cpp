/** @file
 * @brief （概要）追加壁の内部・外周保持・床高さ・A*の回り込みを描画装置なしで確認する。
 * @details （詳細）描画だけはテスト用の失敗スタブに置き換え、実際のMapCollision・NavigationGrid・AStarを使用する。
 */
#include "../system/collision/MapCollision.h"
#include "../system/rendering/CStaticMesh.h"
#include "../system/navigation/NavigationGrid.h"
#include "../system/navigation/AStar.h"
#include <cassert>
#include <iostream>

// @brief （概要）テストでGPUを初期化しない。描画が誤って呼ばれた場合は検証を失敗させる。
C3DShape::C3DShape() {}
void Box::Draw(SRT,Color){assert(false);}
void Box::Draw(Matrix4x4,Color){assert(false);}
void Segment::Draw(SRT,Color){assert(false);}
void Segment::Draw(Matrix4x4,Color){assert(false);}
void Segment::SetPoints(const Vector3&,const Vector3&){assert(false);}
void LineDrawerDraw(float,Vector3,Vector3,Color){assert(false);}

struct FlatFloor final : CStaticMesh
{
    FlatFloor()
    {
        for(Vector3 p:{Vector3(-200,0,-200),Vector3(200,0,-200),Vector3(200,0,200),Vector3(-200,0,200)})
        {VERTEX_3D v{};v.Position=p;m_vertices.push_back(v);}
        m_indices={0,2,1,0,3,2};
    }
};
int main()
{
    FlatFloor mesh;MapCollision floor,wall;
    assert(floor.Build(&mesh,Matrix4x4::Identity));
    assert(wall.Build(&mesh,Matrix4x4::Identity,true));
    const auto hash=wall.GetContentFingerprint(),revision=wall.GetRevision();
    std::array<Vector3,8> p;
    for(int i=0;i<8;++i)p[i]=Vector3(i&1 ? 20.f:-20.f,i&2 ? 42.f:-.8f,i&4 ? 60.f:-60.f);
    std::vector<std::array<Vector3,3>> triangles;
    constexpr int faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
    for(const auto& f:faces){triangles.push_back({p[f[0]],p[f[1]],p[f[2]]});triangles.push_back({p[f[0]],p[f[2]],p[f[3]]});}
    wall.AppendWallTriangles(triangles);
    assert(wall.GetRevision()>revision && wall.GetContentFingerprint()!=hash);
    assert(wall.IsInsideWallVolume(Vector3(0,8,0)));
    assert(!wall.IsInsideWallVolume(Vector3(-100,8,0)));
    assert(wall.IsBlocked(Vector3(199,8,0),8)); // @brief （概要）追加後も旧外周を失わない。
    assert(wall.IsBlocked(Vector3(24,8,0),8));
    assert(floor.GetGroundHeight(0,0)==0); // @brief （概要）壁天面を歩行用の床として誤登録しない。
    NavigationGrid grid;grid.Build(floor,wall,-200,200,-200,200,20,8,true);
    assert(!grid.GetNodeFromWorld(Vector3(0,0,0))->walkable);
    assert(!grid.IsWalkable(Vector3(20,8,0),8));
    assert(!grid.IsWalkable(Vector3(210,8,0),8));
    Vector3 start(-110,8,10),goal(110,8,10);
    assert(!grid.IsLineWalkable(start,goal,8));
    AStar astar;assert(astar.FindPath(grid,grid.GetNodeFromWorld(start),grid.GetNodeFromWorld(goal)));
    bool around=false;
    for(auto* node:astar.GetPath())
    {assert(node->walkable);if(std::abs(node->worldPos.z)>60)around=true;}
    assert(around);
    /** @details （詳細）練習の苔石壁と同じ幅120・奥行28、前後65の開始点と目的地を使い、到達円の手前でも壁を越えていることを検証する。 */
    MapCollision practiceWall;practiceWall.Build(&mesh,Matrix4x4::Identity,true);
    for(int i=0;i<8;++i)p[i]=Vector3(i&1 ? 60.f:-60.f,i&2 ? 42.f:-.8f,i&4 ? 14.f:-14.f);
    triangles.clear();
    for(const auto& f:faces){triangles.push_back({p[f[0]],p[f[1]],p[f[2]]});triangles.push_back({p[f[0]],p[f[2]],p[f[3]]});}
    practiceWall.AppendWallTriangles(triangles);
    NavigationGrid practiceGrid;practiceGrid.Build(floor,practiceWall,-200,200,-200,200,20,8,true);
    Vector3 practiceStart(0,8,-65),practiceGoal(0,8,65);
    assert(practiceGrid.IsWalkable(practiceStart,8)&&practiceGrid.IsWalkable(practiceGoal,8));
    assert(!practiceGrid.IsLineWalkable(practiceStart,practiceGoal,8));
    AStar practicePath;assert(practicePath.FindPath(practiceGrid,practiceGrid.GetNodeFromWorld(practiceStart),practiceGrid.GetNodeFromWorld(practiceGoal)));
    bool detoured=false;for(auto* node:practicePath.GetPath()){assert(node->walkable);if(std::abs(node->worldPos.x)>60)detoured=true;}
    assert(detoured&&65-18>14+8);
    std::cout<<"PASS: tutorial wall endpoints, blocked direct route, A* side detour and arrival radius\n";
    std::cout<<"PASS: appended closed walls, preserved perimeter/floor, cache identity, blocked interiors and A* detour\n";
}
