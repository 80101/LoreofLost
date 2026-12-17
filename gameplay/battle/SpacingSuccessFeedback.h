/** @file
 * @brief （概要）スペーシング成功の表示・SE・スロー・減彩度と、連続再生を抑える時間を管理する。
 */
#pragma once
#include <algorithm>
#include <cmath>

/** @brief （概要）間合い成功の見た目・音・実時間制限。単位と既定値を一か所にまとめる。 */
struct SpacingSuccessSettings {
    bool enabled=true, ringEnabled=true, textEnabled=true, soundEnabled=true; ///< @brief （概要）全体・リング・文字・音の個別有効化。
    bool slowEnabled=true, desaturationEnabled=true; ///< @brief （概要）強調時の速度変更・減彩度を独立して切り替える。
    float basicInterval=1, emphasisInterval=8; ///< @brief （概要）基本反応と強調それぞれの最短再生間隔。実時間の秒。
    float ringScale=1, ringStrength=1, ringSeconds=.65f; ///< @brief （概要）足元リングの寸法倍率・不透明度倍率・表示秒数。
    float textX=0, textY=0, textSize=22, textSeconds=.65f; ///< @brief （概要）既定の頭上位置から右・下へ動かす720p基準px、文字px、表示秒数。
    float volume=.8f; ///< @brief （概要）全体SE・対戦SE音量へ掛ける0～1の個別倍率。
    float slowScale=.45f, holdSeconds=.10f, recoverySeconds=.14f; ///< @brief （概要）速度倍率と強調の保持・自然復帰に使う実秒数。
    float desaturation=.65f; ///< @brief （概要）世界の色を灰色へ近づける0～1の量。
    /** @brief （概要）保存値・直接入力の非有限値と範囲外を補正し、ゼロ除算や過剰な演出を防ぐ。
     * @return （戻り値）安全な範囲に収まった設定のコピー。 */
    SpacingSuccessSettings Validated() const {
        auto s=*this;
        const auto clamp=[](float v,float lo,float hi,float fallback){return std::isfinite(v) ? std::clamp(v,lo,hi) : fallback;};
        /** @details （詳細）30・60秒は編集用の間隔上限、位置±1000と文字8～80は720p基準pxの調整範囲。
         * 表示0.05秒以上で寿命計算のゼロ除算を避ける。
         * 速度0.1～1倍は停止・加速を許可しない範囲。
         * その他の寸法・光の上限は見た目の調整制限。
         */
        s.basicInterval=clamp(s.basicInterval,0,30,1);s.emphasisInterval=clamp(s.emphasisInterval,0,60,8);
        s.ringScale=clamp(s.ringScale,.1f,5,1);s.ringStrength=clamp(s.ringStrength,0,3,1);s.ringSeconds=clamp(s.ringSeconds,.05f,3,.65f);
        s.textX=clamp(s.textX,-1000,1000,0);s.textY=clamp(s.textY,-1000,1000,0);s.textSize=clamp(s.textSize,8,80,22);s.textSeconds=clamp(s.textSeconds,.05f,3,.65f);
        s.volume=clamp(s.volume,0,1,.8f);s.slowScale=clamp(s.slowScale,.1f,1,.45f);
        s.holdSeconds=clamp(s.holdSeconds,0,1,.1f);s.recoverySeconds=clamp(s.recoverySeconds,0,1,.14f);
        s.desaturation=clamp(s.desaturation,0,1,.65f);return s;
    }
};

/** @brief （概要）プレイヤーの間合い成功の表示寿命と連続発生制限。戦闘の判定や設定保存は持たない。 */
class SpacingSuccessFeedback {
    float m_basicWait=0, m_emphasisWait=0, m_visible=0, m_emphasis=0;
    float m_age=0;
    SpacingSuccessSettings m_settings;
public:
    /** @brief （概要）最新の調整値を反映する。全体OFFでは進行中の強調も即座に解除する。
     * @param settings （引数）保存可能な演出設定。戦闘判定の条件は含まない。 */
    void Configure(const SpacingSuccessSettings& settings) {
        m_settings=settings.Validated();
        if (!m_settings.enabled) {m_visible=m_emphasis=0;}
    }
    /** @brief （概要）演出時計を実時間で進め、同区間のシミュレーション秒数を返す。
     * @param seconds （引数）メニュー停止を除く実経過秒数。
     * @return （戻り値）設定したスローと復帰を区間積分したシミュレーション秒数。 */
    float Advance(float seconds) {
        if (!std::isfinite(seconds) || seconds<=0) return 0;
        const float end=(std::max)(0.f,m_emphasis-seconds);
        const auto lost=[this](float remaining) {
            if (!m_settings.enabled || !m_settings.slowEnabled) return 0.f;
            const float recovery=m_settings.recoverySeconds;
            const float ramp=(std::min)(remaining,recovery);
            /** @details （詳細）2は直線的に元の速度へ戻る区間の三角形面積を求める除数。低速で失われた時間を積分し、長い1フレームでもスローの総量を一致させる。 */
            return (1-m_settings.slowScale)*((recovery>0 ? ramp*ramp/(2*recovery) : 0)+(std::max)(0.f,remaining-recovery));
        };
        const float simulation=seconds-(lost(m_emphasis)-lost(end));
        m_emphasis=end;
        m_basicWait=(std::max)(0.f,m_basicWait-seconds);
        m_emphasisWait=(std::max)(0.f,m_emphasisWait-seconds);
        m_visible=(std::max)(0.f,m_visible-seconds);
        m_age+=seconds;
        return (std::max)(0.f,simulation);
    }
    /** @brief （概要）実際の射程外キャンセルを受け取り、許可された時だけ基本反応を開始する。
     * @param enabled （引数）通常対戦の生存・進行中だけtrue。練習ではfalse。
     * @return （戻り値）今回SEを一度再生してよい場合はtrue。 */
    bool Trigger(bool enabled) {
        if (!enabled || !m_settings.enabled || m_basicWait>0) return false;
        m_basicWait=m_settings.basicInterval; m_visible=(std::max)(m_settings.ringSeconds,m_settings.textSeconds);m_age=0;
        if (m_emphasisWait<=0 && (m_settings.slowEnabled || m_settings.desaturationEnabled)) {
            m_emphasis=m_settings.holdSeconds+m_settings.recoverySeconds;m_emphasisWait=m_settings.emphasisInterval;
        }
        return true;
    }
    /** @brief （概要）基本表示の残り秒数。 */
    float Visible() const {return m_visible;}
    /** @brief （概要）世界だけに適用する減彩度量。HUDは色を保つ。 */
    float Desaturation() const {
        if (!m_settings.enabled || !m_settings.desaturationEnabled || m_emphasis<=0) return 0;
        return m_settings.desaturation*(m_settings.recoverySeconds>0 ? (std::min)(1.f,m_emphasis/m_settings.recoverySeconds) : 1.f);
    }
    /** @brief （概要）現在の表示の実経過秒数。リングと文字が別々の寿命でフェードする基準。 */
    float Age() const {return m_age;}
    /** @brief （概要）再戦・決着・練習へ成功表示と速度変更を持ち越さない。 */
    void Reset() {*this={};}
};
