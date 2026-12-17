/** @file
 * @brief （概要）勝敗決着の登場・表示・退場・暗転の時間と表示設定を管理する。
 */
#pragma once
#include <algorithm>
#include <cmath>

/** @brief （概要）勝利・敗北で独立して調整・保存する決着演出の設定。 */
struct BattleEndingSettings {
    float blurStrength=1; ///< @brief （概要）ぼかしの強さ。0で無効、1が従来の強さ。
    float popScale=1/.88f; ///< @brief （概要）登場前の小さい寸法から通常寸法までの拡大倍率。1なら拡大しない。
    float enterSeconds=.88f; ///< @brief （概要）文字まで登場し終える時間。単位は秒。
    float holdSeconds=.54f; ///< @brief （概要）登場後の姿を保持して表示する時間。単位は秒。
    float exitSeconds=.43f; ///< @brief （概要）退場開始から完全な暗転までの時間。単位は秒。
    float volume=.85f; ///< @brief （概要）この勝敗の決着・登場・鐘に共通する音量。0で無音、1で標準素材音量。
    /** @brief （概要）従来の見た目と時間に対応する初期値を取得する。
     * @param won （引数）勝利ならtrue、敗北ならfalse。
     * @return （戻り値）対象の初期設定。 */
    /** @details （詳細）0.88/1.08は勝利/敗北の登場秒数、0.54/0.34は保持秒数、0.43は共通退場秒数。
     * 1/0.88と1/0.92は初期寸法から通常寸法への拡大率で、時間の逆数として使用している値ではない。
     */
    static BattleEndingSettings Defaults(bool won) {return {1,won ? 1/.88f : 1/.92f,won ? .88f : 1.08f,won ? .54f : .34f,.43f};}
    /** @brief （概要）不正な数値を初期値へ戻し、演出が終了できる範囲へ制限する。
     * @param won （引数）初期値に使う勝敗。
     * @return （戻り値）検証済みの設定。 */
    BattleEndingSettings Validated(bool won) const {
        auto result=*this; const auto fallback=Defaults(won);
        const auto valid=[](float value,float initial,float low,float high){return std::isfinite(value) ? (std::clamp)(value,low,high) : initial;};
        result.blurStrength=valid(blurStrength,fallback.blurStrength,0,2);
        result.popScale=valid(popScale,fallback.popScale,1,2.5f);
        result.enterSeconds=valid(enterSeconds,fallback.enterSeconds,.15f,5);
        result.holdSeconds=valid(holdSeconds,fallback.holdSeconds,0,10);
        result.exitSeconds=valid(exitSeconds,fallback.exitSeconds,.15f,3);
        result.volume=valid(volume,fallback.volume,0,1);
        return result;
    }
    /** @brief （概要）設定した各段階の時間を、従来の描画アニメーションの時刻へ写す。
     * @param elapsed （引数）決着からの実経過秒数。
     * @param won （引数）勝利ならtrue。
     * @return （戻り値）登場・保持・退場をそれぞれ伸縮した描画用時刻。 */
    float VisualTime(double elapsed,bool won) const {
        const auto s=Validated(won),base=Defaults(won);
        elapsed=(std::max)(0.0,elapsed);
        if (elapsed<s.enterSeconds) return static_cast<float>(elapsed/s.enterSeconds*base.enterSeconds);
        elapsed-=s.enterSeconds;
        if (elapsed<s.holdSeconds) return base.enterSeconds+static_cast<float>(elapsed/s.holdSeconds*base.holdSeconds);
        elapsed-=s.holdSeconds;
        return 1.42f+static_cast<float>(elapsed/s.exitSeconds*.43);
    }
};

/** @brief （概要）決着演出と、暗転画面の提示を待つ時間管理。描画装置には依存しない。 */
class BattleEndingTimeline {
    double m_elapsed=0; ///< @brief （概要）勝敗確定からの経過秒数。死亡モーションの待ち時間も含む。
    bool m_blackPresented=false; ///< @brief （概要）完全な暗転を画面へ一度提示したか。
    double m_fadeStart=1.5,m_duration=1.85; ///< @brief （概要）調整値から求めた暗転開始・完了の実時刻。
    int m_lastAudioCue=-1; ///< @brief （概要）再生済みの最新段階。無音でも消費し、時間調整による鳴り直しを防ぐ。
    float m_audioGain=1; ///< @brief （概要）暗転とともに下がる音量倍率。時間の再調整で余韻を再び大きくしない。
public:
    /** @brief （概要）決着・装飾登場・文字登場に対応する単発の音。 */
    enum class AudioCue {None=-1,Decision=0,Reveal=1,Chime=2};
    static constexpr float RevealStart=.14f; ///< @brief （概要）ぼかしから装飾が浮き出始める描画用時刻。
    /** @brief （概要）文字と主役の鐘を同時に出す描画用時刻を取得する。
     * @param won （引数）勝利ならtrue。
     * @return （戻り値）勝利は0.6秒、敗北は0.8秒の基準時刻。調整後の実時間はVisualTimeで対応させる。 */
    static float TextRevealStart(bool won) {return won ? .6f : .8f;}
    static constexpr double FadeStart=1.5,Duration=1.85; ///< @brief （概要）暗転の開始秒数と完了秒数。
    /** @brief （概要）新しい試合の決着演出を先頭へ戻す。 */
    void Reset() {m_elapsed=0; m_blackPresented=false; m_fadeStart=FadeStart; m_duration=Duration; m_lastAudioCue=-1; m_audioGain=1;}
    /** @brief （概要）調整後も演出の各段階と実際の遷移を同じ時間に合わせる。
     * @param settings （引数）現在の時間設定。
     * @param won （引数）検証に使う勝敗。 */
    void Configure(const BattleEndingSettings& settings,bool won) {
        const auto s=settings.Validated(won);
        const double exitStart=static_cast<double>(s.enterSeconds)+s.holdSeconds;
        const double duration=exitStart+s.exitSeconds,fadeStart=exitStart+s.exitSeconds*(.08/.43);
        /** @details （詳細）演出中に時間を変えた場合は、古い時間での暗転提示を再利用しない。 */
        if (duration!=m_duration || fadeStart!=m_fadeStart) m_blackPresented=false;
        m_duration=duration; m_fadeStart=fadeStart;
    }
    /** @brief （概要）設定に対応する演出全体の秒数を取得する。
     * @return （戻り値）登場・保持・退場の合計秒数。 */
    double TotalSeconds() const {return m_duration;}
    /** @brief （概要）有限の正の経過時間だけを加える。
     * @param seconds （引数）今回の更新で経過した秒数。 */
    void Advance(double seconds) {if (std::isfinite(seconds) && seconds>0) m_elapsed+=seconds;}
    /** @brief （概要）勝敗確定からの経過秒数を取得する。
     * @return （戻り値）演出の経過秒数。 */
    double Elapsed() const {return m_elapsed;}
    /** @brief （概要）終盤の暗転の不透明度を取得する。
     * @return （戻り値）0から1までの暗転率。 */
    float Fade() const {
        if (m_elapsed>=m_duration) return 1;
        /** @details （詳細）floatへの丸めで時間完了前に1にならないよう、完全暗転と遷移条件の境界をそろえる。 */
        return (std::min)(static_cast<float>((std::clamp)((m_elapsed-m_fadeStart)/(m_duration-m_fadeStart),0.0,1.0)),std::nextafter(1.f,0.f));
    }
    /** @brief （概要）現在の演出段階に対応する音を1度だけ取り出し、余韻の音量も更新する。
     * @details （詳細）時間を飛び越した場合は最新の音だけを返す。退場に入っていれば過去の音を鳴らさない。
     * @param settings （引数）描画にも使用する演出設定。
     * @param won （引数）勝利ならtrue。
     * @return （戻り値）最新段階の音。既に通知済みか退場中ならNone。 */
    AudioCue ConsumeAudioCue(const BattleEndingSettings& settings,bool won) {
        m_audioGain=(std::min)(m_audioGain,1-Fade());
        const float t=settings.VisualTime(m_elapsed,won);
        if (t>=1.42f || Fade()>=1) {m_lastAudioCue=2; return AudioCue::None;}
        const int current=t>=TextRevealStart(won) ? 2 : t>=RevealStart ? 1 : 0;
        if (current<=m_lastAudioCue) return AudioCue::None;
        m_lastAudioCue=current;
        return static_cast<AudioCue>(current);
    }
    /** @brief （概要）暗転に合わせて減衰する音量倍率を取得する。
     * @return （戻り値）通常時は1、完全暗転後は0。 */
    float AudioGain() const {return m_audioGain;}
    /** @brief （概要）Present後に、完全な暗転を提示したことを記録する。
     * @param blackDrawn （引数）提示したフレームが完全な暗転ならtrue。 */
    void Presented(bool blackDrawn) {if (blackDrawn && Fade()>=1) m_blackPresented=true;}
    /** @brief （概要）演出・死亡モーション・暗転提示のすべてが完了するまでロードを開始させない。
     * @param deathFinished （引数）死亡モーションが終了した、または死亡していない場合にtrue。
     * @return （戻り値）リザルトへの遷移を開始できる場合はtrue。 */
    bool CanLeave(bool deathFinished) const {return deathFinished && m_elapsed>=m_duration && m_blackPresented;}
};
