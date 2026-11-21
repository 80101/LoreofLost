/** @file
 * @brief （概要）65fps換算の指定フレーム数を実時間で管理するヒットストップ。
 */
#pragma once

#include <cstdint>

class HitStop
{
public:
    /** @brief （概要）停止時間を指定し直し、途中まで進んだ計時をリセットする。
     * @param frames （引数）65fps換算のフレーム数。現在の描画フレーム数ではない。 */
    void Start(int frames);
    /** @brief （概要）実時間から停止時間を消費する。
     * @param delta （引数）経過時間。単位はマイクロ秒。 */
    void Update(uint64_t delta);

    bool IsActive() const;
	void Reset() { m_remainingFrames = 0; m_frameTimer = 0; }

private:
    int m_remainingFrames = 0;
    uint64_t m_frameTimer = 0;
};
