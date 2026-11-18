#include "../system/BattleCountdownTimeline.h"
#include <cassert>
#include <iostream>
#include <limits>

/** @brief （概要）開戦の表示と操作解禁が同時で、FPSによって秒読みの長さが変わらないことを検証する。
 * @return （戻り値）すべての検証に通過すると0。 */
int main()
{
    BattleCountdownTimeline boundary;
    assert(boundary.Digit()==3 && !boundary.Started());
    boundary.Advance(1); assert(boundary.Digit()==2);
    boundary.Advance(1); assert(boundary.Digit()==1 && !boundary.Started());
    boundary.Advance(.999); assert(boundary.Digit()==1 && !boundary.Started());
    boundary.Advance(.001); assert(boundary.Started() && boundary.Digit()==0 && boundary.Visible());
    boundary.Advance(.2); assert(boundary.Started() && boundary.Visible());
    boundary.Advance(1); assert(!boundary.Visible());
    for (int fps:{60,120,144}) {
        BattleCountdownTimeline clock;
        int startFrame=0,endFrame=0;
        for (int frame=1;frame<=fps*4;++frame) {
            clock.Advance(1.0/fps);
            if (!startFrame && clock.Started()) startFrame=frame;
            if (!clock.Visible()) {endFrame=frame;break;}
            assert((clock.Digit()==0)==clock.Started());
        }
        assert(startFrame>=fps*3 && startFrame<=fps*3+1);
        assert(endFrame/static_cast<double>(fps)>=BattleCountdownTimeline::EndSeconds);
        assert(endFrame/static_cast<double>(fps)<BattleCountdownTimeline::EndSeconds+1.0/fps+.000001);
        clock.Reset(); assert(clock.Digit()==3 && clock.Elapsed()==0 && !clock.Started());
    }
    /** @details （詳細）不正な時間を無視し、長い停止後も配列範囲外の数字を返さない。 */
    boundary.Reset();
    boundary.Advance(-1); boundary.Advance(std::numeric_limits<double>::quiet_NaN());
    boundary.Advance(std::numeric_limits<double>::infinity()); assert(boundary.Elapsed()==0);
    boundary.Advance(20); assert(boundary.Started() && !boundary.Visible() && boundary.Digit()==0);
    std::cout<<"Battle countdown timeline tests passed (60/120/144 fps).\n";
}
