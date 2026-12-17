/** @file
 * @brief （概要）対戦の壁クリック補正に必要な安全点・接続・到達領域を再利用し、候補探索を減らす。
 */
#pragma once
#include "BattleMoveGoal.h"
#include "BattleNavigationData.h"
#include <memory>
#include <string>
#include <cstdint>
#include <unordered_map>

/** @brief （概要）固定地形の安全なセル・接続・到達領域と、実座標の安全確認結果を保持する。
 * @details （詳細）シーンが所有する。グリッド・床・壁の版または身体半径が変わったら再生成する。
 *          描画・ゲーム時間・保存データは扱わない。 */
struct BattleWallClickCache {
    using Point=BattleMoveGoal::Point;
    struct Candidate { Point center; float lowerBound=0; };
    uint64_t grid=0,floor=0,wall=0;
    float radius=0;
    bool ready=false;
    std::shared_ptr<const BattleNavigationData> data=std::make_shared<BattleNavigationData>(); ///< @brief （概要）シーン間共有する読み取り専用の固定情報。
    std::vector<Candidate> candidates;
    std::vector<bool> allowed;
    std::vector<int> seeds;
    std::unordered_map<uint64_t,bool> points;
    double buildMs=0,lastResolveMs=0,peakResolveMs=0,lastRouteMs=0,peakRouteMs=0;
    double acquireMs=0,ioMs=0,identityMs=0; ///< @brief （概要）今回の取得全体・入出力・条件識別時間。単位はms。
    std::string source="未取得"; ///< @brief （概要）今回の固定データの取得元。ファイル復元と再生成を区別する。
    size_t pointChecks=0,pointHits=0,available=0,refined=0;

    /** @brief （概要）地形・グリッドの版と身体半径が同一の事前計算だけを再利用する。 */
    bool Matches(uint64_t gridVersion,uint64_t floorVersion,uint64_t wallVersion,float bodyRadius) const {
        return ready&&grid==gridVersion&&floor==floorVersion&&wall==wallVersion&&radius==bodyRadius;
    }

    /** @brief （概要）安全な中心と隣接区間を一度だけ確認し、連結領域へ分類する。
     * @param positions （引数）ノード番号順のXZ中心。単位はワールド単位。
     * @param safe （引数）各中心の床・身体・歩行可否を確認した結果。
     * @param neighbors （引数）グリッドの角抜け禁止規則に従う隣接番号を取得する関数。
     * @param canMove （引数）中心間の床と身体の通行を確認する関数。
     * @details （詳細）接続は往復で共有し、クリックごとの全域探索と区間の再検査を省く。 */
    template<class Neighbors,class CanMove>
    void Build(const std::vector<Point>& positions,const std::vector<bool>& safe,Neighbors neighbors,CanMove canMove){
        auto generated=std::make_shared<BattleNavigationData>();
        auto& centers=generated->centers;auto& links=generated->links;auto& region=generated->region;auto& regions=generated->regions;
        centers=positions;links.assign(centers.size(),{});region.assign(centers.size(),-1);regions.clear();
        std::vector<int> adjacent;
        for(size_t i=0;i<centers.size();++i){
            if(!safe[i])continue;
            neighbors(static_cast<int>(i),adjacent);
            for(int j:adjacent){
                if(j<=static_cast<int>(i)||!safe[j]||!canMove(centers[i],centers[j]))continue;
                links[i].push_back(j);links[j].push_back(static_cast<int>(i));
            }
        }
        for(size_t i=0;i<centers.size();++i){
            if(!safe[i]||region[i]>=0)continue;
            const int id=static_cast<int>(regions.size());regions.emplace_back();
            auto& group=regions.back();group.push_back(static_cast<int>(i));region[i]=id;
            for(size_t head=0;head<group.size();++head)
                for(int j:links[group[head]])if(region[j]<0){region[j]=id;group.push_back(j);}
        }
        Attach(generated);
    }

    /** @brief （概要）検証・生成済みの固定情報を共有し、クリック固有の作業領域だけ初期化する。
     * @details （詳細）固定配列はコピーせず参照を保持する。任意座標キャッシュはシーン側で条件変更時に破棄する。 */
    void Attach(std::shared_ptr<const BattleNavigationData> fixed){
        data=std::move(fixed);allowed.assign(data->regions.size(),false);candidates.clear();seeds.clear();
        /** @details （詳細）9は現在セルと周囲8近傍の接続候補数。reserveは初期容量であり、候補数を9件に制限する処理ではない。 */
        candidates.reserve(data->centers.size());seeds.reserve(9);
    }

    /** @brief （概要）接続できた領域の候補を、クリック位置からの距離下限順に並べる。
     * @param seeds （引数）現在位置から安全に接続できるセルの番号。
     * @param click （引数）壁内・範囲外も含むクリック座標。
     * @param cell （引数）セル幅。単位はワールド単位。
     * @details （詳細）ここでは幾何学的な距離だけを計算し、床・壁の精密判定を行わない。 */
    void Prepare(const std::vector<int>& connectedSeeds,Point click,float cell){
        const auto& centers=data->centers;const auto& region=data->region;const auto& regions=data->regions;
        std::fill(allowed.begin(),allowed.end(),false);candidates.clear();
        for(int seed:connectedSeeds)if(seed>=0&&static_cast<size_t>(seed)<region.size()&&region[seed]>=0)allowed[region[seed]]=true;
        const float half=(std::max)(0.f,cell*.5f-.001f);
        for(size_t id=0;id<regions.size();++id)if(allowed[id])
            for(int index:regions[id]){
                Point p=centers[index];
                Point nearest{std::clamp(click.x,p.x-half,p.x+half),std::clamp(click.z,p.z-half,p.z+half)};
                candidates.push_back({p,BattleMoveGoal::DistanceSquared(nearest,click)});
            }
        std::sort(candidates.begin(),candidates.end(),[](const Candidate& a,const Candidate& b){
            if(a.lowerBound!=b.lowerBound)return a.lowerBound<b.lowerBound;
            if(a.center.z!=b.center.z)return a.center.z<b.center.z;
            return a.center.x<b.center.x;
        });
        available=candidates.size();refined=0;
    }

    /** @brief （概要）距離下限で打ち切りながら、従来と同じ精密補正を必要な候補だけへ適用する。
     * @param start （引数）現在位置。
     * @param click （引数）クリック位置。
     * @param cell （引数）セル幅。単位はワールド単位。
     * @param canMove （引数）実座標の区間安全性を確認する関数。
     * @return （戻り値）クリック地点に最も近い確認済み地点。同距離は現在位置に近い方。
     * @details （詳細）単なる候補数制限は使わず、残りの候補が改善できない場合だけ終了する。 */
    template<class CanMove> Point Resolve(Point start,Point click,float cell,CanMove canMove){
        Point best=BattleMoveGoal::Refine(start,click,canMove);
        float distance=BattleMoveGoal::DistanceSquared(best,click),travel=BattleMoveGoal::DistanceSquared(best,start);
        const float half=(std::max)(0.f,cell*.5f-.001f);
        for(const auto& candidate:candidates){
            if(candidate.lowerBound>distance+.0001f)break;
            ++refined;
            Point center=candidate.center;
            Point target{std::clamp(click.x,center.x-half,center.x+half),std::clamp(click.z,center.z-half,center.z+half)};
            Point p=BattleMoveGoal::Refine(center,target,canMove);
            for(Point anchor:{Point{center.x,target.z},Point{target.x,center.z}}){
                if(!canMove(center,anchor))continue;
                Point adjusted=BattleMoveGoal::Refine(anchor,target,canMove);
                if(BattleMoveGoal::DistanceSquared(adjusted,click)<BattleMoveGoal::DistanceSquared(p,click))p=adjusted;
            }
            const float d=BattleMoveGoal::DistanceSquared(p,click),t=BattleMoveGoal::DistanceSquared(p,start);
            if(d<distance-.0001f||(std::abs(d-distance)<=.0001f&&t<travel)){best=p;distance=d;travel=t;}
        }
        return best;
    }
};
