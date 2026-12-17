/** @file
 * @brief （概要）壁内クリックの近傍候補・目的地補正・到達条件を検証するテスト。
 */
#include "../gameplay/battle/BattleMoveGoal.h"
#include <cassert>
#include <iostream>

/** @brief （概要）近い壁・遠い壁・真正面・範囲外・孤立側候補をゲームなしで確認する。 */
int main(){
    using namespace BattleMoveGoal;
    // 左壁の身体余裕を含む安全域。セル幅20、現在位置は壁際のセル中心より左。
    const auto safe=[](Point a,Point b){return a.x>=2&&b.x>=2&&a.x<100&&b.x<100&&a.z>=0&&b.z>=0&&a.z<100&&b.z<100;};
    std::vector<Point> cells;
    for(float z=10;z<100;z+=20)for(float x=10;x<100;x+=20)cells.push_back({x,z});
    const Point start{2.1f,50};
    Point near=Resolve(start,{-4,57},cells,20,safe);
    assert(near.x>=2&&near.x<2.02f&&std::abs(near.z-57)<.02f);
    Point far=Resolve(start,{-100,87},cells,20,safe);
    assert(far.x>=2&&std::abs(far.z-87)<.02f);
    Point front=Resolve({2,50},{-10,50},cells,20,safe);
    assert(std::abs(front.z-50)<.001f&&front.x>=2);
    Point floor=Resolve(start,{40,57},cells,20,safe);
    assert(std::abs(floor.x-40)<.001f&&std::abs(floor.z-57)<.001f);
    Point fallback=Resolve(start,{-10,70},{},20,safe);
    assert(fallback.x>=2&&fallback.z>50&&fallback.z<70);
    // 到達できるセルだけを渡す契約により、壁の向こうの孤立領域へ吸着しない。
    std::vector<Point> reachable{{10,10},{10,30},{10,50},{10,70},{10,90}};
    // 右側を障壁とする安全判定を使い、右の未到達領域を選ばないことを確認する。
    const auto barrier=[](Point a,Point b){return a.x>=2&&b.x>=2&&a.x<=19.9f&&b.x<=19.9f&&a.z>=0&&b.z>=0&&a.z<100&&b.z<100;};
    Point isolated=Resolve(start,{80,70},reachable,20,barrier);
    assert(isolated.x<=19.9f&&std::abs(isolated.z-70)<.02f);
    std::cout<<"PASS: near/far wall click, normal contact, exact ground, safe fallback and reachable-side projection\n";
}
