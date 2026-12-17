/** @file
 * @brief （概要）対戦シーン間で共有するセル安全性・隣接接続・到達領域の固定地形データ。
 */
#pragma once
#include "BattleMoveGoal.h"

/** @brief （概要）1対1の壁クリック補正に使う、シーン間で共有する固定地形データ。
 * @details （詳細）生成完了後はconstで公開する。セル番号はz*width+x。
 * region=-1は安全な中心として採用しなかったセル。領域は接続の存在だけを表し、移動経路ではない。 */
struct BattleNavigationData {
    std::vector<BattleMoveGoal::Point> centers; ///< @brief （概要）セル中心のXZ。単位はワールド単位。
    std::vector<std::vector<int>> links; ///< @brief （概要）身体が通れることを確認済みの隣接セル番号。往復を保持する。
    std::vector<int> region; ///< @brief （概要）セルから領域番号への対応。安全でない中心は-1。
    std::vector<std::vector<int>> regions; ///< @brief （概要）領域ごとのセル番号。生成時の幅優先探索順を保持する。
};
