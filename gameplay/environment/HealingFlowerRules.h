/** @file
 * @brief （概要）回復花の成長・取得・再生と、HP回復量の規則。
 * @details （詳細）秒で進む純粋な状態。描画、入力、勝利条件用の資源数には依存しない。
 */
#pragma once
#include <algorithm>
#include <cmath>

namespace HealingFlowerRules
{
    inline constexpr int kHealAmount = 50; ///< @brief （概要）通常攻撃で取得した側の回復HP。最大HPを超えない。
    inline constexpr float kInitialGrowSeconds = 8.f; ///< @brief （概要）開戦後、最初に満開になるまでの秒数。
    inline constexpr float kRegrowSeconds = 18.f; ///< @brief （概要）取得から次の満開までの秒数。両陣営に共通。
    inline constexpr float kOpeningSeconds = 2.f; ///< @brief （概要）成長待ちの最後に、つぼみから満開へ補間する秒数。
    /** @brief （概要）待ち秒数を0.1～120秒へ制限する。非有限値は従来値へ戻す。
     * @param value （引数）設定値（秒）。
     * @param fallback （引数）不正値に使う既定秒数。 */
    inline float ValidSeconds(float value,float fallback) { return std::isfinite(value) ? std::clamp(value,.1f,120.f) : fallback; }
    /** @brief （概要）開花の光だけを調整する。成長時間と取得判定には影響しない。 */
    struct BloomAppearance
    {
        bool enabled=true; ///< @brief （概要）開花前後の光全体の表示ON/OFF。取得光とは独立。
        float scale=1.f,strength=1.f; ///< @brief （概要）光のワールド寸法と濃さの全体倍率。
        float bud=.2f,preview=.9f,bloom=1.f,ready=.4f,pollen=.65f; ///< @brief （概要）待機・下降・開花・満開・花粉の濃さ（0～1）。
        float height=42.f; ///< @brief （概要）下降光の開始高さ（つぼみ中心からのワールド単位）。
        float burstSeconds=.55f,pulseSeconds=2.4f; ///< @brief （概要）開花光の表示秒数・満開時の明滅周期秒数。
        /** @brief （概要）描画・保存前に範囲と非有限値を補正する。 */
        BloomAppearance Validated() const
        {
            auto v=*this;
            const auto clean=[](float x,float lo,float hi,float fallback){return std::isfinite(x) ? std::clamp(x,lo,hi) : fallback;};
            v.scale=clean(v.scale,.1f,3,1);v.strength=clean(v.strength,0,2,1);
            v.bud=clean(v.bud,0,1,.2f);v.preview=clean(v.preview,0,1,.9f);v.bloom=clean(v.bloom,0,1,1);
            v.ready=clean(v.ready,0,1,.4f);v.pollen=clean(v.pollen,0,1,.65f);
            v.height=clean(v.height,5,120,42);v.burstSeconds=clean(v.burstSeconds,.1f,2,.55f);v.pulseSeconds=clean(v.pulseSeconds,.3f,8,2.4f);
            return v;
        }
    };

    /** @brief （概要）花1株の寿命と世代を管理し、古い矢による再取得を防ぐ。 */
    struct Growth
    {
        float remaining = kInitialGrowSeconds; ///< @brief （概要）満開までのシミュレーション秒。停止中は進めない。
        int generation = 0; ///< @brief （概要）満開になった回数。攻撃開始・発射・命中で一致を確認する。
        bool enabled = false; ///< @brief （概要）通常対戦と回復花の練習課題で有効。他の課題では生成・取得しない。
        float initialSeconds=kInitialGrowSeconds,regrowSeconds=kRegrowSeconds; ///< @brief （概要）設定から受け取る初回・再開花の秒数。
        float waitDuration=kInitialGrowSeconds; ///< @brief （概要）現在の成長周期の総秒数。途中変更時に経過済み時間を保持する。
        bool firstGrowth=true; ///< @brief （概要）最初の開花までtrue。取得後は再開花間隔を使う。
        float readyAge=0; ///< @brief （概要）満開後のシミュレーション秒。描画回数に依存しない発光用時計。

        /** @brief （概要）設定変更を待ち時間へ反映し、経過済み時間を維持する。
         * @param initial （引数）開戦から最初の満開までの秒数。
         * @param regrow （引数）取得から次の満開までの秒数。
         * @details （詳細）短縮で満開になった場合だけ世代を一度増やす。満開済みの花をつぼみに戻さない。 */
        void Configure(float initial,float regrow)
        {
            initialSeconds=ValidSeconds(initial,kInitialGrowSeconds);regrowSeconds=ValidSeconds(regrow,kRegrowSeconds);
            const float duration=firstGrowth ? initialSeconds : regrowSeconds;
            if(enabled && remaining>0 && duration!=waitDuration)
            {
                remaining=(std::max)(0.f,duration-(waitDuration-remaining));
                if(remaining==0){++generation;readyAge=0;}
            }
            waitDuration=duration;
        }

        /** @brief （概要）再戦時の成長を初期化する。矢は呼び出し側が先に破棄する。
         * @param active （引数）この試合で回復花を使うか。 */
        void Reset(bool active) { enabled=active;firstGrowth=true;waitDuration=initialSeconds;remaining=waitDuration;generation=0;readyAge=0; }
        /** @brief （概要）経過秒を進め、満開になった瞬間だけ世代を増やす。
         * @param seconds （引数）戦闘・移動と同じ時間倍率を適用済みの秒数。 */
        void Advance(float seconds)
        {
            if (!enabled || !std::isfinite(seconds) || seconds<=0) return;
            if(remaining<=0){readyAge+=seconds;return;}
            const float before=remaining;
            remaining=(std::max)(0.f,remaining-seconds);
            if (remaining==0) {++generation;readyAge=(std::max)(0.f,seconds-before);}
        }
        bool Ready() const { return enabled && remaining<=0; }
        /** @brief （概要）開花アニメーションの位置を0～1で返す。待ち時間はつぼみを保つ。 */
        float OpenFraction() const { return enabled ? std::clamp(1.f-remaining/(std::min)(kOpeningSeconds,waitDuration),0.f,1.f) : 0.f; }
        /** @brief （概要）同じ満開世代に先着した通常矢だけが花を取得する。
         * @param expectedGeneration （引数）矢が発射時に記録した世代。
         * @return （戻り値）取得できた場合だけtrue。二重取得や古い矢はfalse。 */
        bool TryHarvest(int expectedGeneration)
        {
            if (!Ready() || generation!=expectedGeneration) return false;
            firstGrowth=false;waitDuration=regrowSeconds;remaining=waitDuration;readyAge=0;return true;
        }
    };

    /** @brief （概要）回復後のHPを求める。死亡したキャラクターは復活させない。
     * @param hp （引数）命中確定時の現在HP。
     * @param maxHp （引数）そのキャラクターの最大HP。
     * @return （戻り値）生存中だけ50回復し、最大HPで止めた値。 */
    inline int HealedHP(int hp,int maxHp)
    {
        if (hp<=0) return hp;
        return hp+(std::min)(kHealAmount,(std::max)(0,maxHp-hp));
    }
}
