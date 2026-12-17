/** @file
 * @brief （概要）チュートリアルの案内と重ならない説明パネルの配置を検証するテスト。
 */
#include "../ui/menu/TutorialPanelLayout.h"
#include <cassert>
#include <iostream>

/** @brief （概要）ゲームなしでパネルの退避・維持・待ち時間・操作中の固定と解像度対応を検証する。 */
int main(){
    using Layout=TutorialPanelLayout;using Rect=Layout::Rect;
    const auto overlap=[](Rect a,Rect b){return a.left<b.right&&a.right>b.left&&a.top<b.bottom&&a.bottom>b.top;};
    for(float scale:{.5f,1.f,1.5f,2.f}){
        const float w=1280*scale,h=720*scale;
        Layout layout;Rect goal{180*scale,70*scale,400*scale,170*scale};
        auto panel=layout.Update(w,h,scale,goal,true,0,false);
        assert(!overlap(panel,goal)&&panel.left>=0&&panel.top>=0&&panel.right<=w&&panel.bottom<=h);
        const Rect first=panel;
        panel=layout.Update(w,h,scale,{},false,.02f,false);assert(panel.left==first.left&&panel.top==first.top);
        goal={first.left+30*scale,first.top+20*scale,first.left+150*scale,first.top+80*scale};
        panel=layout.Update(w,h,scale,goal,true,.05f,false);assert(panel.left==first.left&&panel.top==first.top);
        panel=layout.Update(w,h,scale,goal,true,.1f,true);assert(panel.left==first.left&&panel.top==first.top);
        for(int i=1;i<=15;++i)panel=layout.Update(w,h,scale,goal,true,.1f+i*.02f,false);
        assert(!overlap(panel,goal));
        const Rect moved=panel;
        // 対象が消えても安全な現在位置を維持し、毎回左上へ戻さない。
        panel=layout.Update(w,h,scale,{},false,.5f,false);assert(panel.left==moved.left&&panel.top==moved.top);
        layout.Reset();goal={0,0,w,300*scale};
        panel=layout.Update(w,h,scale,goal,true,0,false);
        assert(!overlap(panel,goal)&&panel.bottom<=h-120*scale);
        assert(!overlap(panel,Rect{w-164*scale,18*scale,w-18*scale,56*scale}));
        // 全候補が重なる場合も有限で画面内の候補を選び続ける。
        layout.Reset();panel=layout.Update(w,h,scale,{0,0,w,h},true,0,false);
        assert(std::isfinite(panel.left)&&panel.left>=0&&panel.right<=w&&panel.bottom<=h);
    }
    std::cout<<"PASS: tutorial panel avoidance, stable placement, delay, interaction freeze, reserved UI and viewport scaling\n";
}
