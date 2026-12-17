/** @file
 * @brief （概要）移動する対象への矢・Qの接触、陣地被害、戦闘イベントの確定順を計算する。
 */
#pragma once
#include "../../system/core/CommonTypes.h"
#include "../../system/collision/Collision.h"
#include <algorithm>
#include <cmath>

// Shared continuous hit tests: the returned fraction is the FIRST contact,
// not the projectile's end-of-frame position. Used by both teams and Q.
namespace MatchCombat
{
    /**
     * @brief （概要）射程内の候補が、クリック地点により近いかを調べる。
     * @details （詳細）同距離では先に調べた候補を維持し、対象が切り替わり続けるのを防ぐ。
     * @param player （引数）プレイヤーの位置。
     * @param click （引数）地面をクリックした位置。
     * @param target （引数）攻撃可能な候補の位置。
     * @param range （引数）プレイヤーの攻撃射程。
     * @param bestDistanceSq （引数）現在最も近い候補までの距離の二乗。採用時に更新する。
     * @return （戻り値）この候補を採用する場合は true。
     */
    inline bool ConsiderAttackMoveTarget(const Vector3& player, const Vector3& click,
        const Vector3& target, float range, float& bestDistanceSq)
    {
        const float px = target.x - player.x, pz = target.z - player.z;
        if (px * px + pz * pz > range * range) return false;
        const float cx = target.x - click.x, cz = target.z - click.z;
        const float distanceSq = cx * cx + cz * cz;
        if (distanceSq >= bestDistanceSq) return false;
        bestDistanceSq = distanceSq;
        return true;
    }
    using Capsule = GM31::GE::Collision::BoundingCapsule;
    inline Vector3 AimInside(const Capsule& target, const Vector3& desired)
    {
        const Vector3 axis = target.endpoint - target.startpoint;
        const float length = axis.LengthSquared();
        const float t = length > 0.000001f
            ? std::clamp((desired - target.startpoint).Dot(axis) / length, 0.0f, 1.0f) : 0.0f;
        return target.startpoint + axis * t;
    }

    inline bool FirstContact(const Vector3& from, const Vector3& to, float radius,
        Capsule target, float& fraction)
    {
        target.radius += radius;
        if ((from - AimInside(target, from)).LengthSquared() <= target.radius * target.radius)
        {
            fraction = 0.0f;
            return true;
        }
        Vector3 ray = to - from;
        const float length = ray.Length();
        if (length <= 0.000001f) return false;
        ray /= length;
        float distance = 0.0f;
        if (!GM31::GE::Collision::CollisionRayCapsule(from, ray, target, distance) || distance > length)
            return false;
        fraction = std::clamp(distance / length, 0.0f, 1.0f);
        return true;
    }

    // Resolve moving targets in their local frame (linear motion within a frame).
    inline bool MovingContact(const Vector3& from, const Vector3& to, float radius,
        const Capsule& targetAtEnd, const Vector3& targetTravel, float begin, float end, float& fraction)
    {
        Capsule target = targetAtEnd;
        target.startpoint -= targetTravel;
        target.endpoint -= targetTravel;
        return FirstContact(from - targetTravel * begin, to - targetTravel * end, radius, target, fraction);
    }

    // No draw: first contact wins. Exact ties use earlier launch, then stable order.
    template<class Event> bool Earlier(const Event& a, const Event& b)
    {
        if (a.time != b.time) return a.time < b.time;
        if (a.launchedAt != b.launchedAt) return a.launchedAt < b.launchedAt;
        return a.order < b.order;
    }

    template<class Emit> void TerritoryTicks(double elapsed, double duration,
        double& nextDamage, double interval, Emit emit)
    {
        interval = (std::max)(0.1, interval);
        while (nextDamage <= elapsed + duration)
        {
            emit((std::max)(0.0, nextDamage - elapsed));
            nextDamage += interval;
        }
    }
}
