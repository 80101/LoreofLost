/** @file
 * @brief （概要）命中・資源取得・Q空振りなどの演出を支える、時刻・判定結果の状態と計算。
 */
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <cmath>

/** @brief （概要）描画やダメージ計算から独立したQの結果記録と防御SEの再生制限。 */
namespace CombatFeedback {
/** @brief （概要）同時・連続防御のSEだけを実時間0.1秒間隔に制限する。防御判定や光の数は変更しない。 */
class GuardSoundGate {
    float m_remaining=0;
public:
    /** @brief （概要）一時停止を除く実経過秒数で待ち時間を進める。
     * @param seconds （引数）前回更新からの実秒数。 */
    void Advance(float seconds) {if(std::isfinite(seconds)&&seconds>0)m_remaining=(std::max)(0.f,m_remaining-seconds);}
    /** @brief （概要）再生可能なら待ち時間を確保する。
     * @return （戻り値）今回だけ防御音を再生してよい場合はtrue。 */
    /** @details （詳細）0.1は防御SEを再生してから次を許可するまでの実秒数。音の長さや無敵時間ではなく、同時命中の音の重なりを制限する。 */
    bool TryPlay() {if(m_remaining>0)return false;m_remaining=.1f;return true;}
    /** @brief （概要）再戦・決着へ再生制限を持ち越さない。 */
    void Reset() {m_remaining=0;}
};
/** @brief （概要）発射から飛翔終了まで、接触ではなく成立した結果だけを記録する。 */
class QOutcomes {
    struct Entry {
        std::uint64_t order; ///< @brief （概要）通常矢と共有する発射順序から得た一意の識別番号。
        bool succeeded=false; ///< @brief （概要）ダメージまたは資源取得が一度でも成立したか。
    };
    std::vector<Entry> m_entries;
public:
    /** @brief （概要）新しいQの結果記録を開始する。
     * @param order （引数）この試合内で一意の発射識別番号。 */
    void Begin(std::uint64_t order) {
        if (std::none_of(m_entries.begin(),m_entries.end(),[=](const Entry& e){return e.order==order;}))
            m_entries.push_back({order,false});
    }
    /** @brief （概要）時刻順の戦闘解決で成立した命中を記録する。
     * @param order （引数）成功したQの発射識別番号。 */
    void Succeed(std::uint64_t order) {
        for (auto& e:m_entries) if (e.order==order) {e.succeeded=true;return;}
    }
    /** @brief （概要）同じフレームの命中結果を解決した後、飛翔終了の記録を取り出す。
     * @param order （引数）終了したQの発射識別番号。
     * @return （戻り値）有効命中が一度もなかった場合だけtrue。未登録・二重終了はfalse。 */
    bool Finish(std::uint64_t order) {
        const auto i=std::find_if(m_entries.begin(),m_entries.end(),[=](const Entry& e){return e.order==order;});
        if (i==m_entries.end()) return false;
        const bool missed=!i->succeeded;
        m_entries.erase(i);
        return missed;
    }
    /** @brief （概要）再戦や決着時に未終了の記録を破棄し、空振り通知を持ち越さない。 */
    void Clear() {m_entries.clear();}
};
}
