/** @file
 * @brief （概要）対戦ステージの床・陣地・装飾の配置設定と、実行時に使う境界を定義する。
 */
#pragma once
#include <algorithm>

/** @brief （概要）試合で使うマップの種類と陣地境界を保持する。 */
struct ArenaMapSettings
{
	int map = 0; ///< @brief （概要）0は従来のマップ、1は中立地帯のあるマップ。
	float oldBoundary = 0.0f; ///< @brief （概要）従来マップの境界X座標。
	float leftFraction = 0.25f; ///< @brief （概要）左端からプレイヤー陣地の境界までの割合。
	float rightFraction = 0.75f; ///< @brief （概要）左端から敵陣の境界までの割合。
	float minX = -295.0f; ///< @brief （概要）実際のフィールド左端。
	float maxX = 295.0f; ///< @brief （概要）実際のフィールド右端。
	/** @brief （概要）プレイヤー陣地の右端を返す。
	 *  @return （戻り値）AIが侵入するとペナルティを受ける境界。 */
	float Left() const { return map == 0 ? oldBoundary : minX + (maxX - minX) * leftFraction; }
	/** @brief （概要）敵陣地の左端を返す。
	 *  @return （戻り値）プレイヤーが侵入するとペナルティを受ける境界。 */
	float Right() const { return map == 0 ? oldBoundary : minX + (maxX - minX) * rightFraction; }
};
