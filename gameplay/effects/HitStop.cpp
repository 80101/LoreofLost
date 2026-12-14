/** @file
 * @brief （概要）65fps換算の指定フレーム数を実時間で管理するヒットストップ。
 */
#include "HitStop.h"

void HitStop::Start(int frames)
{
    m_remainingFrames = frames;
    m_frameTimer = 0;
}

void HitStop::Update(uint64_t delta)
{
    if (m_remainingFrames <= 0)
        return;

    m_frameTimer += delta;

    // 65FPSを1フレームとして扱う
    /** @details （詳細）1000000は1秒のマイクロ秒数、65は演出フレーム換算用の旧基準fps。現在の描画fpsではなく、指定フレーム数を実時間へ直すための値。 */
    const uint64_t frameTime = 1000000 / 65;

    while (m_frameTimer >= frameTime && m_remainingFrames > 0)
    {
        m_frameTimer -= frameTime;
        m_remainingFrames--;
    }
}

bool HitStop::IsActive() const
{
    return m_remainingFrames > 0;
}