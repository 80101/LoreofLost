/** @file
 * @brief （概要）ホバー・選択・決定・戻るの音の発火と重複防止を検証するテスト。
 */
#include "../system/audio/MenuAudioState.h"
#include <cassert>
#include <iostream>
#include <limits>

/** @brief （概要）ゲーム・音声装置を起動せず、初期ホバー除外・優先順位・連打制限を検証する。
 * @return （戻り値）すべての検証に通過すると0。 */
int main()
{
    using Cue=MenuAudioState::Cue;
    MenuAudioState state;
    /** @details （詳細）初回表示は偽のMouseDeltaがあっても無音。その後は新しい有効項目への移動だけ鳴る。 */
    state.Begin(100,true,true,false,0); state.Hover(1); assert(state.End()==Cue::None);
    state.Begin(100,true,false,false,.1); state.Hover(1); assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,.2); state.Hover(2); assert(state.End()==Cue::Hover);
    assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,.23); state.Hover(3); assert(state.End()==Cue::None);
    state.Begin(100,true,false,false,.4); state.Hover(3); assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,.5); state.Hover(4); assert(state.End()==Cue::Hover);
    /** @details （詳細）ページ変更・シーン変更・再フォーカスでは、カーソル直下の項目を自動で鳴らさない。 */
    state.Begin(101,true,true,false,.6); state.Hover(5); assert(state.End()==Cue::None);
    state.ResetInput();
    state.Begin(200,true,true,false,.7); state.Hover(6); assert(state.End()==Cue::None);
    state.Begin(200,false,true,false,.8); state.Hover(7); state.Request(Cue::Confirm); assert(state.End()==Cue::None);
    state.Begin(200,true,true,false,.9); state.Hover(7); assert(state.End()==Cue::None);
    state.Begin(200,true,true,false,1); state.Hover(8); assert(state.End()==Cue::Hover);
    /** @details （詳細）同じフレームのキー移動・ホバーより、カード選択・決定・戻るを優先する。 */
    state.Begin(200,true,true,false,1.1); state.Hover(9); state.Request(Cue::CardSelect); assert(state.End()==Cue::CardSelect);
    state.Begin(200,true,true,false,1.2); state.Hover(10); state.Request(Cue::Hover); state.Request(Cue::Confirm); assert(state.End()==Cue::Confirm);
    state.Begin(200,true,true,false,1.3); state.Hover(11); state.Request(Cue::Back); assert(state.End()==Cue::Back);
    /** @details （詳細）クリックの押下・解放ではホバー音を鳴らさず、明示的な決定だけを受け付ける。 */
    state.Begin(200,true,true,true,1.4); state.Hover(12); assert(state.End()==Cue::None);
    state.Begin(200,true,true,true,1.5); state.Hover(13); state.Request(Cue::Confirm); assert(state.End()==Cue::Confirm);
    /** @details （詳細）キー移動は初回表示でも明示操作として扱い、無音時も消費済みを取り直さない。 */
    state.ResetInput(); state.Begin(100,true,false,false,2); state.Request(Cue::Hover); assert(state.End()==Cue::Hover);
    assert(state.End()==Cue::None);
    /** @details （詳細）弓矢専用音も初回表示・クリック・滞在・連打を除外し、決定音に割り込まない。 */
    state.ResetInput();
    state.Begin(100,true,true,false,3);state.Hover(20,Cue::BowHover);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.1);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.2);state.Hover(20,Cue::BowHover);assert(state.End()==Cue::BowHover);
    state.Begin(100,true,true,false,3.21);state.Hover(20,Cue::BowHover);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.23);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.24);state.Hover(20,Cue::BowHover);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.4);assert(state.End()==Cue::None);
    state.Begin(100,true,true,true,3.5);state.Hover(20,Cue::BowHover);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.6);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.7);state.Hover(20,Cue::BowHover);state.Request(Cue::Confirm);assert(state.End()==Cue::Confirm);
    state.Begin(100,true,true,false,3.8);assert(state.End()==Cue::None);
    state.Begin(100,true,true,false,3.9);state.Hover(20,Cue::BowHover);assert(state.End()==Cue::BowHover);
    state.Begin(100,true,true,false,3.92);state.Hover(21);assert(state.End()==Cue::None);
    MenuAudioState::Volumes volume;
    assert(volume.Validated().selection==.8f && volume.Validated().action==.9f);
    volume.selection=0; volume.action=0;
    assert(volume.Validated().selection==0 && volume.Validated().action==0);
    volume.selection=std::numeric_limits<float>::quiet_NaN(); volume.action=2;
    assert(volume.Validated().selection==.8f && volume.Validated().action==1);
    volume.selection=-1; assert(volume.Validated().selection==0);
    std::cout<<"Menu audio input, priority, cooldown, page/focus reset and volume tests passed.\n";
}
