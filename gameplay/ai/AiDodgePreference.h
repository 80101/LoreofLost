/** @file
 * @brief （概要）Q回避の安全評価を維持した、同程度の候補間の左方向優先。
 */
#pragma once
#include <cmath>
#include <cstddef>

namespace AiDodgePreference {
    /** @brief （概要）通行可能と確認済みの回避候補。位置・経路・設定は呼び出し側が所有する。 */
    struct Candidate {
        float cost=0; ///< @brief （概要）従来の総コスト。小さいほど有利。
        float qPenetration=0; ///< @brief （概要）Q到達時の射線からの不足距離。0なら射線を離れられる。単位はワールド距離。
        float territoryDepth=0; ///< @brief （概要）相手陣地への侵入深さ。0なら侵入なし。単位はワールド距離。
        bool nearWall=false; ///< @brief （概要）身体半径に10単位の余裕を加えた通行判定に失敗する壁際か。
        float leftward=0; ///< @brief （概要）カメラ基準の移動方向の左成分（-1～1）。正なら画面左、静止は0。
    };
    /** @brief （概要）まず従来の最小コストを確定し、安全性を悪化させない近接候補から左寄りを選ぶ。
     * @param candidates （引数）壁・範囲外・直線通行の検査を通った候補の配列。
     * @param count （引数）候補数。0なら候補なし。
     * @return （戻り値）選んだ添字。有限な候補がなければcount。
     * @details （詳細）左優先はAIの癖であり、人間の利き手を再現したものではない。
     * 最小コストとの差1点以内（既存の移動コストで10ワールド単位相当）だけを同程度とする。
     * 全候補でQに当たりそうなら従来の最小コストをそのまま採用する。
     * 比較基準を固定し、候補順による許容コストの累積を防ぐ。 */
    inline std::size_t Select(const Candidate* candidates,std::size_t count) {
        std::size_t minimum=count;
        for(std::size_t i=0;i<count;++i)
            if(std::isfinite(candidates[i].cost) &&
                (minimum==count || candidates[i].cost<candidates[minimum].cost))minimum=i;
        if(minimum==count || candidates[minimum].qPenetration>0)return minimum;
        constexpr float comparableCost=1.f; ///< @brief （概要）左を選ぶために許容する総コスト差。安全条件の差には使わない。
        constexpr float directionTolerance=.0001f; ///< @brief （概要）方向成分の丸め誤差で同じ左向き候補を入れ替えない無次元の閾値。
        std::size_t best=minimum;
        float left=candidates[minimum].leftward>0 ? candidates[minimum].leftward : 0;
        for(std::size_t i=0;i<count;++i){
            const auto& candidate=candidates[i];const auto& baseline=candidates[minimum];
            if(!std::isfinite(candidate.cost) || candidate.cost>baseline.cost+comparableCost ||
                candidate.qPenetration>0 || candidate.territoryDepth>baseline.territoryDepth ||
                (candidate.nearWall&&!baseline.nearWall))continue;
            if(candidate.leftward>left+directionTolerance){best=i;left=candidate.leftward;}
        }
        return best;
    }
}
