/** @file
 * @brief （概要）スペーシング成功後の無敵区間と、次の通常攻撃の高速化権利・期限・消費を管理する。
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <array>

/** @brief （概要）防御光の一部品の寸法倍率・不透明度・実表示秒数。 */
struct GuardPartAppearance {
    float scale=1, opacity=1, seconds=.2f; ///< @brief （概要）元の大きさに掛ける倍率、0～1の濃さ、実時間の表示秒数。
    /** @brief （概要）直接入力・保存値の不正値を補正する。
     * @param defaultSeconds （引数）攻撃種別に応じた旧表示秒数。
     * @return （戻り値）有限値と範囲を保証したコピー。 */
    GuardPartAppearance Validated(float defaultSeconds) const {
        /** @details （詳細）大きさ0.1～5倍、不透明度0～1、表示時間0.05～2実秒は編集可能範囲。計算上の定数ではなく表示調整の制限で、非有限値は従来値へ戻す。 */
        return {std::isfinite(scale) ? std::clamp(scale,.1f,5.f) : 1.f,
            std::isfinite(opacity) ? std::clamp(opacity,0.f,1.f) : 1.f,
            std::isfinite(seconds) ? std::clamp(seconds,.05f,2.f) : defaultSeconds};
    }
};
/** @brief （概要）一つの攻撃種別に対する膜・火花の独立した表示設定。 */
struct GuardImpactAppearance {
    GuardPartAppearance membrane, sparks;
    /** @brief （概要）表示中の部品の長い方まで接触記録を保持する。
     * @param membraneEnabled （引数）膜を表示するか。
     * @param sparksEnabled （引数）火花を表示するか。
     * @return （戻り値）実時間の寿命。両方OFFなら0。 */
    float Lifetime(bool membraneEnabled,bool sparksEnabled) const {
        return (std::max)(membraneEnabled ? membrane.seconds : 0.f,sparksEnabled ? sparks.seconds : 0.f);
    }
};

/** @brief （概要）成功ボーナスの保存値。無敵は比較用に既定OFF、高速反撃は既定ON。 */
struct SpacingSuccessBonusSettings {
    bool invulnerabilityEnabled=false, fastAttackEnabled=true; ///< @brief （概要）二つの効果は独立し、両方ONにも対応する。
    bool guardMembraneEnabled=true, guardSparksEnabled=true; ///< @brief （概要）防御成立時の膜と火花。ダメージ無効化やSEから独立して保存する。
    bool invulnerabilityRingEnabled=true; ///< @brief （概要）足元の青白い輪だけを切り替える。無敵・人物輪郭・防御SEには影響しない。
    std::array<GuardImpactAppearance,2> guardAppearance{{{{1,1,.20f},{1,1,.20f}},{{1,1,.26f},{1,1,.26f}}}}; ///< @brief （概要）通常矢・Qの順で、膜と火花を別々に調整する。
    float invulnerabilitySeconds=.2f, attackMultiplier=1.25f, attackSeconds=1.f; ///< @brief （概要）無敵の秒数・準備確定の速度倍率・権利の有効秒数。戦闘時計で扱う。
    /** @brief （概要）不正な保存値・直接入力を安全な範囲へ補正する。
     * @return （戻り値）有限値と有効範囲を保証したコピー。 */
    SpacingSuccessBonusSettings Validated() const {
        auto s=*this;
        /** @details （詳細）3秒・3倍・10秒は調整用上限。0秒は無敵・権利の実質無効、速度1倍は短縮なし。既定値0.2秒・1.25倍・1秒を不正値の復旧値にも使う。 */
        s.invulnerabilitySeconds=std::isfinite(s.invulnerabilitySeconds) ? std::clamp(s.invulnerabilitySeconds,0.f,3.f) : .2f;
        s.attackMultiplier=std::isfinite(s.attackMultiplier) ? std::clamp(s.attackMultiplier,1.f,3.f) : 1.25f;
        s.attackSeconds=std::isfinite(s.attackSeconds) ? std::clamp(s.attackSeconds,0.f,10.f) : 1.f;
        for(std::size_t i=0;i<s.guardAppearance.size();++i) {
            s.guardAppearance[i].membrane=s.guardAppearance[i].membrane.Validated(i==0 ? .20f : .26f);
            s.guardAppearance[i].sparks=s.guardAppearance[i].sparks.Validated(i==0 ? .20f : .26f);
        }
        return s;
    }
};

/** @brief （概要）演出と独立した成功ボーナスの権利・期限。移動やダメージ自体は変更しない。 */
class SpacingSuccessBonus {
    SpacingSuccessBonusSettings m_settings;
    double m_clock=0,m_invulnerableFrom=0,m_invulnerableUntil=0,m_attackUntil=0;
    double m_previousFrom=0,m_previousUntil=0; ///< @brief （概要）同一更新で期限切れ後に再付与しても、以前の接触時刻の無敵を保持する。
    std::uint64_t m_generation=0;
public:
    /** @brief （概要）設定OFFは対応する権利を即解除する。
     * @param settings （引数）保存可能な倍率と秒数。
     * @param enabled （引数）通常対戦と通常攻撃の間合い課題でtrue。他の練習ではfalse。 */
    void Configure(const SpacingSuccessBonusSettings& settings,bool enabled=true) {
        m_settings=settings.Validated();
        if (!enabled || !m_settings.invulnerabilityEnabled)m_invulnerableUntil=m_previousUntil=0;
        if (!enabled || !m_settings.fastAttackEnabled)m_attackUntil=0;
    }
    /** @brief （概要）スローと一時停止を反映済みの戦闘時計を進める。
     * @param seconds （引数）経過したシミュレーション秒数。 */
    void Advance(double seconds) {if(std::isfinite(seconds)&&seconds>0)m_clock+=seconds;}
    /** @brief （概要）実際の成功で残り時間を更新する。倍率・権利数は重ねない。 */
    void Grant() {
        if(m_settings.invulnerabilityEnabled) {
            if(m_invulnerableUntil<=m_clock) {
                m_previousFrom=m_invulnerableFrom;m_previousUntil=m_invulnerableUntil;
                m_invulnerableFrom=m_clock;
            }
            m_invulnerableUntil=m_clock+m_settings.invulnerabilitySeconds;
        }
        if(m_settings.fastAttackEnabled) {++m_generation;m_attackUntil=m_clock+m_settings.attackSeconds;}
    }
    /** @brief （概要）フレーム内の実接触時点で無敵だったかを返す。
     * @param secondsBeforeNow （引数）更新末尾から接触まで遡る戦闘秒数。
     * @return （戻り値）無敵区間内ならtrue。成功より前の接触は防がない。 */
    bool Invulnerable(double secondsBeforeNow=0) const {
        const double at=m_clock-(std::max)(0.,secondsBeforeNow);
        return (at>=m_invulnerableFrom && at<m_invulnerableUntil) || (at>=m_previousFrom && at<m_previousUntil);
    }
    /** @brief （概要）未消費で期限内の高速反撃権利があるか。 */
    bool AttackReady() const {return m_attackUntil>m_clock;}
    /** @brief （概要）無敵の開始・終了を滑らかに伝える0～1の表示量。効果の有効時間は変更しない。 */
    float InvulnerabilityGlow() const {
        if(!Invulnerable())return 0;
        /** @details （詳細）0.035は登場、0.07は退場のフェード時間（戦闘秒）。明るさだけを変え、無敵区間の開始・終了は延長しない。値は従来の見た目を維持する調整値。 */
        return static_cast<float>(std::clamp((std::min)((m_clock-m_invulnerableFrom)/.035,(m_invulnerableUntil-m_clock)/.07),0.,1.));
    }
    /** @brief （概要）開始リングの拡大に使う無敵開始後の戦闘秒数。 */
    float InvulnerabilityAge() const {return static_cast<float>((std::max)(0.,m_clock-m_invulnerableFrom));}
    /** @brief （概要）攻撃開始時に固定する速度倍率。権利がなければ1。 */
    float Multiplier() const {return AttackReady() ? m_settings.attackMultiplier : 1.f;}
    /** @brief （概要）発射時の消費用に攻撃開始時点の権利番号を取得する。 */
    std::uint64_t Generation() const {return AttackReady() ? m_generation : 0;}
    /** @brief （概要）実際に発射した攻撃の権利だけを消費する。
     * @param generation （引数）開始時に固定した番号。途中で再付与された新しい権利は消費しない。 */
    void Consume(std::uint64_t generation) {if(generation && generation==m_generation)m_attackUntil=0;}
    /** @brief （概要）時計と権利を破棄する。編集画面からの解除でも、進行中の古い攻撃へ権利番号を再利用しない。 */
    void Reset() {const auto next=m_generation+1;*this={};m_generation=next;}
};
