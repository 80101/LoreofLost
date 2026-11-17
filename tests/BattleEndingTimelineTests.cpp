#include "../system/BattleEndingTimeline.h"
#include <cassert>
#include <iostream>
#include <limits>

/** @brief （概要）ゲームを起動せず、暗転の画面提示と死亡モーションの両方を待つ遷移条件を検証する。
 * @return （戻り値）すべての検証に通過すると0。 */
int main()
{
    for (int fps:{60,120,144}) {
        BattleEndingTimeline timeline;
        assert(timeline.Fade()==0 && !timeline.CanLeave(true));
        for (int frame=0;frame<fps*3;++frame) {
            timeline.Advance(1.0/fps);
            if (timeline.Fade()<1) {
                timeline.Presented(true);
                assert(!timeline.CanLeave(true));
            } else {
                assert(!timeline.CanLeave(true));
                timeline.Presented(false); assert(!timeline.CanLeave(true));
                timeline.Presented(true);
                assert(!timeline.CanLeave(false));
                assert(timeline.CanLeave(true));
                break;
            }
        }
        assert(timeline.CanLeave(true));
        assert(timeline.Elapsed()>=BattleEndingTimeline::Duration);
        assert(timeline.Elapsed()<BattleEndingTimeline::Duration+1.0/fps+.00001);
        timeline.Reset(); assert(!timeline.CanLeave(true) && timeline.Fade()==0);
    }
    /** @details （詳細）ロードやフレーム停止で経過時間が飛んでも、黒画面を実際に提示する前には遷移しない。 */
    BattleEndingTimeline stalled;
    stalled.Advance(10); assert(stalled.Fade()==1 && !stalled.CanLeave(true));
    stalled.Presented(true); assert(stalled.CanLeave(true));
    stalled.Reset();
    stalled.Advance(-1); stalled.Advance(std::numeric_limits<double>::quiet_NaN());
    stalled.Advance(std::numeric_limits<double>::infinity()); assert(stalled.Elapsed()==0);
    /** @details （詳細）保持時間ゼロや長い表示時間でも、各段階の境界と遷移の待ち条件をそろえる。 */
    for (bool won:{true,false}) for (const auto& configured:{BattleEndingSettings::Defaults(won),
        BattleEndingSettings{0,1,.15f,0,.15f},BattleEndingSettings{2,2.5f,3.f,1.75f,.9f}})
    {
        const auto settings=configured.Validated(won),base=BattleEndingSettings::Defaults(won);
        const double enter=settings.enterSeconds,hold=settings.holdSeconds,exit=settings.exitSeconds;
        assert(std::abs(settings.VisualTime(enter,won)-(hold>0 ? base.enterSeconds : 1.42f))<.00001);
        assert(std::abs(settings.VisualTime(enter+hold,won)-1.42f)<.00001);
        assert(std::abs(settings.VisualTime(enter+hold+exit,won)-1.85f)<.00001);
        for (int fps:{60,120,144}) {
            BattleEndingTimeline adjusted;
            adjusted.Configure(settings,won);
            assert(std::abs(adjusted.TotalSeconds()-(enter+hold+exit))<.00001);
            for (int frame=0;frame<fps*20;++frame) {
                adjusted.Advance(1.0/fps);
                if (adjusted.Fade()<1) {adjusted.Presented(true); assert(!adjusted.CanLeave(true));}
                else {
                    assert(!adjusted.CanLeave(true));
                    adjusted.Presented(true);
                    assert(!adjusted.CanLeave(false) && adjusted.CanLeave(true));
                    adjusted.Configure(settings,won); assert(adjusted.CanLeave(true));
                    auto changed=settings; changed.holdSeconds+=.5f;
                    adjusted.Configure(changed,won); assert(!adjusted.CanLeave(true));
                    break;
                }
            }
        }
    }
    /** @details （詳細）保存値が不正でも終了不能な時間や不正な拡縮を持ち込まない。 */
    auto invalid=BattleEndingSettings::Defaults(false);
    invalid.blurStrength=std::numeric_limits<float>::quiet_NaN();
    invalid.popScale=std::numeric_limits<float>::infinity();
    invalid.enterSeconds=0; invalid.holdSeconds=-1; invalid.exitSeconds=-100;
    const auto valid=invalid.Validated(false);
    assert(valid.blurStrength==1 && valid.popScale==BattleEndingSettings::Defaults(false).popScale);
    assert(valid.enterSeconds==.15f && valid.holdSeconds==0 && valid.exitSeconds==.15f);
    std::cout<<"Battle ending presentation and configurable timing tests passed at 60, 120 and 144 fps.\n";
}
