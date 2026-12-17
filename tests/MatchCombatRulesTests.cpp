/** @file
 * @brief （概要）掃引接触・移動対象・イベント順序・陣地被害を検証するテスト。
 */
#include "../gameplay/battle/MatchCombatRules.h"
#include <cassert>
#include <iostream>
#include <vector>

using namespace MatchCombat;
static void CheckClose(double actual, double expected) { assert(std::abs(actual - expected) < 0.0001); }

int main()
{
    const MatchCombat::Capsule target{Vector3(0,0,0), Vector3(0,20,0), 10};
    CheckClose(AimInside(target, Vector3(0,500,0)).y, 20);
    CheckClose(AimInside(target, Vector3(0,-500,0)).y, 0);
    float t = -1;
    assert(FirstContact(Vector3(-100,10,0), Vector3(100,10,0), 5, target, t));
    CheckClose(t, 0.425); // A fast arrow crossed the entire target in one frame.
    assert(!FirstContact(Vector3(-100,50,0), Vector3(100,50,0), 5, target, t));
    assert(FirstContact(Vector3(0,10,0), Vector3(0,10,0), 5, target, t));
    CheckClose(t, 0);
    const MatchCombat::Capsule point{Vector3(0,0,0), Vector3(0,0,0), 22};
    assert(FirstContact(Vector3(-100,0,0), Vector3(100,0,0), 5, point, t));
    CheckClose(t, 0.365); // Resource sphere represented as a zero-length capsule.

    // Contact time is invariant across frame rates, including a single long frame.
    for (float dt : {1.0f, 1.0f/30, 1.0f/60, 1.0f/144})
    {
        double time = 0;
        float x = -100;
        bool hit = false;
        for (int i = 0; i < 1000; ++i)
        {
            if (FirstContact(Vector3(x,10,0), Vector3(x + 200*dt,10,0), 5, target, t))
            { CheckClose(time + dt*t, 0.425); hit = true; break; }
            x += 200*dt; time += dt;
        }
        assert(hit);
    }
    assert(MovingContact(Vector3(-100,10,0), Vector3(100,10,0), 5,
        target, Vector3(-20,0,0), 0, 1, t));
    CheckClose(t, 105.0/220.0);

    struct Hit { double time, launchedAt; unsigned order; bool fromPlayer; };
    std::vector<Hit> hits{{0.8,0,1,true},{0.2,1,2,false},{0.4,0,3,true}};
    std::sort(hits.begin(), hits.end(), Earlier<Hit>);
    assert(!hits.front().fromPlayer); // AI wins despite player being inserted first.
    hits = {{0.2,1,1,true},{0.2,0,2,false}};
    std::sort(hits.begin(), hits.end(), Earlier<Hit>);
    assert(!hits.front().fromPlayer); // Exact contact tie: earlier launch wins.
    hits = {{0.2,0,2,true},{0.2,0,1,false}};
    std::sort(hits.begin(), hits.end(), Earlier<Hit>);
    assert(hits.front().order == 1); // Fully equal times still yield one winner.

    double next = 3;
    std::vector<double> ticks;
    TerritoryTicks(0, 2.9, next, 1, [&](double time){ ticks.push_back(time); });
    assert(ticks.empty());
    TerritoryTicks(2.9, 2.2, next, 1, [&](double time){ ticks.push_back(2.9+time); });
    assert(ticks.size() == 3); CheckClose(ticks[0],3); CheckClose(ticks[1],4); CheckClose(ticks[2],5);
    next = 0; ticks.clear();
    TerritoryTicks(0, 0.1, next, 1, [&](double time){ ticks.push_back(time); });
    assert(ticks.size() == 1); CheckClose(ticks[0],0);
    std::cout << "PASS: aim clamping, swept contacts, moving targets, frame rates, impact ordering, territory ticks\n";
}
