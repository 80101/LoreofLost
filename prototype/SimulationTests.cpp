/** @file
 * @brief （概要）試作版スペーシングのシミュレーション検証。本番ゲームの起動処理ではない。
 */
#include "SpacingSimulation.h"
#include "SettingsStore.h"
#include <chrono>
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
        Check(sim.fighters[1].hp == Fighter::MaxHp, "movement cancels unreleased attack without damage");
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
        Check(sim.fighters[1].hp == Fighter::MaxHp - 1, "released projectile damages target outside range");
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
        Check(sim.fighters[0].hp == Fighter::MaxHp && sim.fighters[1].hp == Fighter::MaxHp,
            "collecting a resource does not change either HP");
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
        sim.fighters[0].hp = sim.fighters[1].hp = 1;
        sim.projectiles = {{sim.fighters[1].position, 0, 1, 0, false},
                          {sim.fighters[0].position, 1, 0, 0, false}};
        sim.Tick();
        Check(sim.outcome == Outcome::Draw, "simultaneous fifth hits draw");
        Check(sim.fighters[0].hp == 0 && sim.fighters[1].hp == 0, "simultaneous lethal hits deplete both HP");
        float time = sim.time;
        Advance(sim, 1);
        Check(sim.time == time, "finished round freezes");
        sim.Reset({});
        Check(sim.outcome == Outcome::Playing && sim.fighters[0].hp == Fighter::MaxHp &&
              sim.fighters[1].hp == Fighter::MaxHp &&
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
    {
        Simulation sim;
        Check(!sim.InEnemyTerritory(0, {499, 300}) && sim.InEnemyTerritory(0, {501, 300}),
            "player owns left half");
        Check(sim.InEnemyTerritory(1, {499, 300}) && !sim.InEnemyTerritory(1, {501, 300}),
            "AI owns right half");
        Check(!sim.InEnemyTerritory(0, {500, 300}) && !sim.InEnemyTerritory(1, {500, 300}),
            "centre line is neutral for both actors");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {600, 300};
        sim.fighters[1].position = {750, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .25f);
        Check(std::abs(sim.fighters[0].attackCycle - 1.45f) < .001f && sim.PenaltyActive(0),
            "enemy-territory shot locks a 1.45 second cycle");
        Advance(sim, 1.1f);
        Check(sim.attacksStarted[0] == 1, "cannot fire a second attack at the home cadence");
        Advance(sim, .15f);
        Check(sim.attacksStarted[0] == 2, "second attack begins at enemy-territory cadence");
    }
    {
        for (float enemyX : {450.f, 650.f}) {
            Simulation sim;
            sim.fighters[0].position = {enemyX - 130, 300};
            sim.fighters[1].position = {enemyX, 300};
            sim.intent = Intent::Attack;
            sim.intentRemaining = 100;
            sim.aiDestination = sim.fighters[1].position;
            Advance(sim, .6f);
            Check(sim.attacksStarted[1] == 1, "AI shot started in cadence fixture");
            const float expected = enemyX < 500 ? 1.45f : 1.05f;
            Check(std::abs(sim.fighters[1].attackCycle - expected) < .001f,
                "territory timing is symmetric for AI");
        }
    }
    {
        Simulation sim;
        sim.fighters[0].position = {499, 300};
        sim.fighters[1].position = {650, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .1f);
        sim.fighters[0].position.x = 501; // Models a collision pushing the shooter over the line.
        Advance(sim, .15f);
        Check(sim.PenaltyActive(0), "release position, not attack-start position, determines penalty");
        sim.Command(Order::Move, {400, 300});
        Advance(sim, .3f);
        Check(sim.fighters[0].position.x < 500 && sim.PenaltyActive(0),
            "returning home does not erase the locked penalty");
        const float expected = 1.45f - (sim.time - sim.fighters[0].attackStartedAt);
        Check(std::abs(sim.fighters[0].cooldown - expected) < .001f, "return does not reset cooldown");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {499, 300};
        sim.fighters[1].position = {650, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .25f);
        sim.Command(Order::Move, {600, 300});
        Advance(sim, .2f);
        Check(sim.fighters[0].position.x > 500 && !sim.PenaltyActive(0) &&
            std::abs(sim.fighters[0].attackCycle - 1.05f) < .001f,
            "crossing after a home shot cannot add a penalty retroactively");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {600, 300};
        sim.fighters[1].position = {750, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .1f);
        sim.Command(Order::Stop);
        Check(sim.fighters[0].cooldown == 0 && !sim.PenaltyActive(0) && sim.projectiles.empty(),
            "cancelling before release does not incur territory penalty");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {560, 325};
        ParkEnemy(sim);
        sim.resource.active = true;
        sim.Command(Order::Resource);
        Advance(sim, .4f);
        Check(sim.fighters[0].resources == 1 && sim.PenaltyActive(0),
            "resource shots receive the same territory penalty");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {600, 300};
        sim.fighters[1].position = {750, 300};
        sim.fighters[1].hp = 1;
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .5f);
        Check(sim.outcome == Outcome::Player && sim.PenaltyActive(0) && sim.fighters[0].cooldown > .8f,
            "match point can finish inside enemy territory before the penalty expires");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {300, 300};
        sim.fighters[1].position = {430, 300};
        sim.fighters[1].cooldown = .7f;
        sim.Tick();
        Check(sim.intent == Intent::Retreat && sim.aiDestination.x > 500 && sim.fighters[1].position.x > 430,
            "AI retreats toward its own half even when away vector points elsewhere");
        Advance(sim, .8f);
        Check(sim.fighters[1].position.x > 500, "AI actually returns home");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {600, 300};
        sim.fighters[1].position = {740, 300};
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.intentRemaining = 0;
        sim.Tick();
        Check(sim.intent == Intent::Defend && sim.aiDestination.x > 500 && sim.fighters[1].windup > 0,
            "AI stands in its own territory and attacks an observed invader");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {240, 300};
        sim.fighters[1].position = {540, 300};
        sim.fighters[0].hp = 1;
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.intentRemaining = 0;
        sim.Tick();
        Check(sim.intent == Intent::Attack && sim.aiDestination.x < 500,
            "AI may pursue across border at match point");
        Advance(sim, 1.5f);
        Check(sim.outcome == Outcome::Enemy && sim.PenaltyActive(1),
            "AI also can finish a match-point attack in enemy territory");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {360, 300};
        sim.fighters[1].position = {520, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .45f); // Give the player the first hit, then keep blindly chasing.
        Check(sim.fighters[1].hp == 4 && sim.fighters[0].hp == 5, "chase fixture gives player the first hit");
        sim.intentRemaining = 0;
        Advance(sim, 25);
        std::cout << "Blind chase after first hit: YOU HP " << sim.fighters[0].hp << ", AI HP "
                  << sim.fighters[1].hp << '\n';
        Check(sim.outcome == Outcome::Enemy, "defensive AI can beat blind attack-chase despite losing first hit");
    }
    {
        for (int attacker : {0, 1}) {
            Simulation sim;
            ParkEnemy(sim);
            const int target = 1 - attacker;
            Check(sim.fighters[0].hp == 5 && sim.fighters[1].hp == 5, "both fighters start with five HP");
            for (int hit = 1; hit <= 5; ++hit) {
                sim.projectiles = {{sim.fighters[target].position, attacker, target, 0, false}};
                sim.Tick();
                Check(sim.fighters[target].hp == 5 - hit, "each hit removes one HP from target");
                Check(sim.fighters[attacker].hp == 5, "dealing damage does not change attacker's HP");
                const Outcome expected = hit < 5 ? Outcome::Playing :
                    attacker == 0 ? Outcome::Player : Outcome::Enemy;
                Check(sim.outcome == expected, "exactly the fifth hit wins for either attacker");
            }
        }
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.fighters[1].hp = 1;
        sim.projectiles = {{sim.fighters[1].position, 0, 1, 0, false},
                          {sim.fighters[1].position, 0, 1, 0, false}};
        sim.Tick();
        Check(sim.fighters[1].hp == 0 && sim.outcome == Outcome::Player, "overkill cannot make HP negative");
    }
    {
        for (int actor : {0, 1}) {
            Simulation sim;
            sim.fighters[0].position = {350, 325};
            sim.fighters[1].position = {600, 325};
            ParkEnemy(sim);
            sim.fighters[1 - actor].pokeRecovery = 2; // Stationary target; evasion has its own scenario.
            Check(sim.StartPoke(actor, sim.fighters[1 - actor].position), "either actor can cast poke");
            Advance(sim, .45f);
            Check(sim.pokeProjectiles.empty() && sim.fighters[1 - actor].hp == 5,
                "telegraph does not deal damage before release");
            Advance(sim, .5f);
            Check(sim.fighters[1 - actor].hp == 4 && sim.fighters[actor].hp == 5 &&
                sim.fighters[actor].pokesHit == 1, "straight poke hits once beyond normal range for either actor");
        }
    }
    {
        Simulation sim;
        sim.fighters[0].position = {350, 325};
        sim.fighters[1].position = {600, 325};
        ParkEnemy(sim);
        sim.StartPoke(1, sim.fighters[0].position);
        const Vec2 direction = sim.fighters[1].pokeDirection;
        sim.Command(Order::Move, {350, 425});
        Advance(sim, .95f);
        Check(Distance(direction, sim.fighters[1].pokeDirection) < .001f && sim.fighters[0].hp == 5 &&
            sim.fighters[1].pokesMissed == 1, "sideways movement dodges a fixed aim and non-homing shot");
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.fighters[0].windup = .2f;
        Check(!sim.StartPoke(0, sim.fighters[1].position), "normal windup cannot be bypassed with poke");
        sim.fighters[0].windup = 0;
        Check(!sim.StartPoke(0, sim.fighters[0].position), "zero-length aim cannot consume a cast");
        sim.settings.pokeEnabled = false;
        Check(!sim.StartPoke(0, sim.fighters[1].position), "comparison setting disables poke for both actors");
        Check(!sim.StartPoke(1, sim.fighters[0].position), "comparison setting also disables AI poke");
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        const Vec2 start = sim.fighters[0].position;
        sim.StartPoke(0, start + Vec2{0, -200});
        sim.Command(Order::Stop);
        sim.Command(Order::Move, {100, 350});
        Advance(sim, .6f);
        Check(sim.fighters[0].pokeRecovery > .7f && Distance(start, sim.fighters[0].position) < .001f,
            "move and stop cannot cancel windup or recovery commitment");
        Check(!sim.CanAttack(0) && !sim.StartPoke(0, {100, 350}), "neither attack can start during recovery");
        sim.Command(Order::Enemy);
        Advance(sim, .4f);
        Check(sim.attacksStarted[0] == 0, "queued attack waits for recovery");
        sim.Command(Order::Move, {100, 350});
        Advance(sim, .6f);
        Check(sim.fighters[0].position.x < start.x - 20, "queued movement resumes after recovery");
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.StartPoke(0, {350, 24});
        Advance(sim, 3.8f);
        Check(!sim.StartPoke(0, {350, 24}) && sim.fighters[0].pokeCooldown > 0,
            "miss retains the full four-second cooldown");
        Advance(sim, .22f);
        Check(sim.StartPoke(0, {350, 24}), "poke recharges after four seconds");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {300, 325};
        sim.fighters[1].position = {650, 325};
        ParkEnemy(sim);
        sim.resource.active = true;
        sim.StartPoke(0, {950, 325});
        Advance(sim, 1);
        Check(sim.fighters[1].hp == 5 && sim.fighters[0].pokesMissed == 1 && sim.pokeProjectiles.empty(),
            "poke expires at its maximum travel distance");
        Check(sim.resource.active && sim.fighters[0].resources == 0, "poke does not collect or destroy resources");
    }
    {
        Simulation sim;
        sim.fighters[1].position = {500, 325};
        ParkEnemy(sim);
        sim.pokeProjectiles = {{{400, 325}, {1, 0}, 300, 0}};
        sim.Tick(.2f);
        Check(sim.fighters[1].hp == 4 && sim.pokeProjectiles.empty(), "swept collision cannot skip a target");
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.StartPoke(0, sim.fighters[1].position);
        Advance(sim, .55f);
        sim.Reset({});
        Check(sim.pokeProjectiles.empty() && sim.CanPoke(0) && sim.CanPoke(1) &&
            sim.fighters[0].pokeRecovery == 0 && sim.fighters[0].pokesStarted == 0,
            "restart clears skill shots, locks, cooldowns and stats");
    }
    {
        Simulation sim;
        sim.fighters[1].position = {620, 350};
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.fighters[0].position = {350, 450};
        sim.intentRemaining = 0;
        sim.Tick();
        Check(sim.intent == Intent::Poke && sim.fighters[1].pokeWindup > 0 &&
            std::abs(sim.fighters[1].pokeDirection.y) < .001f,
            "AI aims its poke at a delayed observation, not current player position");
    }
    {
        Simulation sim;
        sim.fighters[1].position = {620, 350};
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.StartPoke(0, sim.fighters[1].position);
        Advance(sim, .1f);
        Check(sim.intent != Intent::Dodge && std::abs(sim.fighters[1].position.y - 350) < .001f,
            "AI does not react to unseen telegraph immediately");
        Advance(sim, .15f);
        Check(sim.intent == Intent::Dodge && sim.fighters[1].position.y != 350,
            "AI sidesteps after its observation delay");
        Advance(sim, .75f);
        Check(sim.fighters[1].hp == 5 && sim.fighters[0].pokesMissed == 1,
            "AI can actually evade a player poke");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {400, 325};
        sim.fighters[1].position = {650, 325};
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.intentRemaining = 0;
        sim.Tick();
        Check(sim.intent == Intent::Poke, "entering poke range baits the autonomous AI into a cast");
        sim.Command(Order::Move, {400, 405});
        Advance(sim, .55f);
        sim.Command(Order::Enemy);
        bool fired = false;
        for (int i = 0; i < 120; ++i) {
            sim.Tick();
            if (!sim.projectiles.empty() && sim.projectiles.front().owner == 0) { fired = true; break; }
        }
        Check(fired && sim.fighters[1].pokeRecovery > 0,
            "dodge then step in can release a normal shot during enemy recovery");
        sim.Command(Order::Move, {300, 450});
        Advance(sim, .7f);
        Check(sim.fighters[0].hp == 5 && sim.fighters[1].hp == 4 && sim.fighters[1].pokesMissed == 1,
            "bait, sidestep, punish and retreat earns one HP without taking damage");
        std::cout << "Bait / dodge / punish / retreat: YOU HP " << sim.fighters[0].hp
                  << ", AI HP " << sim.fighters[1].hp << '\n';
    }
    {
        Simulation sim;
        ParkEnemy(sim);
        sim.fighters[0].hp = sim.fighters[1].hp = 1;
        sim.pokeProjectiles = {{sim.fighters[1].position, {1, 0}, 300, 0}};
        sim.projectiles = {{sim.fighters[0].position, 1, 0, 0, false}};
        sim.Tick();
        Check(sim.outcome == Outcome::Draw && sim.fighters[0].hp == 0 && sim.fighters[1].hp == 0,
            "poke and normal attack lethal hits share simultaneous draw rules");
        Check(!sim.StartPoke(0, sim.fighters[1].position), "finished round cannot cast");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {499, 300};
        sim.fighters[1].position = {750, 500};
        ParkEnemy(sim);
        sim.StartPoke(0, {499, 24});
        Advance(sim, .25f);
        sim.fighters[0].position.x = 501;
        Advance(sim, .3f);
        Check(!sim.PenaltyActive(0) && sim.fighters[0].cooldown == 0,
            "poke release in enemy territory does not start a normal cooldown");
        Check(sim.fighters[0].pokeCooldown > 3.4f, "territory cannot shorten the independent skill cooldown");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {400, 325};
        sim.fighters[1].position = {650, 325};
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.StartPoke(0, sim.fighters[1].position);
        Advance(sim, 1.35f);
        Check(sim.fighters[1].hp == 5 && sim.attacksStarted[1] > 0 && sim.fighters[1].pokesStarted == 0,
            "AI dodges then steps in with a normal attack during player recovery");
        Advance(sim, .3f);
        Check(sim.fighters[0].hp == 4, "AI counterattack after a dodge actually deals damage");
    }
    {
        Simulation sim;
        Advance(sim, .6f);
        Check(sim.intent == Intent::Poke && sim.fighters[1].pokesStarted == 1,
            "default AI stops in poke range and visibly telegraphs its opening shot");
        Advance(sim, .85f);
        Check(sim.fighters[0].hp == 4, "standing still in the opening telegraph takes damage");
    }
    {
        for (int actor : {0, 1}) {
            Settings config;
            config.poke.windup = 1.2f;
            config.poke.recovery = .3f;
            config.poke.cooldown = 2.5f;
            Simulation sim(config);
            ParkEnemy(sim);
            sim.fighters[1 - actor].pokeRecovery = 5;
            sim.StartPoke(actor, sim.fighters[1 - actor].position);
            Advance(sim, 1.1f);
            Check(sim.pokeProjectiles.empty() && sim.fighters[actor].pokeWindup > 0,
                "custom windup delays release for either actor");
            Advance(sim, .2f);
            Check(sim.fighters[actor].pokeRecovery > .15f && sim.fighters[actor].pokeRecovery <= .3f,
                "custom recovery begins on release for either actor");
            Advance(sim, .3f);
            Check(sim.fighters[actor].pokeRecovery == 0 && sim.fighters[actor].pokeCooldown > .8f,
                "custom recovery and skill cooldown remain independent");
        }
    }
    {
        for (float range : {200.f, 450.f}) {
            Settings config;
            config.poke.range = range;
            config.poke.speed = 1000;
            config.poke.windup = .05f;
            Simulation sim(config);
            sim.fighters[0].position = {300, 325};
            sim.fighters[1].position = {700, 325};
            sim.fighters[1].pokeRecovery = 2;
            ParkEnemy(sim);
            sim.StartPoke(0, sim.fighters[1].position);
            Advance(sim, .55f);
            Check(sim.fighters[1].hp == (range > 400 ? 4 : 5),
                "configured range controls whether the shot can reach a distant target");
        }
        Settings config;
        config.poke.speed = 200;
        Simulation sim(config);
        ParkEnemy(sim);
        sim.pokeProjectiles = {{{300, 400}, {1, 0}, 450, 0}};
        sim.Tick(.1f);
        Check(sim.pokeProjectiles.size() == 1 && std::abs(sim.pokeProjectiles[0].position.x - 320) < .001f,
            "configured projectile speed controls travel distance");
    }
    {
        for (float radius : {3.f, 20.f}) {
            Settings config;
            config.poke.radius = radius;
            Simulation sim(config);
            sim.fighters[1].position = {500, 350};
            ParkEnemy(sim);
            sim.pokeProjectiles = {{{400, 325}, {1, 0}, 300, 0}};
            sim.Tick(.2f);
            Check(sim.fighters[1].hp == (radius == 3 ? 5 : 4), "configured width changes the hit region");
        }
    }
    {
        Settings config;
        config.poke.telegraphVisible = false;
        config.poke.projectileVisible = false;
        Simulation sim(config);
        sim.fighters[1].position = {620, 350};
        ParkEnemy(sim);
        Advance(sim, .25f);
        sim.StartPoke(0, sim.fighters[1].position);
        Advance(sim, .3f);
        Check(sim.intent != Intent::Dodge, "AI cannot dodge by reading a hidden telegraph");
        Advance(sim, .7f);
        Check(sim.fighters[1].hp == 4 && sim.fighters[0].pokesHit == 1,
            "invisible projectile still moves, collides and deals damage");
    }
    {
        Settings config;
        config.poke.windup = .05f;
        config.poke.recovery = 0;
        config.poke.cooldown = .5f;
        Simulation sim(config);
        ParkEnemy(sim);
        const Vec2 start = sim.fighters[0].position;
        sim.StartPoke(0, {350, 24});
        sim.Command(Order::Move, {100, 350});
        Advance(sim, .1f);
        Check(sim.fighters[0].pokeRecovery == 0 && sim.fighters[0].position.x < start.x,
            "zero recovery allows movement immediately after release");
        Advance(sim, .5f);
        Check(sim.fighters[0].pokeCooldown == 0 && sim.CanPoke(0) && sim.CanAttack(0),
            "skill recharge and normal attack readiness are independent");
    }
    {
        Settings config;
        config.poke.windup = 2;
        config.poke.cooldown = .5f;
        config.poke.recovery = 0;
        Simulation sim(config);
        ParkEnemy(sim);
        sim.StartPoke(0, {350, 24});
        Advance(sim, 1);
        Check(sim.fighters[0].pokeCooldown == 0 && !sim.CanPoke(0),
            "long windup still locks actions after a short cooldown expires");
        sim.Reset({});
        Check(sim.settings.poke.windup == .5f && sim.settings.poke.recovery == .9f &&
            sim.settings.poke.cooldown == 4 && sim.settings.poke.telegraphVisible && sim.CanPoke(0),
            "default reset restores all skill settings and clears active casts");
    }
    {
        for (float range : {140.f, 500.f}) {
            Settings config;
            config.poke.range = range;
            Simulation sim(config);
            sim.fighters[0].position = {430, 325};
            sim.fighters[1].position = {430 + range * .8f, 325};
            ParkEnemy(sim);
            Advance(sim, .25f);
            sim.intentRemaining = 0;
            sim.Tick();
            Check(sim.intent == Intent::Poke && sim.fighters[1].pokeWindup > 0,
                "AI uses both short and long configured skill ranges");
        }
    }
    {
        SavedSettings saved;
        auto& s = saved.combat;
        s.range = 211.75f; s.speed = 290; s.cycle = .87f; s.windup = .31f;
        s.reaction = .33f; s.commitment = .67f; s.resourceInterval = 4.25f;
        s.pokeEnabled = false;
        s.poke = {false, false, 1.37f, 0.f, 7.25f, 420, 1250, 21};
        saved.ranges = false; saved.intentions = false; saved.slow = true;
        std::ostringstream encoded;
        Check(WriteSettings(encoded, saved), "serialize settings");
        SavedSettings loaded;
        std::istringstream input(encoded.str());
        Check(ReadSettings(input, loaded), "load all combat and display settings");
        std::ostringstream roundtrip;
        WriteSettings(roundtrip, loaded);
        Check(encoded.str() == roundtrip.str(), "all settings round-trip without losing float precision or flags");
        Simulation sim(loaded.combat);
        Check(sim.settings.poke.windup == 1.37f && sim.settings.range == 211.75f && !sim.settings.pokeEnabled,
            "new simulation starts with restored settings");
    }
    {
        std::ostringstream encoded;
        WriteSettings(encoded, {});
        const std::string valid = encoded.str();
        std::vector<std::string> invalid = {"", valid.substr(0, valid.size() / 2), valid + "range=200\n"};
        for (const auto& replacement : std::vector<std::pair<std::string, std::string>>{
            {"version=2", "version=99"}, {"range=185", "range=nan"},
            {"range=185", "range=9999"}, {"range=185", "range=185garbage"},
            {"poke_enabled=1", "poke_enabled=2"}}) {
            std::string broken = valid;
            broken.replace(broken.find(replacement.first), replacement.first.size(), replacement.second);
            invalid.push_back(broken);
        }
        for (const auto& broken : invalid) {
            SavedSettings loaded;
            loaded.combat.range = 222;
            std::istringstream input(broken);
            Check(!ReadSettings(input, loaded) && loaded.combat.range == 222,
                "corrupt or incomplete file cannot partially replace existing settings");
        }
        SavedSettings loaded;
        std::istringstream extended(valid + "future_option=unused\n");
        Check(ReadSettings(extended, loaded), "unknown settings keys are harmless");
    }
    {
        const auto folder = std::filesystem::current_path() / ("spacing-settings-test-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Check(std::filesystem::create_directory(folder), "create isolated settings test directory");
        const auto path = folder / L"設定.ini";
        SavedSettings loaded;
        Check(LoadSettings(path, loaded) == SettingsLoad::Missing, "first launch handles absent file");
        SavedSettings saved;
        saved.combat.poke.windup = 1.5f;
        saved.slow = true;
        Check(SaveSettings(path, saved), "save settings to disk");
        Check(LoadSettings(path, loaded) == SettingsLoad::Loaded && loaded.combat.poke.windup == 1.5f && loaded.slow,
            "fresh read restores persisted settings");
        saved.combat.poke.radius = -1;
        Check(!SaveSettings(path, saved) && LoadSettings(path, loaded) == SettingsLoad::Loaded &&
            loaded.combat.poke.windup == 1.5f, "failed validation preserves the previous save");
        Check(SaveSettings(path, {}) && LoadSettings(path, loaded) == SettingsLoad::Loaded &&
            loaded.combat.poke.windup == .5f && !loaded.slow, "reset to defaults replaces the saved settings");
        const auto blocked = folder / "blocked.ini";
        Check(std::filesystem::create_directory(blocked), "create blocked destination fixture");
        Check(!SaveSettings(blocked, {}), "unwritable destination is reported instead of claiming success");
        std::filesystem::remove(blocked);
        std::filesystem::remove(path);
        Check(std::filesystem::is_empty(folder), "save leaves no temporary files behind");
        std::filesystem::remove(folder);
    }
    {
        Settings config;
        config.territoryGrace = 1;
        config.territoryDamageInterval = .5f;
        Simulation sim(config);
        sim.fighters[0].position = {600, 200};
        sim.fighters[1].position = {400, 500};
        for (auto& f : sim.fighters) f.pokeRecovery = 100;
        Advance(sim, .9f);
        Check(sim.fighters[0].hp == 5 && sim.fighters[1].hp == 5, "territory grace protects both actors initially");
        Advance(sim, .12f);
        Check(sim.fighters[0].hp == 4 && sim.fighters[1].hp == 4, "first territory tick deals one HP symmetrically");
        Advance(sim, .35f);
        Check(sim.fighters[0].hp == 4, "no extra damage before the configured repeat interval");
        Advance(sim, .15f);
        Check(sim.fighters[0].hp == 3 && sim.fighters[1].hp == 3, "continued invasion repeats damage on schedule");
    }
    {
        Settings config;
        config.territoryGrace = 1;
        Simulation sim(config);
        ParkEnemy(sim);
        sim.fighters[0].position = {600, 200};
        Advance(sim, .8f);
        sim.fighters[0].position.x = 500;
        sim.Tick();
        Check(sim.fighters[0].enemyTerritoryTime == 0, "centre line resets invasion time");
        sim.fighters[0].position.x = 600;
        Advance(sim, .8f);
        Check(sim.fighters[0].hp == 5, "reentry receives a fresh grace period");
        Advance(sim, .25f);
        sim.fighters[0].position.x = 400;
        sim.Tick();
        Check(sim.fighters[0].hp == 4 && sim.fighters[0].territoryDamageTicks == 0,
            "returning home resets damage schedule but never heals HP");
        sim.Reset(config);
        Check(sim.fighters[0].enemyTerritoryTime == 0 && sim.fighters[0].hp == 5, "restart clears invasion state");
    }
    {
        for (bool both : {false, true}) {
            Settings config;
            config.territoryGrace = .5f;
            Simulation sim(config);
            sim.fighters[0].position = {600, 200};
            sim.fighters[1].position = {both ? 400.f : 700.f, 500};
            for (auto& f : sim.fighters) { f.pokeRecovery = 100; f.hp = 1; }
            Advance(sim, .55f);
            Check(sim.outcome == (both ? Outcome::Draw : Outcome::Enemy),
                "territory damage can end a round, including simultaneous deaths");
            Check(sim.fighters[0].hp == 0 && sim.fighters[0].territoryFatal,
                "territory defeat is recorded without negative HP");
        }
    }
    {
        Settings config;
        config.territoryDamageEnabled = false;
        Simulation sim(config);
        sim.fighters[0].position = {600, 200};
        sim.fighters[1].position = {400, 500};
        for (auto& f : sim.fighters) f.pokeRecovery = 100;
        Advance(sim, 8);
        Check(sim.fighters[0].hp == 5 && sim.fighters[1].hp == 5 && sim.fighters[0].enemyTerritoryTime == 0,
            "comparison toggle disables invasion damage and timers");
    }
    {
        SavedSettings saved;
        saved.combat.poke.recovery = .3f;
        saved.combat.territoryGrace = 4.5f;
        saved.combat.territoryDamageInterval = .75f;
        saved.combat.territoryDamageEnabled = false;
        std::ostringstream encoded;
        WriteSettings(encoded, saved);
        SavedSettings loaded;
        std::istringstream current(encoded.str());
        Check(ReadSettings(current, loaded) && loaded.combat.territoryGrace == 4.5f &&
            loaded.combat.territoryDamageInterval == .75f && !loaded.combat.territoryDamageEnabled,
            "territory tuning persists with other settings");
        std::istringstream source(encoded.str());
        std::string line, legacy;
        while (std::getline(source, line)) {
            if (line.starts_with("territory_")) continue;
            legacy += (line == "version=2" ? "version=1" : line) + '\n';
        }
        std::istringstream old(legacy);
        Check(ReadSettings(old, loaded) && loaded.combat.poke.recovery == .3f &&
            loaded.combat.territoryGrace == 3 && loaded.combat.territoryDamageInterval == 1 &&
            loaded.combat.territoryDamageEnabled, "legacy saves retain previous tuning and get territory defaults");
        legacy.replace(0, std::string("version=1").size(), "version=2");
        std::istringstream incomplete(legacy);
        Check(!ReadSettings(incomplete, loaded), "new format still rejects missing territory fields");
    }
    {
        Settings config;
        config.territoryGrace = 1;
        Simulation sim(config);
        sim.fighters[0].position = {300, 500};
        sim.fighters[0].hp = 1;
        sim.fighters[1].position = {480, 500};
        sim.fighters[1].enemyTerritoryTime = .9f;
        sim.intent = Intent::Attack;
        sim.intentRemaining = 100;
        sim.Tick();
        Check(sim.intent == Intent::Retreat && sim.aiDestination.x > 500,
            "AI interrupts a chase to escape imminent territory damage");
        Advance(sim, .2f);
        Check(sim.fighters[1].position.x > 500 && sim.fighters[1].hp == 5,
            "AI returns home before damage when escape is possible");
    }
    {
        Settings config;
        config.territoryGrace = .5f;
        Simulation sim(config);
        sim.fighters[0].position = {600, 300};
        sim.fighters[1].position = {750, 300};
        sim.fighters[1].hp = 1;
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        Advance(sim, .6f);
        Check(sim.outcome == Outcome::Player && sim.fighters[0].hp == 5,
            "match point can finish inside enemy territory before the first damage tick");
    }
    {
        for (int actor = 0; actor < 2; ++actor) {
            Settings config;
            config.poke.windup = .1f;
            config.poke.recovery = .3f;
            Simulation sim(config);
            ParkEnemy(sim);
            auto& f = sim.fighters[actor];
            f.cooldown = .8f;
            f.attackCycle = 1.45f;
            f.attackStartedAt = - .65f;
            f.territoryPenalty = true;
            f.windup = .02f;
            Check(!sim.StartPoke(actor, {500, 24}), "both actors cannot Q during AA windup");
            f.windup = 0;
            Check(sim.StartPoke(actor, {500, 24}), "both actors can Q during AA cooldown");
            Check(f.cooldown == .8f && f.attackStartedAt == -.65f && f.territoryPenalty,
                "Q start preserves normal attack timing and penalty");
            Check(!sim.CanAttack(actor), "Q windup locks AA");
            Advance(sim, .2f);
            Check(std::abs(f.cooldown - (.8f - sim.time)) < .001f &&
                f.attackCycle == 1.45f && f.territoryPenalty && f.attackStartedAt == -.65f,
                "Q release only permits normal cooldown to tick naturally");
            Check(f.pokeRecovery > 0 && !sim.CanAttack(actor), "Q recovery locks AA");
            Advance(sim, .3f);
            Check(f.pokeRecovery == 0 && !sim.CanAttack(actor), "AA still waits for its own cooldown");
            Advance(sim, .4f);
            Check(sim.CanAttack(actor) && !sim.CanPoke(actor), "AA ready while Q is still recharging");
        }
    }
    {
        Settings config;
        config.poke.windup = .1f;
        config.poke.recovery = .3f;
        Simulation sim(config);
        sim.fighters[0].position = {400, 300};
        sim.fighters[1].position = {550, 300};
        ParkEnemy(sim);
        sim.Command(Order::Enemy);
        sim.Tick();
        Check(!sim.StartPoke(0, {400, 24}), "actual AA windup rejects Q");
        Advance(sim, .23f);
        Check(sim.StartPoke(0, {400, 24}), "Q accepted immediately after AA release");
        sim.Command(Order::Enemy);
        Advance(sim, .5f);
        Check(sim.attacksStarted[0] == 1, "queued AA cannot bypass original cooldown");
        Advance(sim, .4f);
        Check(sim.attacksStarted[0] == 2, "queued AA resumes without Q adding cooldown");
    }
    {
        Simulation sim;
        sim.fighters[0].position = {400, 300};
        sim.fighters[1].position = {650, 300};
        ParkEnemy(sim);
        Advance(sim, .25f); // Let the delayed observation see the test positions.
        sim.intentRemaining = 0;
        sim.fighters[1].cooldown = .8f;
        sim.Tick();
        Check(sim.fighters[1].pokeWindup > 0 && sim.fighters[1].cooldown > .7f,
            "autonomous AI can choose Q during normal attack cooldown");
    }
    std::cout << "PASS: 59 scenarios (normal combat, territory, HP, telegraph, fixed aim, dodge, "
                 "recovery, cooldown, straight collision, AI decisions, bait and punish)\n";
}
