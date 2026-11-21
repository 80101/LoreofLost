/** @file
 * @brief （概要）探索のXZ距離・向きの補間・モーション速度の計算。
 */
#pragma once
#include "FieldConstants.h"
#include "../../system/core/CommonTypes.h"
#include "../../system/animation/CAnimationData.h"
#include <cmath>
/** @brief （概要）表示・移動・戦闘で共有する既存の座標とモーション計算。 */
namespace FieldDetail {
    inline float FlatDistance(const Vector3& a, const Vector3& b)
    {
        const float x = a.x-b.x, z = a.z-b.z;
        return std::sqrt(x*x+z*z);
    }
    /** @brief （概要）1対1と同じ基準で水平移動方向をモデルの角度に変換する。 */
    inline float FacingYaw(const Vector3& direction)
    {
        return std::atan2(-direction.x,-direction.z);
    }
    /** @brief （概要）角度の境界をまたいでも近い方向へ滑らかに回す。 */
    inline float SmoothYaw(float current, float target, float dt)
    {
        const float difference = std::remainder(target-current,2.0f*PI);
        return std::remainder(current+difference*(1.0f-std::exp(-kTurnSpeed*dt)),2.0f*PI);
    }
    inline float ClipSpeed(const aiAnimation* clip, float seconds)
    {
        if (!clip || seconds <= 0.0f) return 1.0f;
        const double ticks = clip->mTicksPerSecond > 0 ? clip->mTicksPerSecond : 25.0;
        return static_cast<float>(clip->mDuration / ticks / seconds);
    }
}
