/** @file
 * @brief （概要）守備敵の待機・追跡・攻撃・帰還の状態遷移とパラメータ。
 */
#include "FieldGuardianAi.h"
#include <algorithm>
#include <cmath>

void FieldGuardianAi::Sanitize(Settings& s)
{
    const Settings defaults;
    const auto clamp=[](float v,float fallback,float low,float high) { return std::isfinite(v) ? std::clamp(v,low,high) : fallback; };
    /** @details （詳細）vision・leash・arrival・repathDistanceはワールド距離、speedは毎秒のワールド距離、chaseSecondsとrepathSecondsは秒。
     * 以下の上下限は編集・不正データ補正の範囲で、索敵・帰還条件そのものの固定値ではない。
     */
    s.vision=clamp(s.vision,defaults.vision,50,1500);
    s.speed=clamp(s.speed,defaults.speed,10,500);
    s.chaseSeconds=clamp(s.chaseSeconds,defaults.chaseSeconds,0.5f,60);
    s.leash=clamp(s.leash,defaults.leash,50,2000);
    s.arrival=clamp(s.arrival,defaults.arrival,0.5f,20);
    s.repathSeconds=clamp(s.repathSeconds,defaults.repathSeconds,0.1f,3);
    s.repathDistance=clamp(s.repathDistance,defaults.repathDistance,1,200);
}

void FieldGuardianAi::Machine::Update(float dt,const Settings& s,const Context& c)
{
    if (!c.active) return;
    /** @details （詳細）帰還を最初に処理して、視界や射程に関係なく到着まで状態を固定する。
     * 確定済み攻撃が残る場合は、その終了前に待機へ戻らない。 */
    if (state==State::Return)
    {
        if (c.homeDistance<=s.arrival && !c.attackLocked)
        { state=State::Idle; elapsed=0; reason=ReturnReason::None; }
        return;
    }
    if (state==State::Idle)
    {
        if (c.playerDistance>s.vision) return;
        elapsed=0; reason=ReturnReason::None;
    }
    else elapsed+=std::max(0.0f,dt);
    /** @details （詳細）制限は攻撃状態でも評価する。攻撃前の不発で追跡時間が延び続けることを防ぐ。 */
    if (c.structureDistance>=s.leash || elapsed>=s.chaseSeconds || c.pathFailed)
    {
        state=State::Return;
        reason=c.structureDistance>=s.leash ? ReturnReason::Leash : elapsed>=s.chaseSeconds ? ReturnReason::Timeout : ReturnReason::NoPath;
        return;
    }
    state=c.playerDistance<=c.attackRange ? State::Attack : State::Chase;
}
