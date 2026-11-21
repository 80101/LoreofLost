#include "../gameplay/tutorial/BattlePracticeState.h"
#include <cassert>
#include <iostream>

/** @brief （概要）実践練習の順番・空振り・回避後の反撃・猶予切れ・再練習をゲームなしで検証する。 */
int main(){
    using Step=BattlePracticeState::Step;
    for(int fps:{60,120,144}){
        BattlePracticeState state;assert(!state.Active());state.Start();
        const auto finish=[&](){for(int i=0;i<fps+2;++i)state.Advance(1.f/fps);};
        state.PlayerHit(false);state.CollectedResource();assert(state.successRemaining==0);
        state.ReachedGoal();assert(state.step==Step::Move&&state.successRemaining>0);
        state.Advance(.4f);state.ReachedGoal();assert(state.successRemaining<.7f);finish();assert(state.step==Step::AutoAttack);
        state.PlayerHit(true);assert(state.successRemaining==0);state.PlayerHit(false);finish();assert(state.step==Step::Q);
        state.PlayerHit(false);assert(state.successRemaining==0);state.PlayerHit(true);finish();assert(state.step==Step::Spacing);
        state.PlayerHit(false);state.DodgedQ(false);assert(state.counterRemaining==0);
        state.DodgedQ(true);state.PlayerHit(true);assert(state.successRemaining==0);
        state.EnemyHit();state.PlayerHit(false);assert(state.successRemaining==0);
        state.DodgedQ(true);state.Advance(7.1f);state.PlayerHit(false);assert(state.successRemaining==0);
        state.DodgedQ(true);state.PlayerHit(false);finish();assert(state.step==Step::Resource);
        state.PlayerHit(true);assert(state.successRemaining==0);state.CollectedResource();finish();assert(state.step==Step::Complete);
        state.Advance(60);assert(state.step==Step::Complete);
        state.Start();assert(state.step==Step::Move&&state.counterRemaining==0&&state.successRemaining==0);
        state.Stop();state.PlayerHit(true);assert(!state.Active());
    }
    std::cout<<"Battle practice: ordered real-result events, success delay, dodge/counter window, failure retry, skip/replay (60/120/144 fps) passed.\n";
}
