/** @file
 * @brief （概要）探索の固定パラメータ。実行中の状態は保持しない。
 */
#pragma once
/** @brief （概要）フィールドの既存の操作・選択・演出定数。値は変更しない。 */
namespace FieldDetail {
    /** @details （詳細）移動速度145は1秒当たりのワールド距離。
     * 0.05は同時扱いの時間幅（秒）、0.45は選択強調の秒数、0.8・3.5は輪郭の幅。
     * 数値の選定経緯は未記録で、従来の操作感を保つ。
     */
    constexpr float kMoveSpeed = 145.0f;
    constexpr float kGuardianPickRadiusScale = 1.5f; ///< @brief （概要）敵の選択をしやすくするクリック判定の半径倍率。
    constexpr float kTurnSpeed = 14.0f; ///< @brief （概要）向きを滑らかに変える速度。
    constexpr float kSimultaneousWindow = 0.05f;
    constexpr float kSelectedOutlineSeconds = 0.45f;
    constexpr float kHoverOutlineWidth = 0.8f;
    constexpr float kSelectedOutlineWidth = 3.5f;
}
