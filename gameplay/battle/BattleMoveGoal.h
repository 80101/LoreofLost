/** @file
 * @brief （概要）壁内・歩行不能なクリック位置から、安全な目的地候補を比較して選ぶ。経路探索そのものとは分ける。
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

/** @brief （概要）壁へのクリックを、到達確認済みセル内の安全な実座標へ補正するXZ計算。 */
namespace BattleMoveGoal {
struct Point { float x=0,z=0; };
inline float DistanceSquared(Point a,Point b){const float x=a.x-b.x,z=a.z-b.z;return x*x+z*z;}

/** @brief （概要）始点から目標方向へ進める最遠点を区間内で絞る。
 * @param from （引数）安全な始点。座標はワールド単位。
 * @param target （引数）進みたい終点。
 * @param canMove （引数）区間全体の床・グリッド・身体の壁接触を確認する関数。
 * @return （戻り値）通行確認済みの点。進めなければ始点。
 * @details （詳細）セル中心へ丸めず、壁手前の小さな移動も残す。 */
template<class CanMove> Point Refine(Point from,Point target,CanMove canMove){
    if(canMove(from,target))return target;
    float low=0,high=1;
    /** @details （詳細）12は安全地点を絞る二分探索回数。元区間の約1/4096まで区間幅を縮める。0.5は安全側と危険側の中点を求める比率。 */
    for(int i=0;i<12;++i){
        const float t=(low+high)*.5f;
        Point p{from.x+(target.x-from.x)*t,from.z+(target.z-from.z)*t};
        if(canMove(from,p))low=t;else high=t;
    }
    return {from.x+(target.x-from.x)*low,from.z+(target.z-from.z)*low};
}

/** @brief （概要）クリック地点に最も近い、安全な到達先を選ぶ。
 * @param start （引数）プレイヤーの現在位置。
 * @param click （引数）壁内・グリッド外も含むクリック位置。
 * @param centers （引数）現在位置から安全に到達できるセル中心の一覧。
 * @param cellSize （引数）セル幅。単位はワールド単位。
 * @param canMove （引数）区間の安全性を確認する関数。
 * @return （戻り値）最寄りの安全地点。同距離なら現在位置から近い地点。
 * @details （詳細）各セル内でクリック側へ寄せ、近い壁への入力もセル中心に吸着させない。
 *          真正面の壁で改善できない場合は現在位置を保ち、左右へ勝手に滑らせない。 */
template<class CanMove> Point Resolve(Point start,Point click,const std::vector<Point>& centers,float cellSize,CanMove canMove){
    Point best=Refine(start,click,canMove);
    float bestDistance=DistanceSquared(best,click),bestTravel=DistanceSquared(best,start);
    /** @details （詳細）0.001はセル境界を跨がないために半幅から引くワールド距離。後段の0.0001は距離の二乗同士を比較する許容差で、こちらはワールド単位の二乗。 */
    const float half=(std::max)(0.f,cellSize*.5f-.001f);
    for(Point center:centers){
        Point target{std::clamp(click.x,center.x-half,center.x+half),std::clamp(click.z,center.z-half,center.z+half)};
        if(DistanceSquared(target,click)>bestDistance+.0001f)continue;
        Point candidate=Refine(center,target,canMove);
        /** @details （詳細）壁への押し付け成分だけを縮め、壁沿いのクリック成分をできるだけ保つ。両軸を試して角にも対応する。 */
        for(Point anchor:{Point{center.x,target.z},Point{target.x,center.z}}){
            if(!canMove(center,anchor))continue;
            Point adjusted=Refine(anchor,target,canMove);
            if(DistanceSquared(adjusted,click)<DistanceSquared(candidate,click))candidate=adjusted;
        }
        const float distance=DistanceSquared(candidate,click),travel=DistanceSquared(candidate,start);
        if(distance<bestDistance-.0001f || (std::abs(distance-bestDistance)<=.0001f && travel<bestTravel)){
            best=candidate;bestDistance=distance;bestTravel=travel;
        }
    }
    return best;
}
}
