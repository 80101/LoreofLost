#pragma once
#include "commontypes.h"
#include "collision.h"
#include <algorithm>
#include <cmath>

// Shared continuous hit tests: the returned fraction is the FIRST contact,
// not the projectile's end-of-frame position. Used by both teams and Q.
namespace MatchCombat
{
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
