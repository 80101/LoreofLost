/** @file
 * @brief （概要）タイトルの弓矢アイコンの回転・再クリック・加減速・停止姿勢を検証するテスト。
 */
#include "../ui/menu/TitleIconSpin.h"
#include <cassert>
#include <cmath>
#include <iostream>

/** @brief （概要）連打時の角度連続性・最高速度・最初の停止姿勢を描画装置なしで検証する。
 * @return （戻り値）全条件を満たした場合は0。 */
int main()
{
    using namespace TitleIconAnimation;
    constexpr float tau=6.2831853071795864769f;
    const auto samePose=[](float a,float b) {assert(std::abs(std::remainder(a-b,tau))<0.0001f);};
    const auto timing=MakeIconSpinTiming(1.6f,.35f,.6f);
    for(const int fps : {60,120,144}) {
        const float dt=1.0f/fps;
        for(const float strength : {0.0f,.5f,1.0f}) {
            const float topSpeed=tau*2*((1-strength)/timing.duration+
                strength/(timing.duration-(timing.acceleration+timing.deceleration)*.5f));
            Spin spin;
            assert(!spin.IsRunning());samePose(spin.Angle(),0);
            spin.Click(timing,2,strength);
            spin.Advance(.001f);
            if(strength==1) assert(spin.Angle()<topSpeed*.001f*.01f);
            spin.Advance(timing.duration+.01f);assert(!spin.IsRunning());samePose(spin.Angle(),0);

            /** @details （詳細）加速中・等速中・減速中のどこで再クリックしても、角度は保ち最高速度へ戻す。 */
            for(const float clickTime : {.12f,.7f,1.4f}) {
                spin.Reset();spin.Click(timing,2,strength);spin.Advance(clickTime);
                const float before=spin.Angle();
                spin.Click(timing,2,strength);samePose(spin.Angle(),before);
                const float restarted=spin.Angle();spin.Advance(.001f);
                assert(std::abs(spin.Angle()-restarted-topSpeed*.001f)<.00002f);
            }

            /** @details （詳細）連打は停止の予約を積まず、最新クリックから総時間以上・一周分以内の延長で止まる。 */
            for(int i=0;i<50;++i) {
                const float before=spin.Angle();
                spin.Click(timing,2,strength);samePose(spin.Angle(),before);spin.Advance(dt);
            }
            const float before=spin.Angle();spin.Click(timing,2,strength);samePose(spin.Angle(),before);
            spin.Advance(timing.duration-.001f);assert(spin.IsRunning());
            float extra=0;
            float lastDisplacement=0;
            while(spin.IsRunning()) {
                const float previous=spin.Angle();
                spin.Advance(dt);
                lastDisplacement=std::remainder(spin.Angle()-previous,tau);
                assert(lastDisplacement>=-.00001f); // @details （詳細）停止位置合わせで逆回転させない。
                extra+=dt;
                assert(extra<=tau/topSpeed+dt*2);
            }
            samePose(spin.Angle(),0);
            if(strength==1) assert(lastDisplacement<topSpeed*dt*.03f);
            spin.Advance(10);samePose(spin.Angle(),0);
            // @details （詳細）停止後の次クリックでは再び通常の加速から始める。
            spin.Click(timing,2,strength);spin.Advance(.001f);
            if(strength==1) assert(spin.Angle()<topSpeed*.001f*.01f);
            spin.Reset();assert(!spin.IsRunning());samePose(spin.Angle(),0);
        }
    }
    /** @details （詳細）加減速0秒と、合計が全体時間を超える設定も除算異常なく終了する。 */
    for(const auto extreme : {MakeIconSpinTiming(.1f,0,0),MakeIconSpinTiming(.1f,50,50),MakeIconSpinTiming(50,0,50)}) {
        Spin spin;spin.Click(extreme,10,1);spin.Advance(.001f);spin.Click(extreme,10,1);
        assert(std::isfinite(spin.Angle()));spin.Advance(100);assert(!spin.IsRunning());samePose(spin.Angle(),0);
    }
    std::cout<<"Title bow: initial acceleration, top-speed reclick, continuous angle, bounded extension, original stop pose, easing settings and reset passed (60/120/144 fps).\n";
}
