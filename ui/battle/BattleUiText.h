/** @file
 * @brief （概要）対戦UIで使うUTF-8文字列の受け渡し。
 */
#pragma once
/** @brief （概要）対戦UIの文字表現だけを扱い、設定の保存処理には依存しない。 */
namespace BattleUiDetail {
/** @brief （概要）UTF-8リテラルを既存の描画APIへ渡す。
 * @param text （引数）charまたはchar8_tの文字列。
 * @return （戻り値）同じ文字列のバイト表現。 */
template <typename Character>
inline const char* UiUtf8(const Character* text) noexcept
{
    return reinterpret_cast<const char*>(text);
}
}
