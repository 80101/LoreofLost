/** @file
 * @brief （概要）AIの個性倍率と行動評価の基本条件を検証するテスト。
 */
#include "../gameplay/ai/AiUtility.h"
#include <cassert>
#include <limits>
#include <iostream>

/** @brief （概要）同一状況での個性の違いと、攻撃手段の実行条件をゲーム起動なしで確認する。 */
int main()
{
    using State=AiStateMachine::State;
    AiUtility::Context c;
    c.distance=170; c.attackRange=134; c.qRange=240;
    c.enemyMoveSpeed=c.playerMoveSpeed=200;
    c.enemyHP=c.playerHP=500;
    c.canAttack=true; c.resourceActive=true;
    c.resourceDistance=300; c.playerResourceDistance=200;
    assert(AiUtility::EvaluateBehavior(c,State::Defend,AiUtility::BehaviorPreset(0)).choice==State::Attack);
    assert(AiUtility::EvaluateBehavior(c,State::Defend,AiUtility::BehaviorPreset(1)).choice==State::Resource);
    assert(AiUtility::EvaluateBehavior(c,State::Defend,AiUtility::BehaviorPreset(2)).choice==State::Defend);
    /** @details （詳細）迎撃を最大にしても、相手が遠く取得可能な資源があれば取得を選ぶ。 */
    auto intercept=AiUtility::BehaviorPreset(2);
    intercept.intercept=2.0f;
    c.distance=300;
    assert(AiUtility::EvaluateBehavior(c,State::Defend,intercept).choice==State::Resource);
    /** @details （詳細）相手が実際に発射した後、接近と発射が間に合えば一発返す。準備中とは区別する。 */
    c.distance=170; c.playerAttackCooldown=0.8f; c.enemyReleaseSeconds=0.2f;
    assert(AiUtility::CanCounter(c));
    assert(AiUtility::EvaluateBehavior(c,State::Defend,intercept).choice==State::Attack);
    c.playerAttackWindup=true;
    assert(!AiUtility::CanCounter(c));
    c.playerAttackWindup=false; c.playerAttackCooldown=0;
    /** @details （詳細）資源の攻撃動作を観測した時は、プレイヤー狙いQの価値が増える。 */
    c.canPoke=true; c.qCanHitPlayer=true; c.playerResourceDistance=100;
    const auto waiting=AiUtility::EvaluateBehavior(c,State::Defend,intercept);
    c.playerTargetsResource=true; c.playerAttackWindup=true;
    const auto contesting=AiUtility::EvaluateBehavior(c,State::Defend,intercept);
    assert(contesting.pokeScores[0]>waiting.pokeScores[0]);
    c.playerTargetsResource=false; c.playerAttackWindup=false; c.playerResourceDistance=200;
    /** @details （詳細）資源が近くにあっても、相手に届くQは旧抑制条件で候補外にしない。 */
    c.canPoke=true; c.qCanHitPlayer=true; c.resourceBlocksPoke=true;
    c.resourceDistance=100;
    auto result=AiUtility::EvaluateBehavior(c,State::Defend,AiUtility::BehaviorPreset(1));
    assert(result.pokeScores[0]>=0);
    c.canPoke=false;
    result=AiUtility::EvaluateBehavior(c,State::Defend,AiUtility::BehaviorPreset(0));
    for(float score:result.pokeScores) assert(score<0);
    /** @details （詳細）追撃倍率は下がる相手への接近だけを変更し、射程内の一発の価値を下げない。 */
    c.resourceActive=false; c.playerRetreating=true;
    auto low=AiUtility::Behavior{}; low.pursue=0.5f;
    auto high=low; high.pursue=2;
    auto a=AiUtility::EvaluateBehavior(c,State::Defend,low);
    auto b=AiUtility::EvaluateBehavior(c,State::Defend,high);
    assert(b.scores[0].value>a.scores[0].value);
    c.distance=100;
    a=AiUtility::EvaluateBehavior(c,State::Defend,low);
    b=AiUtility::EvaluateBehavior(c,State::Defend,high);
    assert(a.scores[0].value==b.scores[0].value);
    /** @details （詳細）Q使用積極性を上げても候補の有無は変えず、消費コストだけを軽くする。 */
    c.canPoke=true;
    low.qUse=0.5f; high=low; high.qUse=2;
    a=AiUtility::EvaluateBehavior(c,State::Defend,low);
    b=AiUtility::EvaluateBehavior(c,State::Defend,high);
    assert(b.pokeScores[0]>a.pokeScores[0]);
    low.qUse=std::numeric_limits<float>::quiet_NaN();
    assert(AiUtility::EvaluateBehavior(c,State::Defend,low).pokeScores[0]>=0);
    std::cout<<"PASS: personality choices, Q eligibility, pursuit and Q consumption\n";
}
