#include "SpacingSimulation.h"
#include <cstdlib>
#include <iostream>

using namespace spacing;

static void Check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
static void Advance(Simulation& sim, float seconds) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds / Simulation::Step)); ++i)
        sim.Tick();
}
static void ParkEnemy(Simulation& sim) {
    sim.intent = Intent::Retreat;
    sim.intentRemaining = 100;
    sim.aiDestination = sim.fighters[1].position;
}
int main() {
    {
        Simulation sim;
        sim.fighters[0].position = {300, 300};
        sim.fighters[1].position = {600, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        sim.Tick();
        Check(sim.attacksStarted[0] == 0, "out of range cannot start attack");
        Advance(sim, .6f);
        Check(sim.attacksStarted[0] > 0, "attack order approaches to range");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {400, 300};
        sim.fighters[1].position = {550, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        sim.Tick();
        Vec2 start = sim.fighters[0].position;
        Advance(sim, .1f);
        Check(Distance(start, sim.fighters[0].position) < .01f, "windup holds position");
        Check(sim.projectiles.empty(), "cannot shoot before windup");
        sim.Command(Order::Move, {250, 300});
        Advance(sim, .3f);
        Check(sim.fighters[0].hits == 0, "movement cancels unreleased attack");
        Check(sim.cancelled[0] == 1, "cancel recorded");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {400, 300};
        sim.fighters[1].position = {550, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .25f);
        Check(!sim.projectiles.empty(), "projectile released");
        sim.Command(Order::Move, {24, 300});
        sim.fighters[1].position = {850, 300};
        sim.aiDestination = sim.fighters[1].position;
        Advance(sim, .5f);
        Check(sim.fighters[0].hits == 1, "released projectile hits outside range");
        Check(sim.attacksStarted[0] == 1, "move cancels follow-up attacks");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {400, 300};
        sim.fighters[1].position = {550, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, 1.0f);
        Check(sim.attacksStarted[0] == 1, "full cycle prevents premature second shot");
        Advance(sim, .12f);
        Check(sim.attacksStarted[0] == 2, "next shot begins after cycle");
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.resource.active = true;
        sim.resource.generation = 1;
        sim.fighters[0].position = {400, 325};
        sim.Command(Order::Resource);
        Advance(sim, .45f);
        Check(sim.fighters[0].resources == 1, "resource can be collected");
        sim.Command(Order::Enemy);
        int attacks = sim.attacksStarted[0];
        Advance(sim, .15f);
        Check(sim.attacksStarted[0] == attacks, "resource and combat share cooldown");
        Advance(sim, 3.5f);
        Check(sim.resource.active && sim.resource.generation == 2, "resource respawns");
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.resource.active = true;
        sim.resource.generation = 1;
        sim.projectiles = {{{500, 325}, 0, 2, 1, false}, {{500, 325}, 1, 2, 1, false}};
        sim.Tick();
        Check(sim.fighters[0].resources + sim.fighters[1].resources == 1,
            "contested resource awarded exactly once");
        sim.resource.active = true;
        sim.resource.generation = 2;
        sim.projectiles = {{{500, 325}, 0, 2, 1, false}};
        sim.Tick();
        Check(sim.fighters[0].resources + sim.fighters[1].resources == 1,
            "old projectile cannot claim new resource");
    }
    {
        Simulation sim;
        sim.fighters[0].hits = sim.fighters[1].hits = 4;
        sim.projectiles = {{sim.fighters[1].position, 0, 1, 0, false},
                          {sim.fighters[0].position, 1, 0, 0, false}};
        sim.Tick();
        Check(sim.outcome == Outcome::Draw, "simultaneous fifth hits draw");
        float time = sim.time;
        Advance(sim, 1);
        Check(sim.time == time, "finished round freezes");
        sim.Reset({});
        Check(sim.outcome == Outcome::Playing && sim.fighters[0].hits == 0 &&
              sim.projectiles.empty() && sim.time == 0, "restart clears round");
    }
    {
        Simulation sim;
        sim.fighters[0].resources = 4;
        sim.resource.active = true;
        sim.projectiles = {{sim.resource.position, 0, 2, 0, false}};
        sim.Tick();
        Check(sim.outcome == Outcome::Player, "five resources win");
    }
    {
        Simulation sim;
        sim.Tick();
        Vec2 destination = sim.aiDestination;
        sim.Command(Order::Move, {24, 24});
        Advance(sim, .1f);
        Check(Distance(destination, sim.aiDestination) < .01f,
            "AI respects commitment after player changes order");
        sim.fighters[0].position = {24, 24};
        sim.intentRemaining = 0;
        sim.Tick();
        Check(sim.aiDestination.x > 200, "AI uses delayed observations rather than current position");
    }
    {
        Simulation sim;
        Advance(sim, 35);
        Check(sim.outcome == Outcome::Enemy, "idle player loses; AI cannot stall indefinitely");
    }
    std::cout << "PASS: 10 scenarios (range, windup, cancel, homing, cycle, resources, "
                 "race, victory/reset, AI delay/commitment, idle defeat)\n";
}
