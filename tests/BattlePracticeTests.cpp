/** @file
 * @brief （概要）チュートリアルの段階・実操作の採点・成功回数・中断・再練習を検証するテスト。
 */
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
        state.Advance(.4f);state.ReachedGoal();assert(state.successRemaining<.7f);finish();assert(state.step==Step::Wall);
        state.PlayerHit(false);state.CollectedFlower();state.CollectedResource();assert(state.successRemaining==0);
        state.ReachedGoal();finish();assert(state.step==Step::Territory);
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
        /** @details （詳細）1回目は表示中の追撃で重複加算せず、一時停止では表示秒数を消費しない。同じ課題の2回目へ進む。 */
        state.DodgedQ(true);state.PlayerHit(false);assert(state.successes==1&&state.counterRemaining==0);
        state.DodgedQ(true);state.PlayerHit(false);assert(state.successes==1);
        const float pauseRemaining=state.successRemaining;state.Advance(0);assert(state.successRemaining==pauseRemaining);
        finish();assert(state.step==Step::Spacing&&state.successes==1);
        state.PlayerHit(false);assert(state.successRemaining==0);
        state.DodgedQ(true);state.EnemyHit();state.PlayerHit(false);assert(state.successes==1&&state.successRemaining==0);
        state.DodgedQ(true);state.Advance(7.1f);state.PlayerHit(false);assert(state.successes==1&&state.successRemaining==0);
        state.DodgedQ(true);state.PlayerHit(false);assert(state.successes==2);
        finish();assert(state.step==Step::NormalSpacing&&state.successes==0);
        assert(state.SpacingEffectsAllowed());
        state.PlayerHit(false);state.DodgedQ(true);assert(state.successRemaining==0&&state.counterRemaining==0);
        state.EscapedNormalAttack();state.PlayerHit(true);assert(state.successRemaining==0);
        state.EnemyHit();state.PlayerHit(false);assert(state.successRemaining==0);
        state.EscapedNormalAttack();state.Advance(7.1f);state.PlayerHit(false);assert(state.successRemaining==0);
        state.EscapedNormalAttack();state.PlayerHit(false);assert(state.successes==1&&state.counterRemaining==0);
        state.EscapedNormalAttack();state.PlayerHit(false);assert(state.successes==1);
        finish();assert(state.step==Step::NormalSpacing&&state.successes==1);
        state.PlayerHit(false);assert(state.successRemaining==0);
        state.EscapedNormalAttack();state.PlayerHit(true);assert(state.successes==1&&state.successRemaining==0);
        state.EnemyHit();state.PlayerHit(false);assert(state.successes==1&&state.successRemaining==0);
        state.EscapedNormalAttack();state.Advance(7.1f);state.PlayerHit(false);assert(state.successes==1&&state.successRemaining==0);
        state.EscapedNormalAttack();state.PlayerHit(false);assert(state.successes==2);
        finish();assert(state.step==Step::Flower&&state.successes==0);
        assert(!state.SpacingEffectsAllowed()&&state.PlayerMaxHP(1)==100&&state.PlayerMaxHP(500)==500);
        state.PlayerHit(false);state.CollectedResource();assert(state.successRemaining==0);
        state.CollectedFlower();finish();assert(state.step==Step::Resource);
        assert(state.PlayerMaxHP(50)==50);
        state.PlayerHit(true);assert(state.successRemaining==0);state.CollectedResource();finish();assert(state.step==Step::Complete);
        state.Advance(60);assert(state.step==Step::Complete);
        state.Start();assert(state.step==Step::Move&&state.counterRemaining==0&&state.successRemaining==0&&!state.enteredEnemyTerritory);
        assert(!state.TerritoryDamageEnabled(true));
        /** @details （詳細）各課題からの中断・再練習は特典許可、反撃猶予、侵入記録を持ち越さない。 */
        for(Step step:{Step::Wall,Step::Territory,Step::AutoAttack,Step::Q,Step::Spacing,Step::NormalSpacing,Step::Flower,Step::Resource,Step::Complete}){
            state.step=step;state.counterRemaining=3;state.successes=1;state.Stop();assert(!state.Active()&&state.counterRemaining==0&&state.successes==0);
            state.Start();assert(state.step==Step::Move&&!state.SpacingEffectsAllowed()&&state.counterRemaining==0&&state.successes==0);
        }
        state.step=Step::NormalSpacing;state.successes=1;state.Start();assert(state.successes==0&&state.step==Step::Move);
        for(Step step:{Step::Move,Step::Wall,Step::Territory,Step::AutoAttack,Step::Q,Step::Spacing,Step::NormalSpacing,Step::Flower,Step::Resource}){
            state.step=step;assert(state.RequiredSuccesses()==(step==Step::Spacing||step==Step::NormalSpacing ? 2 : 1));
        }
        state.Stop();
        state.PlayerHit(true);assert(!state.Active()&&!state.enteredEnemyTerritory);
        assert(state.TerritoryDamageEnabled(true)&&!state.TerritoryDamageEnabled(false));
    }
    std::cout<<"Battle practice: 9 tasks, two independent spacing successes, duplicate-hit rejection, pause and progress retention, wall arrival, territory entry/return, Q dodge/counter, real normal escape/counter, healing, task-only effects/HP, timeout, skip/replay (60/120/144 fps) passed.\n";
}
