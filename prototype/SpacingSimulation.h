/** @file
 * @brief （概要）試作版スペーシングの状態・時間・行動のシミュレーション。本番の対戦実装とは別。
 */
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
inline float Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float SegmentDistance(Vec2 point, Vec2 start, Vec2 end) {
    const Vec2 delta = end - start;
    const float lengthSq = Dot(delta, delta);
    const float t = lengthSq > .001f ? std::clamp(Dot(point - start, delta) / lengthSq, 0.f, 1.f) : 0.f;
    return Distance(point, start + delta * t);
}
inline Vec2 ClampPosition(Vec2 p) {
    return {std::clamp(p.x, 24.f, 976.f), std::clamp(p.y, 24.f, 626.f)};
}

struct PokeSettings {
    bool telegraphVisible = true;
    bool projectileVisible = true;
    float windup = .5f;
    float recovery = .9f;
    float cooldown = 4.f;
    float range = 300.f;
    float speed = 700.f;
    float radius = 12.f;
};
struct Settings {
    float range = 185.f;
    float speed = 245.f;
    float cycle = 1.05f;       // Time between attack starts, including windup.
    float windup = 0.22f;
    float reaction = 0.20f;    // AI sees a delayed observation, not player input.
    float commitment = 0.45f;
    float resourceInterval = 3.5f;
    bool pokeEnabled = true;
    PokeSettings poke;
    bool territoryDamageEnabled = true;
    float territoryGrace = 3.f;
    float territoryDamageInterval = 1.f;
};

enum class Order { Stop, Move, Enemy, Resource };
enum class Intent { Attack, Retreat, Resource, Defend, Poke, Dodge };
enum class Outcome { Playing, Player, Enemy, Draw };

struct Fighter {
    static constexpr int MaxHp = 5;
    Vec2 position, destination, facing{1, 0};
    Order order = Order::Stop;
    float cooldown = 0, windup = 0, flash = 0;
    float attackCycle = 1.05f, attackStartedAt = 0;
    bool territoryPenalty = false;
    int target = -1, resourceGeneration = 0;
    int hp = MaxHp, resources = 0, punishes = 0;
    Vec2 pokeDirection{1, 0};
    float pokeCooldown = 0, pokeWindup = 0, pokeRecovery = 0;
    int pokesStarted = 0, pokesHit = 0, pokesMissed = 0;
    float enemyTerritoryTime = 0;
    int territoryDamageTicks = 0;
    bool territoryFatal = false;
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
struct PokeProjectile {
    Vec2 position, direction;
    float remaining = 0;
    int owner = 0;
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
    Vec2 pokeDirection;
    float pokeWindup = 0, pokeRecovery = 0;
    int pokeId = 0;
};

class Simulation {
public:
    static constexpr float Step = 1.f / 120.f;
    static constexpr float Midline = 500.f;
    static constexpr float EnemyTerritoryCycle = 1.45f;
    static constexpr float BodyRadius = 15.f;
    Settings settings;
    std::array<Fighter, 2> fighters;
    Resource resource;
    std::vector<Projectile> projectiles;
    std::vector<PokeProjectile> pokeProjectiles;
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
        settings.territoryGrace = std::clamp(settings.territoryGrace, .5f, 10.f);
        settings.territoryDamageInterval = std::clamp(settings.territoryDamageInterval, .25f, 5.f);
        settings.cycle = std::clamp(settings.cycle, .65f, 1.4f);
        settings.windup = std::min(settings.windup, settings.cycle - .05f);
        settings.poke.windup = std::clamp(settings.poke.windup, .05f, 2.f);
        settings.poke.recovery = std::clamp(settings.poke.recovery, 0.f, 3.f);
        settings.poke.cooldown = std::clamp(settings.poke.cooldown, .5f, 10.f);
        settings.poke.range = std::clamp(settings.poke.range, 100.f, 600.f);
        settings.poke.speed = std::clamp(settings.poke.speed, 100.f, 1800.f);
        settings.poke.radius = std::clamp(settings.poke.radius, 3.f, 45.f);
        fighters = {};
        for (auto& f : fighters) f.attackCycle = settings.cycle;
        fighters[0].position = fighters[0].destination = {350, 350};
        fighters[1].position = fighters[1].destination = {650, 300};
        fighters[1].facing = {-1, 0};
        resource = {};
        projectiles.clear();
        pokeProjectiles.clear();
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
        lastDodgedPoke = 0;
        Observe();
        Log(-1, "相手のHPを0にするか、資源5個で勝利");
    }

    bool InRange(Vec2 a, Vec2 b) const { return Distance(a, b) <= settings.range; }
    // The zero-width centre line itself is neutral for both actors.
    bool InEnemyTerritory(int actor, Vec2 position) const {
        return actor == 0 ? position.x > Midline : position.x < Midline;
    }
    float CycleAt(int actor, Vec2 position) const {
        return InEnemyTerritory(actor, position) ? EnemyTerritoryCycle : settings.cycle;
    }
    bool PenaltyActive(int actor) const {
        const auto& f = fighters[actor];
        return f.territoryPenalty && f.cooldown > 0 && f.windup <= 0;
    }
    float TerritoryDamageIn(int actor) const {
        const auto& f = fighters[actor];
        return std::max(0.f, settings.territoryGrace + f.territoryDamageTicks * settings.territoryDamageInterval -
            f.enemyTerritoryTime);
    }
    bool ActionLocked(int actor) const {
        const auto& f = fighters[actor];
        return f.pokeWindup > 0 || f.pokeRecovery > 0;
    }
    bool CanAttack(int actor) const {
        const auto& f = fighters[actor];
        return !ActionLocked(actor) && f.windup <= 0 && f.cooldown <= 0;
    }
    bool CanPoke(int actor) const {
        return settings.pokeEnabled && outcome == Outcome::Playing &&
            !ActionLocked(actor) && fighters[actor].windup <= 0 && fighters[actor].pokeCooldown <= 0;
    }
    // Aim is fixed immediately. Movement orders queue, but cannot cancel the commitment.
    bool StartPoke(int actor, Vec2 aim) {
        if (!CanPoke(actor) || Distance(aim, fighters[actor].position) < 1) return false;
        auto& f = fighters[actor];
        f.pokeDirection = f.facing = Unit(aim - f.position);
        f.pokeWindup = settings.poke.windup;
        f.pokeCooldown = settings.poke.cooldown;
        ++f.pokesStarted;
        if (actor == 0) { f.order = Order::Stop; f.destination = f.position; }
        Log(actor, "牽制を構えた / 方向固定・横へ回避可能");
        return true;
    }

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
            f.pokeCooldown = std::max(0.f, f.pokeCooldown - dt);
            f.pokeRecovery = std::max(0.f, f.pokeRecovery - dt);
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
        Observe();
        while (history.size() > 1 && history[1].time <= time - settings.reaction)
            history.pop_front();
        const Observation observed = history.front();
        UpdateAI(observed, dt);
        UpdateFighter(0, dt, observed);
        UpdateFighter(1, dt, observed);
        SeparateBodies();
        UpdateProjectiles(dt);
        UpdatePokeProjectiles(dt);
        UpdateTerritoryDamage(dt);
        const bool playerWon = fighters[1].hp <= 0 || fighters[0].resources >= 5;
        const bool enemyWon = fighters[0].hp <= 0 || fighters[1].resources >= 5;
        if (playerWon || enemyWon) {
            outcome = playerWon && enemyWon ? Outcome::Draw : playerWon ? Outcome::Player : Outcome::Enemy;
            const Fighter& loser = fighters[playerWon ? 1 : 0];
            resultReason = outcome == Outcome::Draw ? "同時に勝利条件を達成" :
                loser.hp <= 0 ? (loser.territoryFatal ? "敵陣への滞在ダメージで決着" : "相手のHPを0にした") :
                "資源を5個獲得した";
            projectiles.clear();
            pokeProjectiles.clear();
        }
    }

private:
    std::deque<Observation> history;
    int lastDodgedPoke = 0;

    void Observe() {
        const auto& p = fighters[0];
        history.push_back({time, p.position, p.cooldown, resource,
            p.pokeDirection, p.pokeWindup, p.pokeRecovery, p.pokesStarted});
    }

    void Log(int owner, const std::string& text) {
        events.push_front({time, owner, text});
        if (events.size() > 6) events.pop_back();
    }
    void UpdateTerritoryDamage(float dt) {
        for (int actor = 0; actor < 2; ++actor) {
            auto& f = fighters[actor];
            if (!settings.territoryDamageEnabled || !InEnemyTerritory(actor, f.position)) {
                f.enemyTerritoryTime = 0;
                f.territoryDamageTicks = 0;
                continue;
            }
            f.enemyTerritoryTime += dt;
            while (f.hp > 0 && f.enemyTerritoryTime + .00001f >=
                settings.territoryGrace + f.territoryDamageTicks * settings.territoryDamageInterval) {
                ++f.territoryDamageTicks;
                --f.hp;
                f.flash = .22f;
                f.territoryFatal = f.hp == 0;
                effects.push_back({f.position, .7f, actor, "敵陣滞在 / HP -1"});
                Log(actor, "敵陣に留まりすぎた / HP -1");
            }
        }
    }
    void Cancel(int actor) {
        Fighter& f = fighters[actor];
        if (f.windup > 0) {
            f.windup = 0;
            f.cooldown = 0; // No projectile was released; no full attack cycle is spent.
            f.territoryPenalty = false;
            f.attackCycle = settings.cycle;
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
        if (!CanAttack(actor) || !InRange(f.position, targetPosition)) return;
        if (target == 2 && !resource.active) return;
        f.facing = Unit(targetPosition - f.position);
        f.target = target;
        f.resourceGeneration = resource.generation;
        f.windup = settings.windup;
        f.attackStartedAt = time;
        // Preview during windup. The release position determines the final cycle.
        f.attackCycle = CycleAt(actor, f.position);
        f.territoryPenalty = false;
        f.cooldown = f.attackCycle;
        ++attacksStarted[actor];
    }
    void UpdateAI(const Observation& observed, float dt) {
        Fighter& enemy = fighters[1];
        intentRemaining = std::max(0.f, intentRemaining - dt);
        // Dodge only a visible, delayed telegraph; never read the player's cursor.
        if (enemy.windup > 0 || ActionLocked(1)) return;
        const bool territoryDanger = settings.territoryDamageEnabled && InEnemyTerritory(1, enemy.position) &&
            TerritoryDamageIn(1) <= (Midline - enemy.position.x) / settings.speed + .3f;
        if (territoryDanger) intentRemaining = 0;
        if (!territoryDanger && settings.poke.telegraphVisible && observed.pokeWindup > 0 && observed.pokeId != lastDodgedPoke &&
            SegmentDistance(enemy.position, observed.player,
                observed.player + observed.pokeDirection * settings.poke.range) < settings.poke.radius + BodyRadius + 12) {
            lastDodgedPoke = observed.pokeId;
            const Vec2 perpendicular{-observed.pokeDirection.y, observed.pokeDirection.x};
            const Vec2 a = ClampPosition(enemy.position + perpendicular * 95);
            const Vec2 b = ClampPosition(enemy.position - perpendicular * 95);
            const Vec2 end = observed.player + observed.pokeDirection * settings.poke.range;
            aiDestination = SegmentDistance(a, observed.player, end) >= SegmentDistance(b, observed.player, end) ? a : b;
            intent = Intent::Dodge;
            intentRemaining = std::max(.5f, observed.pokeWindup + settings.reaction - .2f);
            reason = "予告線を見た。横へ避けて、発射後の隙を狙いたい";
            return;
        }
        if (intent == Intent::Dodge && observed.pokeRecovery > 0) intentRemaining = 0;
        if (intentRemaining > 0) return;
        Intent next;
        const float distance = Distance(enemy.position, observed.player);
        const bool matchPoint = fighters[0].hp == 1;
        if (territoryDanger) {
            next = Intent::Retreat;
            reason = "敵陣の滞在ダメージが迫っている。自陣へ戻りたい";
        } else if (enemy.cooldown > 0.12f && !(CanPoke(1) &&
            !InEnemyTerritory(1, enemy.position) && distance > settings.range + 20 &&
            distance < settings.poke.range - 12)) {
            next = Intent::Retreat;
            reason = "攻撃待ちに自陣へ引き、追撃を誘いたい";
        } else if (CanAttack(1) && observed.pokeRecovery > .1f && distance < settings.range + 100) {
            next = Intent::Attack;
            reason = "牽制の硬直に踏み込んで、通常攻撃を返したい";
        } else if (CanAttack(1) && matchPoint && distance < settings.range + 160) {
            next = Intent::Attack;
            reason = "あと一発。敵陣でも踏み込んで勝ち切りたい";
        } else if (InEnemyTerritory(1, enemy.position)) {
            next = Intent::Retreat;
            reason = "敵陣のペナルティを避け、自陣へ戻りたい";
        } else if (distance > std::min(settings.range + 20, settings.poke.range - 40) &&
            distance < settings.poke.range - 12 && CanPoke(1) &&
            !(observed.resource.active && InRange(enemy.position, observed.resource.position) &&
                distance > settings.range + 55)) {
            if (StartPoke(1, observed.player)) {
                intent = Intent::Poke;
                intentRemaining = settings.poke.windup;
                aiDestination = enemy.position;
                reason = "射程の外から牽制したい。予告の方向はもう変えられない";
                return;
            }
            next = Intent::Defend;
        } else if (observed.player.x > Midline || distance < settings.range + 75) {
            next = Intent::Defend;
            reason = observed.player.x > Midline ? "自陣に入ったあなたを速い攻撃周期で迎撃したい" :
                observed.playerCooldown > .38f ? "自陣から、あなたの攻撃待ちに撃ち返したい" :
                "境界の内側で待ち、追ってきた相手を迎え撃ちたい";
        } else if (observed.resource.active || observed.resource.timer < 1.1f) {
            next = Intent::Resource;
            reason = observed.resource.active ? "資源を取って勝利に近づきたい" : "次の資源を取れる位置へ進みたい";
        } else {
            next = Intent::Defend;
            reason = "自陣の境界付近で、次の資源と迎撃に備えたい";
        }
        intent = next;
        intentRemaining = settings.commitment;
        if (intent == Intent::Retreat) {
            const Vec2 away = Unit(enemy.position - observed.player);
            aiDestination = ClampPosition(enemy.position + away * 120);
            // At a wall, retreat tangentially instead of running into the boundary.
            if (Distance(aiDestination, enemy.position) < 35)
                aiDestination = ClampPosition(enemy.position + Vec2{-away.y, away.x} * 110);
            aiDestination.x = std::max(Midline + 55.f, aiDestination.x);
            if (territoryDanger) aiDestination = {Midline + 55.f, enemy.position.y};
            // Recovery is a known event: do not spend another full decision interval
            // running away after the weapon becomes ready.
            if (enemy.cooldown > 0)
                intentRemaining = std::min(intentRemaining, enemy.cooldown);
        } else if (intent == Intent::Resource) {
            const Vec2 away = Unit(enemy.position - observed.resource.position);
            aiDestination = ClampPosition(observed.resource.position + away * (settings.range * .68f));
            aiDestination.x = std::max(Midline + 25.f, aiDestination.x);
        } else {
            // Stop inside poke range instead of crossing the entire cast band
            // between decisions and accidentally reaching normal-attack range.
            const float spacing = intent == Intent::Defend && CanPoke(1) && distance > settings.range + 20 ?
                std::min(settings.poke.range - 40, settings.range + 60) : settings.range - 16;
            aiDestination = ClampPosition(observed.player +
                Unit(enemy.position - observed.player) * spacing);
            if (intent == Intent::Defend) aiDestination.x = std::max(Midline + 25.f, aiDestination.x);
        }
    }
    void UpdateFighter(int actor, float dt, const Observation& observed) {
        Fighter& f = fighters[actor];
        if (f.pokeWindup > 0) {
            f.pokeWindup = std::max(0.f, f.pokeWindup - dt);
            if (f.pokeWindup <= 0) {
                f.pokeRecovery = settings.poke.recovery;
                pokeProjectiles.push_back({f.position, f.pokeDirection, settings.poke.range, actor});
                Log(actor, settings.poke.recovery > 0 ? "牽制を発射 / 硬直中" : "牽制を発射 / 移動可能");
                if (actor == 1) {
                    intentRemaining = 0;
                    reason = settings.poke.recovery > 0 ? "牽制の発射後。硬直中は移動も通常攻撃もできない" :
                        "牽制を撃った。通常攻撃と移動を判断したい";
                }
            }
            return;
        }
        if (f.pokeRecovery > 0) return;
        if (f.windup > 0) {
            f.windup = std::max(0.f, f.windup - dt);
            if (f.windup <= 0) {
                if (f.target != 2 || (resource.active && resource.generation == f.resourceGeneration)) {
                    // Lock the full start-to-start interval at release. Crossing the
                    // border afterward never shortens or lengthens this cooldown.
                    f.territoryPenalty = InEnemyTerritory(actor, f.position);
                    f.attackCycle = CycleAt(actor, f.position);
                    f.cooldown = std::max(0.f, f.attackCycle - (time - f.attackStartedAt));
                    if (f.territoryPenalty) Log(actor, "敵陣で発射：攻撃周期 1.45秒");
                    // Target is locked at attack start. A released shot always follows it.
                    projectiles.push_back({f.position, actor, f.target, f.resourceGeneration,
                        f.target != 2 && (fighters[1 - actor].cooldown > .3f || ActionLocked(1 - actor))});
                } else {
                    f.cooldown = 0;
                    f.territoryPenalty = false;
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
            if ((intent == Intent::Attack ||
                (intent == Intent::Defend && !InEnemyTerritory(1, f.position))) &&
                InRange(f.position, observed.player)) {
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
                Fighter& target = fighters[shot.target];
                target.hp = std::max(0, target.hp - 1);
                if (shot.punish) ++owner.punishes;
                target.flash = .22f;
                effects.push_back({target.position, .7f, shot.target,
                    shot.punish ? "差し込み / HP -1" : "HP -1"});
                Log(shot.owner, shot.punish ? "攻撃待ちに差し込み！ 相手HP -1" : "通常攻撃が命中 / 相手HP -1");
            }
        }
        projectiles = std::move(flying);
    }
    void UpdatePokeProjectiles(float dt) {
        std::vector<PokeProjectile> flying;
        for (auto shot : pokeProjectiles) {
            const float travel = std::min(shot.remaining, settings.poke.speed * dt);
            const Vec2 end = shot.position + shot.direction * travel;
            const int targetActor = 1 - shot.owner;
            auto& target = fighters[targetActor];
            // Sweep the full step to prevent a fast projectile tunnelling through a body.
            if (SegmentDistance(target.position, shot.position, end) <= settings.poke.radius + BodyRadius) {
                target.hp = std::max(0, target.hp - 1);
                target.flash = .22f;
                ++fighters[shot.owner].pokesHit;
                effects.push_back({target.position, .7f, targetActor, "牽制 / HP -1"});
                Log(shot.owner, "牽制が命中 / 相手HP -1");
            } else {
                shot.position = end;
                shot.remaining -= travel;
                if (shot.remaining > .001f) flying.push_back(shot);
                else {
                    ++fighters[shot.owner].pokesMissed;
                    Log(shot.owner, "牽制が外れた / 発射後の隙に注意");
                    effects.push_back({end, .7f, shot.owner, "MISS"});
                }
            }
        }
        pokeProjectiles = std::move(flying);
    }
};
}
