/** @file
 * @brief （概要）65fps基準の補間率を経過秒数へ換算する計算。
 */
#pragma once
#include <algorithm>
#include <cmath>

/** @brief （概要）従来の65fps設定を秒単位の処理へ換算する。 */
namespace FrameRate
{
    /** @brief （概要）65fpsで1回適用していた補間率を、経過時間に対応する率へ変換する。
     * @param rate （引数）従来の1フレームの補間率。
     * @param seconds （引数）経過秒数。
     * @return （戻り値）同じ秒数なら同じ収束量になる補間率。 */
    inline float Blend(float rate,float seconds)
    {
        if(seconds<=0) return 0;
        /** @details （詳細）65は旧調整時の基準fps。指数65×秒が旧方式の更新回数に相当する。1-rateは残る差の比率であり、65へ制限する待機処理ではない。 */
        return 1.0f-std::pow(1.0f-(std::clamp)(rate,0.0f,1.0f),65.0f*seconds);
    }
}
