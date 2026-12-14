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

    /** @brief （概要）花1株の寿命と世代を管理し、古い矢による再取得を防ぐ。 */
    struct Growth
    {
        float remaining = kInitialGrowSeconds; ///< @brief （概要）満開までのシミュレーション秒。停止中は進めない。
        int generation = 0; ///< @brief （概要）満開になった回数。攻撃開始・発射・命中で一致を確認する。
        bool enabled = false; ///< @brief （概要）通常対戦だけ有効。既存の練習には追加しない。

        /** @brief （概要）再戦時の成長を初期化する。矢は呼び出し側が先に破棄する。
         * @param active （引数）この試合で回復花を使うか。 */
        void Reset(bool active) { enabled=active; remaining=kInitialGrowSeconds; generation=0; }
        /** @brief （概要）経過秒を進め、満開になった瞬間だけ世代を増やす。
         * @param seconds （引数）戦闘・移動と同じ時間倍率を適用済みの秒数。 */
        void Advance(float seconds)
        {
            if (!enabled || remaining<=0 || !std::isfinite(seconds) || seconds<=0) return;
            remaining=(std::max)(0.f,remaining-seconds);
            if (remaining==0) ++generation;
        }
        bool Ready() const { return enabled && remaining<=0; }
        /** @brief （概要）開花アニメーションの位置を0～1で返す。待ち時間はつぼみを保つ。 */
        float OpenFraction() const { return enabled ? std::clamp(1.f-remaining/kOpeningSeconds,0.f,1.f) : 0.f; }
        /** @brief （概要）同じ満開世代に先着した通常矢だけが花を取得する。
         * @param expectedGeneration （引数）矢が発射時に記録した世代。
         * @return （戻り値）取得できた場合だけtrue。二重取得や古い矢はfalse。 */
        bool TryHarvest(int expectedGeneration)
        {
            if (!Ready() || generation!=expectedGeneration) return false;
            remaining=kRegrowSeconds; return true;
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
