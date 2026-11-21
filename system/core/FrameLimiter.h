/** @file
 * @brief （概要）指定fpsから求めたフレーム終端まで待機するソフト側の制限。
 */
#pragma once
#include <chrono>
#include <thread>
#include <cstdint>
#include <stdexcept>

/**
 * @class FPS
 * @brief （概要） 指定したFPSでゲームループを動かすためのクラス
 */
class FPS {
public:
    FPS() = delete;

    /**
     * @brief （概要）目標周期をマイクロ秒の整数値として保持する。
     * @param fps （引数）目標FPS。0より大きい値を渡す。
     */
    explicit FPS(uint64_t fps)
        : m_MicrosecondsPerFrame(1000000 / fps)
    {
        if (fps == 0) {
            throw std::invalid_argument("fps must not be zero");
        }

        auto now = std::chrono::steady_clock::now();

        m_frameStartTime = now;
        m_prevFrameStartTime = now;
    }

    /**
     * @brief （概要） フレーム開始時に呼ぶ
     * @return （戻り値） 前フレーム開始から今回フレーム開始までの経過時間 マイクロ秒
     */
    uint64_t BeginFrame() {
        auto now = std::chrono::steady_clock::now();

        auto delta_us =
            std::chrono::duration_cast<std::chrono::microseconds>(
                now - m_prevFrameStartTime
            ).count();

        m_prevFrameStartTime = now;
        m_frameStartTime = now;

        return static_cast<uint64_t>(delta_us);
    }

    /** @brief （概要）フレーム末尾の待機の予定・実測・超過を返す。単位はミリ秒。 */
    struct WaitTiming
    {
        double plannedMs=0,actualMs=0,overshootMs=0;
    };
    /** @brief （概要）制限が有効な場合だけ期限まで待ち、待機誤差を計測する。
     * @param enabled （引数）falseならソフト側の待機だけを省略する。
     * @return （戻り値）待機の予定時間・実時間・超過時間。
     * @details （詳細）期限超過・無効時は全て0。処理負荷による期限超過を、sleepの復帰遅れとして数えない。 */
    WaitTiming EndFrame(bool enabled=true) const {
        WaitTiming timing;
        if(!enabled) return timing;
        auto targetTime =
            m_frameStartTime +
            std::chrono::microseconds(m_MicrosecondsPerFrame);

        const auto waitStart=std::chrono::steady_clock::now();
        if(waitStart>=targetTime) return timing;
        timing.plannedMs=std::chrono::duration<double,std::milli>(targetTime-waitStart).count();
        std::this_thread::sleep_until(targetTime);
        timing.actualMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-waitStart).count();
        timing.overshootMs=timing.actualMs>timing.plannedMs ? timing.actualMs-timing.plannedMs : 0;
        return timing;
    }

private:
    uint64_t m_MicrosecondsPerFrame = 0;

    std::chrono::steady_clock::time_point m_frameStartTime;
    std::chrono::steady_clock::time_point m_prevFrameStartTime;
};
