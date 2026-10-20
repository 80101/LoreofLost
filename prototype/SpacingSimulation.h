#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <string>
#include <vector>

namespace spacing {

struct Vec2 {
    float x = 0, y = 0;
    Vec2 operator+(Vec2 b) const { return {x + b.x, y + b.y}; }
    Vec2 operator-(Vec2 b) const { return {x - b.x, y - b.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
};
inline float Length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline float Distance(Vec2 a, Vec2 b) { return Length(a - b); }
inline Vec2 Unit(Vec2 v) { float n = Length(v); return n > 0.001f ? v * (1.f / n) : Vec2{1, 0}; }
inline Vec2 ClampPosition(Vec2 p) {
    return {std::clamp(p.x, 24.f, 976.f), std::clamp(p.y, 24.f, 626.f)};
}

struct Settings {
    float range = 185.f;
    float speed = 245.f;
    float cycle = 1.05f;       // Time between attack starts, including windup.
    float windup = 0.22f;
    float reaction = 0.20f;    // AI sees a delayed observation, not player input.
    float commitment = 0.45f;
    float resourceInterval = 3.5f;
};

enum class Order { Stop, Move, Enemy, Resource };
enum class Intent { Attack, Retreat, Resource };
enum class Outcome { Playing, Player, Enemy, Draw };

struct Fighter {
    Vec2 position, destination, facing{1, 0};
    Order order = Order::Stop;
    float cooldown = 0, windup = 0, flash = 0;
    int target = -1, resourceGeneration = 0;
    int hits = 0, resources = 0, punishes = 0;
};
struct Resource {
    Vec2 position{500, 325};
    bool active = false;
    float timer = 2.5f;
    int generation = 0;
};
struct Projectile {
    Vec2 position;
    int owner = 0, target = 0, generation = 0;
    bool punish = false;
};
struct Event {
    float time = 0;
    int owner = -1;
    std::string text;
};
struct Effect {
    Vec2 position;
    float life = 0.7f;
    int owner = 0;
    std::string text;
};
struct Observation {
    float time = 0;
    Vec2 player;
    float playerCooldown = 0;
    Resource resource;
};

class Simulation {
public:
    static constexpr float Step = 1.f / 120.f;
    Settings settings;
    std::array<Fighter, 2> fighters;
    Resource resource;
    std::vector<Projectile> projectiles;
    std::deque<Event> events;
    std::vector<Effect> effects;
    Intent intent = Intent::Resource;
    Outcome outcome = Outcome::Playing;
    std::string reason;
    std::string resultReason;
    float time = 0, intentRemaining = 0;
    Vec2 aiDestination;
    int attacksStarted[2]{};
    int cancelled[2]{};

    explicit Simulation(Settings config = {}) { Reset(config); }

    void Reset(Settings config) {
        settings = config;
        settings.windup = std::min(settings.windup, settings.cycle - .05f);
        fighters = {};
        fighters[0].position = fighters[0].destination = {350, 350};
        fighters[1].position = fighters[1].destination = {650, 300};
        fighters[1].facing = {-1, 0};
        resource = {};
        projectiles.clear();
        effects.clear();
        events.clear();
        history.clear();
        time = 0;
        intentRemaining = 0;
        outcome = Outcome::Playing;
        intent = Intent::Resource;
        reason = "資源の出現を待っている";
        resultReason.clear();
        attacksStarted[0] = attacksStarted[1] = 0;
        cancelled[0] = cancelled[1] = 0;
        aiDestination = fighters[1].position;
        history.push_back({0, fighters[0].position, 0, resource});
        Log(-1, "5ヒット または 資源5個で勝利");
    }

    bool InRange(Vec2 a, Vec2 b) const { return Distance(a, b) <= settings.range; }

    void Command(Order order, Vec2 destination = {}) {
        if (outcome != Outcome::Playing) return;
        Fighter& p = fighters[0];
        // Repeated move/stop input cancels a windup; a repeated attack order does not.
        if (order == Order::Move || order == Order::Stop || order != p.order) Cancel(0);
        p.order = order;
        if (order == Order::Move) p.destination = ClampPosition(destination);
        if (order == Order::Stop) p.destination = p.position;
    }

    // Fixed-step API, shared by the native client and deterministic tests.
    void Tick(float dt = Step) {
        if (outcome != Outcome::Playing || dt <= 0) return;
        time += dt;
        for (auto& f : fighters) {
            f.cooldown = std::max(0.f, f.cooldown - dt);
            f.flash = std::max(0.f, f.flash - dt);
        }
        for (auto& effect : effects) effect.life -= dt;
        effects.erase(std::remove_if(effects.begin(), effects.end(),
            [](const Effect& e) { return e.life <= 0; }), effects.end());
        if (!resource.active) {
            resource.timer = std::max(0.f, resource.timer - dt);
            if (resource.timer <= 0) {
                resource.active = true;
                ++resource.generation;
                Log(-1, "資源が出現");
            }
        }
        history.push_back({time, fighters[0].position, fighters[0].cooldown, resource});
        while (history.size() > 1 && history[1].time <= time - settings.reaction)
            history.pop_front();
        const Observation observed = history.front();
        UpdateAI(observed, dt);
        UpdateFighter(0, dt, observed);
        UpdateFighter(1, dt, observed);
        SeparateBodies();
        UpdateProjectiles(dt);
        const bool playerWon = fighters[0].hits >= 5 || fighters[0].resources >= 5;
        const bool enemyWon = fighters[1].hits >= 5 || fighters[1].resources >= 5;
        if (playerWon || enemyWon) {
            outcome = playerWon && enemyWon ? Outcome::Draw : playerWon ? Outcome::Player : Outcome::Enemy;
            const Fighter& winner = fighters[playerWon ? 0 : 1];
            resultReason = outcome == Outcome::Draw ? "同時に勝利条件を達成" :
                winner.hits >= 5 ? "通常攻撃を5発当てた" : "資源を5個獲得した";
            projectiles.clear();
        }
    }

private:
    std::deque<Observation> history;

    void Log(int owner, const std::string& text) {
        events.push_front({time, owner, text});
        if (events.size() > 6) events.pop_back();
    }
    void Cancel(int actor) {
        Fighter& f = fighters[actor];
        if (f.windup > 0) {
            f.windup = 0;
            f.cooldown = 0; // No projectile was released; no full attack cycle is spent.
            f.target = -1;
            ++cancelled[actor];
        }
    }
    void Move(Fighter& f, Vec2 target, float dt) {
        Vec2 delta = target - f.position;
        float distance = Length(delta);
        if (distance > 1) {
            f.facing = Unit(delta);
            f.position = ClampPosition(f.position + f.facing * std::min(distance, settings.speed * dt));
        }
    }
    void StartAttack(int actor, int target) {
        Fighter& f = fighters[actor];
        Vec2 targetPosition = target == 2 ? resource.position : fighters[target].position;
        if (f.windup > 0 || f.cooldown > 0 || !InRange(f.position, targetPosition)) return;
        if (target == 2 && !resource.active) return;
        f.facing = Unit(targetPosition - f.position);
        f.target = target;
        f.resourceGeneration = resource.generation;
        f.windup = settings.windup;
        f.cooldown = settings.cycle;
        ++attacksStarted[actor];
    }
    void UpdateAI(const Observation& observed, float dt) {
        Fighter& enemy = fighters[1];
        intentRemaining = std::max(0.f, intentRemaining - dt);
        // Once an attack starts the enemy cannot instantly change its mind.
        if (intentRemaining > 0 || enemy.windup > 0) return;
        Intent next;
        const float distance = Distance(enemy.position, observed.player);
        if (enemy.cooldown > 0.12f) {
            next = Intent::Retreat;
            reason = "自分の攻撃待ち。撃ち返されたくない";
        } else if (observed.playerCooldown > .38f && distance < settings.range + 110) {
            next = Intent::Attack;
            reason = "あなたの攻撃待ちに一発入れたい";
        } else if (observed.resource.active || observed.resource.timer < 1.1f) {
            next = Intent::Resource;
            reason = observed.resource.active ? "資源を取って勝利に近づきたい" : "次の資源を取れる位置へ進みたい";
            // A nearby ready opponent is a real threat, so don't blindly farm.
            if (distance < settings.range * .84f && observed.playerCooldown < .2f) {
                next = Intent::Attack;
                reason = "近づいてきたあなたに撃ち返したい";
            }
        } else {
            next = Intent::Attack;
            reason = "射程ぎりぎりまで近づいて一発当てたい";
        }
        intent = next;
        intentRemaining = settings.commitment;
        if (intent == Intent::Retreat) {
            const Vec2 away = Unit(enemy.position - observed.player);
            aiDestination = ClampPosition(enemy.position + away * 120);
            // At a wall, retreat tangentially instead of running into the boundary.
            if (Distance(aiDestination, enemy.position) < 35)
                aiDestination = ClampPosition(enemy.position + Vec2{-away.y, away.x} * 110);
        } else if (intent == Intent::Resource) {
            const Vec2 away = Unit(enemy.position - observed.resource.position);
            aiDestination = ClampPosition(observed.resource.position + away * (settings.range * .68f));
        } else {
            aiDestination = ClampPosition(observed.player +
                Unit(enemy.position - observed.player) * (settings.range - 16));
        }
    }
    void UpdateFighter(int actor, float dt, const Observation& observed) {
        Fighter& f = fighters[actor];
        if (f.windup > 0) {
            f.windup = std::max(0.f, f.windup - dt);
            if (f.windup <= 0) {
                if (f.target != 2 || (resource.active && resource.generation == f.resourceGeneration)) {
                    // Target is locked at attack start. A released shot always follows it.
                    projectiles.push_back({f.position, actor, f.target, f.resourceGeneration,
                        f.target != 2 && fighters[1 - actor].cooldown > .3f});
                } else {
                    f.cooldown = 0;
                }
                f.target = -1;
            }
            return;
        }
        if (actor == 0) {
            if (f.order == Order::Move) {
                Move(f, f.destination, dt);
                if (Distance(f.position, f.destination) < 1) f.order = Order::Stop;
            } else if (f.order == Order::Enemy || f.order == Order::Resource) {
                const int target = f.order == Order::Enemy ? 1 : 2;
                if (target == 2 && !resource.active) {
                    f.order = Order::Stop;
                    return;
                }
                Vec2 targetPosition = target == 2 ? resource.position : fighters[1].position;
                if (InRange(f.position, targetPosition)) StartAttack(0, target);
                else Move(f, targetPosition, dt);
            }
        } else {
            if (intent == Intent::Attack && InRange(f.position, observed.player)) {
                StartAttack(1, 0);
            } else if (intent == Intent::Resource && observed.resource.active &&
                observed.resource.generation == resource.generation &&
                InRange(f.position, observed.resource.position)) {
                StartAttack(1, 2);
            }
            if (f.windup <= 0) Move(f, aiDestination, dt);
        }
    }
    void SeparateBodies() {
        Vec2 delta = fighters[1].position - fighters[0].position;
        float distance = Length(delta);
        if (distance < 30) {
            Vec2 offset = Unit(delta) * ((30 - distance) * .5f);
            fighters[0].position = ClampPosition(fighters[0].position - offset);
            fighters[1].position = ClampPosition(fighters[1].position + offset);
        }
    }
    void UpdateProjectiles(float dt) {
        struct Impact { Projectile projectile; float at; };
        std::vector<Impact> impacts;
        std::vector<Projectile> flying;
        for (auto shot : projectiles) {
            if (shot.target == 2 && (!resource.active || resource.generation != shot.generation)) continue;
            Vec2 target = shot.target == 2 ? resource.position : fighters[shot.target].position;
            float distance = Distance(shot.position, target);
            constexpr float speed = 850;
            if (distance <= speed * dt + 12) {
                impacts.push_back({shot, std::max(0.f, distance - 12) / speed});
            } else {
                shot.position = shot.position + Unit(target - shot.position) * speed * dt;
                flying.push_back(shot);
            }
        }
        // Race to a resource is decided by arrival time, not actor update order.
        std::stable_sort(impacts.begin(), impacts.end(),
            [](const Impact& a, const Impact& b) { return a.at < b.at; });
        for (const auto& impact : impacts) {
            const auto& shot = impact.projectile;
            Fighter& owner = fighters[shot.owner];
            if (shot.target == 2) {
                if (!resource.active || resource.generation != shot.generation) continue;
                ++owner.resources;
                effects.push_back({resource.position, .85f, shot.owner, "資源 +1"});
                Log(shot.owner, "資源を獲得");
                resource.active = false;
                resource.timer = settings.resourceInterval;
                constexpr Vec2 positions[] = {{500, 325}, {475, 245}, {525, 405}, {510, 290}};
                resource.position = positions[resource.generation % 4];
            } else {
                ++owner.hits;
                if (shot.punish) ++owner.punishes;
                fighters[shot.target].flash = .22f;
                effects.push_back({fighters[shot.target].position, .7f, shot.owner,
                    shot.punish ? "差し込み +1" : "HIT +1"});
                Log(shot.owner, shot.punish ? "攻撃待ちに差し込み！" : "通常攻撃が命中");
            }
        }
        projectiles = std::move(flying);
    }
};
}
