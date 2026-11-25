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
        state.Advance(.4f);state.ReachedGoal();assert(state.successRemaining<.7f);finish();assert(state.step==Step::Territory);
        /** @details （詳細）本番設定がOFFでも課題だけ有効。侵入前の帰還・攻撃命中では成功せず、被弾せず戻っても成功する。 */
        assert(state.TerritoryDamageEnabled(false));
        state.ObserveTerritory(false);state.PlayerHit(false);assert(state.successRemaining==0);
        state.ObserveTerritory(true);assert(state.enteredEnemyTerritory&&state.successRemaining==0);
        state.ObserveTerritory(true);assert(state.successRemaining==0);
        state.ObserveTerritory(false);assert(state.successRemaining>0&&!state.TerritoryDamageEnabled(true));
        state.Advance(.4f);state.ObserveTerritory(false);assert(state.successRemaining<.7f);
        finish();assert(state.step==Step::AutoAttack&&!state.TerritoryDamageEnabled(true));
        state.PlayerHit(true);assert(state.successRemaining==0);state.PlayerHit(false);finish();assert(state.step==Step::Q);
        state.PlayerHit(false);assert(state.successRemaining==0);state.PlayerHit(true);finish();assert(state.step==Step::Spacing);
        state.PlayerHit(false);state.DodgedQ(false);assert(state.counterRemaining==0);
        state.DodgedQ(true);state.PlayerHit(true);assert(state.successRemaining==0);
        state.EnemyHit();state.PlayerHit(false);assert(state.successRemaining==0);
        state.DodgedQ(true);state.Advance(7.1f);state.PlayerHit(false);assert(state.successRemaining==0);
        state.DodgedQ(true);state.PlayerHit(false);finish();assert(state.step==Step::Resource);
        state.PlayerHit(true);assert(state.successRemaining==0);state.CollectedResource();finish();assert(state.step==Step::Complete);
        state.Advance(60);assert(state.step==Step::Complete);
        state.Start();assert(state.step==Step::Move&&state.counterRemaining==0&&state.successRemaining==0&&!state.enteredEnemyTerritory);
        assert(!state.TerritoryDamageEnabled(true));
        state.ReachedGoal();finish();state.ObserveTerritory(true);state.Stop();
        state.PlayerHit(true);assert(!state.Active()&&!state.enteredEnemyTerritory);
        assert(state.TerritoryDamageEnabled(true)&&!state.TerritoryDamageEnabled(false));
    }
    std::cout<<"Battle practice: territory entry/return, task-only penalty, ordered events, success delay, dodge/counter, skip/replay (60/120/144 fps) passed.\n";
}
