/** @file
 * @brief （概要）探索の固定パラメータ。実行中の状態は保持しない。
 */
#pragma once
/** @brief （概要）フィールドの既存の操作・選択・演出定数。値は変更しない。 */
namespace FieldDetail {
    constexpr float kMoveSpeed = 145.0f;
    constexpr float kGuardianPickRadiusScale = 1.5f; ///< @brief （概要）敵の選択をしやすくするクリック判定の半径倍率。
    constexpr float kTurnSpeed = 14.0f; ///< @brief （概要）向きを滑らかに変える速度。
    constexpr float kSimultaneousWindow = 0.05f;
    constexpr float kSelectedOutlineSeconds = 0.45f;
    constexpr float kHoverOutlineWidth = 0.8f;
    constexpr float kSelectedOutlineWidth = 3.5f;
}
