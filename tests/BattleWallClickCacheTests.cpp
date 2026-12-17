/** @file
 * @brief （概要）壁クリックの固定接続・到達領域・候補削減と再生成条件を検証するテスト。
 */
#include "../gameplay/battle/BattleWallClickCache.h"
#include <cassert>
#include <iostream>

/** @brief （概要）事前分類・候補削減・従来補正との一致・無効化条件をゲームなしで検証する。 */
int main(){
    using Point=BattleMoveGoal::Point;
    std::vector<Point> centers;
    constexpr int width=20,height=20;
    for(int z=0;z<height;++z)for(int x=0;x<width;++x)centers.push_back({x*20.f+10,z*20.f+10});
    const auto neighbors=[&](int index,std::vector<int>& out){
        out.clear();int x=index%width,z=index/width;
        for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
            int nx=x+dx,nz=z+dz;
            if((dx||dz)&&nx>=0&&nz>=0&&nx<width&&nz<height)out.push_back(nz*width+nx);
        }
    };
    const auto safe=[](Point a,Point b){return a.x>=2&&b.x>=2&&a.x<400&&b.x<400&&a.z>=0&&b.z>=0&&a.z<400&&b.z<400;};
    BattleWallClickCache cache;
    cache.Build(centers,std::vector<bool>(centers.size(),true),neighbors,safe);
    assert(cache.data->regions.size()==1);
    // 近い壁・遠い壁・真正面・右上角で、旧処理と補正点が一致することを検証する。
    for(Point click:{Point{-4,57},Point{-100,87},Point{-10,50},Point{440,440},Point{-200,199}}){
        Point start{2.1f,50};cache.Prepare({40},click,20);
        Point old=BattleMoveGoal::Resolve(start,click,centers,20,safe);
        Point now=cache.Resolve(start,click,20,safe);
        assert(BattleMoveGoal::DistanceSquared(old,now)<.001f);
        assert(cache.refined<cache.available);
    }
    // 床なしセルで左右を分断し、未到達領域を候補にしない。
    std::vector<bool> walkable(centers.size(),true);
    for(int z=0;z<height;++z)walkable[z*width+10]=false;
    const auto split=[](Point a,Point b){return (a.x<200&&b.x<200)||(a.x>=220&&b.x>=220);};
    cache.Build(centers,walkable,neighbors,split);
    assert(cache.data->regions.size()==2);
    cache.Prepare({0},{350,100},20);
    for(const auto& candidate:cache.candidates)assert(candidate.center.x<200);
    cache.Prepare({0,19},{350,100},20);assert(cache.available==380);
    cache.grid=1;cache.floor=2;cache.wall=3;cache.radius=5;cache.ready=true;
    assert(cache.Matches(1,2,3,5));
    assert(!cache.Matches(2,2,3,5)&&!cache.Matches(1,3,3,5)&&!cache.Matches(1,2,4,5)&&!cache.Matches(1,2,3,6));
    cache.Build(centers,std::vector<bool>(centers.size(),false),neighbors,safe);
    cache.Prepare({0},{-20,50},20);assert(cache.candidates.empty());
    std::cout<<"PASS: static links/regions, legacy goal equivalence, candidate pruning, disconnected floor and revision/body invalidation\n";
}
