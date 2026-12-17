/** @file
 * @brief （概要）秒読み・開戦の時刻と表示・効果音の設定を管理し、操作解禁を判定する。
 */
#pragma once
#include <algorithm>
#include <cmath>

/** @brief （概要）秒読み・開戦の表示と効果音を調整する設定。操作解禁の時刻は変更しない。 */
struct BattleCountdownAppearance {
    float countdownX=0,countdownY=0; ///< @brief （概要）秒読みの標準中心から右・下へずらす1280×720基準のピクセル数。
    float countdownScale=1; ///< @brief （概要）秒読みの金枠・数字・光をまとめた大きさの倍率。
    float startX=0,startY=0; ///< @brief （概要）開戦の標準中心から右・下へずらす基準ピクセル数。
    float startScale=1; ///< @brief （概要）開戦プレート・文字・光をまとめた大きさの倍率。
    float digitPopStrength=.18f; ///< @brief （概要）数字が出た瞬間に加える拡大率。0で拡縮なし、0.18で1.18倍。
    float countdownLightStrength=1,startLightStrength=1; ///< @brief （概要）追加する点灯・走る光の強さ。0で無効、1が標準。
    float countdownVolume=.8f,startVolume=.9f; ///< @brief （概要）秒読み3音の共通音量と開戦音量。0で無音、1で素材の最大音量。
    /** @brief （概要）欠損した旧設定の初期値を維持し、不正値や極端な表示倍率を制限する。
     * @return （戻り値）安全な表示範囲に収めた設定。 */
    BattleCountdownAppearance Validated() const {
        auto result=*this;
        const auto valid=[](float value,float fallback,float low,float high) {return std::isfinite(value) ? (std::clamp)(value,low,high) : fallback;};
        result.countdownX=valid(countdownX,0,-2000,2000); result.countdownY=valid(countdownY,0,-2000,2000);
        result.startX=valid(startX,0,-2000,2000); result.startY=valid(startY,0,-2000,2000);
        result.countdownScale=valid(countdownScale,1,.1f,4); result.startScale=valid(startScale,1,.1f,4);
        result.digitPopStrength=valid(digitPopStrength,.18f,0,1);
        result.countdownLightStrength=valid(countdownLightStrength,1,0,3); result.startLightStrength=valid(startLightStrength,1,0,3);
        result.countdownVolume=valid(countdownVolume,.8f,0,1); result.startVolume=valid(startVolume,.9f,0,1);
        return result;
    }
};

/** @brief （概要）秒読みの表示と操作・AIの解禁を同じ時計に合わせる。 */
class BattleCountdownTimeline {
    double m_elapsed=0; ///< @brief （概要）暗転解除と案内完了の後に進める秒読みの経過秒数。
    int m_lastCue=-1; ///< @brief （概要）再生を指示済みの最新段階。無音設定でも記録して鳴り直しを防ぐ。
public:
    /** @brief （概要）同じ更新で1つだけ受け取る開始演出の音。 */
    enum class Cue {None=-1,Three=0,Two=1,One=2,Start=3};
    static constexpr double StartSeconds=3.0, EndSeconds=3.45; ///< @brief （概要）開戦と装飾の退場完了の秒数。
    /** @brief （概要）再戦時も必ず「3」から表示する。 */
    void Reset() {m_elapsed=0; m_lastCue=-1;}
    /** @brief （概要）有限の正の実時間だけを加え、FPSによらず秒読みを進める。
     * @param seconds （引数）今回の更新で経過した秒数。 */
    void Advance(double seconds) {if (std::isfinite(seconds) && seconds>0) m_elapsed=(std::min)(EndSeconds,m_elapsed+seconds);}
    /** @brief （概要）描画用の経過時間を取得する。
     * @return （戻り値）秒読み開始からの秒数。 */
    float Elapsed() const {return static_cast<float>(m_elapsed);}
    /** @brief （概要）「開戦」を表示し、操作・AIを解禁する時刻か判定する。
     * @return （戻り値）3秒経過後にtrue。 */
    bool Started() const {return m_elapsed>=StartSeconds;}
    /** @brief （概要）装飾を描画する必要があるか判定する。
     * @return （戻り値）開戦後0.45秒までtrue。 */
    bool Visible() const {return m_elapsed<EndSeconds;}
    /** @brief （概要）表示する数字を取得する。
     * @return （戻り値）3・2・1、開戦後は0。 */
    /** @details （詳細）経過秒の整数部を3から引き、1秒ごとに3→2→1を表示する。開始後の0は表示終了の識別であり、数字0のカウントを追加する指定ではない。 */
    int Digit() const {return Started() ? 0 : 3-static_cast<int>(m_elapsed);}
    /** @brief （概要）現在の表示に対応する音を1回だけ取り出す。
     * @details （詳細）更新が遅れて複数の数字を飛び越しても、過去の音をまとめて返さず最新段階だけを通知する。
     * @return （戻り値）3・2・1・開戦の音。同じ段階で再取得するとNone。 */
    Cue ConsumeCue() {
        const int current=3-Digit();
        if (current<=m_lastCue) return Cue::None;
        m_lastCue=current;
        return static_cast<Cue>(current);
    }
};
