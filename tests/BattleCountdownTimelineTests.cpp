/** @file
 * @brief （概要）秒読み・開戦の時間遷移と音の発火条件を検証するテスト。
 */
#include "../gameplay/battle/BattleCountdownTimeline.h"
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
        /** @details （詳細）開始の「3」と各切替で1回だけ通知し、同じ更新や描画相当の再取得で重複しない。 */
        assert(clock.ConsumeCue()==BattleCountdownTimeline::Cue::Three);
        assert(clock.ConsumeCue()==BattleCountdownTimeline::Cue::None);
        int lastCue=0;
        int startFrame=0,endFrame=0;
        for (int frame=1;frame<=fps*4;++frame) {
            clock.Advance(1.0/fps);
            const auto cue=clock.ConsumeCue();
            if (cue!=BattleCountdownTimeline::Cue::None) {
                assert(static_cast<int>(cue)==lastCue+1);
                lastCue=static_cast<int>(cue);
                assert((cue==BattleCountdownTimeline::Cue::Start)==clock.Started());
            }
            assert(clock.ConsumeCue()==BattleCountdownTimeline::Cue::None);
            if (!startFrame && clock.Started()) startFrame=frame;
            if (!clock.Visible()) {endFrame=frame;break;}
            assert((clock.Digit()==0)==clock.Started());
        }
        assert(startFrame>=fps*3 && startFrame<=fps*3+1);
        assert(endFrame/static_cast<double>(fps)>=BattleCountdownTimeline::EndSeconds);
        assert(endFrame/static_cast<double>(fps)<BattleCountdownTimeline::EndSeconds+1.0/fps+.000001);
        assert(lastCue==3);
        clock.Reset(); assert(clock.Digit()==3 && clock.Elapsed()==0 && !clock.Started());
        assert(clock.ConsumeCue()==BattleCountdownTimeline::Cue::Three);
    }
    /** @details （詳細）長い処理待ちで数字を飛ばしても、過去の音を連続通知せず現在の1音だけを返す。 */
    BattleCountdownTimeline delayed;
    assert(delayed.ConsumeCue()==BattleCountdownTimeline::Cue::Three);
    delayed.Advance(2.25);
    assert(delayed.ConsumeCue()==BattleCountdownTimeline::Cue::One);
    assert(delayed.ConsumeCue()==BattleCountdownTimeline::Cue::None);
    delayed.Advance(10);
    assert(delayed.ConsumeCue()==BattleCountdownTimeline::Cue::Start && delayed.Started());
    assert(delayed.ConsumeCue()==BattleCountdownTimeline::Cue::None);
    /** @details （詳細）古い設定は既定音量を保ち、無音や不正値も安全に扱う。 */
    BattleCountdownAppearance volume;
    assert(volume.Validated().countdownVolume==.8f && volume.Validated().startVolume==.9f);
    volume.countdownVolume=0; volume.startVolume=0;
    assert(volume.Validated().countdownVolume==0 && volume.Validated().startVolume==0);
    volume.countdownVolume=std::numeric_limits<float>::quiet_NaN(); volume.startVolume=2;
    assert(volume.Validated().countdownVolume==.8f && volume.Validated().startVolume==1);
    /** @details （詳細）不正な時間を無視し、長い停止後も配列範囲外の数字を返さない。 */
    boundary.Reset();
    boundary.Advance(-1); boundary.Advance(std::numeric_limits<double>::quiet_NaN());
    boundary.Advance(std::numeric_limits<double>::infinity()); assert(boundary.Elapsed()==0);
    boundary.Advance(20); assert(boundary.Started() && !boundary.Visible() && boundary.Digit()==0);
    std::cout<<"Battle countdown timing, one-shot audio cues, skipped frames, replay and volume tests passed (60/120/144 fps).\n";
}
