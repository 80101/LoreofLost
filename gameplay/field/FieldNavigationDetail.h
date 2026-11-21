/** @file
 * @brief （概要）探索処理時間の計測と動的な隣接通行判定。
 */
#pragma once
#include "../../system/navigation/NavigationGrid.h"
#include <chrono>
#include <cmath>
/** @brief （概要）探索計測と動的な隣接判定。探索ジョブと安全確認が共有する。 */
namespace FieldDetail {
    /** @brief （概要）途中でreturnしても計測を終える、スコープ単位の処理時間計測。
     * @details （詳細）steady_clockの実処理時間をミリ秒で出力先へ加算する。無効時は時計を読まない。フレーム間の待機時間は含めない。 */
    struct NavigationTimer
    {
        using Clock=std::chrono::steady_clock;
        double* output;
        Clock::time_point start;
        NavigationTimer(bool enabled,double& milliseconds) : output(enabled ? &milliseconds : nullptr)
        { if (output) start=Clock::now(); }
        void Stop()
        {
            if (!output) return;
            *output+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            output=nullptr;
        }
        ~NavigationTimer() { Stop(); }
    };
    /** @brief （概要）固定地形の計算結果とは別に、建造物などによる現在の通行禁止と斜めの角抜けを確認する。 */
    inline bool DynamicNeighborOpen(NavigationGrid& grid,Node* a,Node* b)
    {
        if (!a || !b || !a->walkable || !b->walkable) return false;
        const int dx=b->x-a->x,dz=b->z-a->z;
        if (std::abs(dx)>1 || std::abs(dz)>1) return false;
        if (dx && dz)
        {
            Node* horizontal=grid.GetNode(a->x+dx,a->z);
            Node* vertical=grid.GetNode(a->x,a->z+dz);
            if (!horizontal || !vertical || !horizontal->walkable || !vertical->walkable) return false;
        }
        return true;
    }
}
