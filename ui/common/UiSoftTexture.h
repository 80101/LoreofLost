/** @file
 * @brief （概要）既存UI画像からぼかした画像を用意し、決着演出などの柔らかい表示へ使う。
 */
#pragma once
#include <array>
#include <algorithm>
#include <d3d11.h>
#include <wrl/client.h>

/** @brief （概要）既存の透過画像から、にじみ演出用の平滑化段階をメモリ上に用意する。
 * @details （詳細）画像ファイルは追加せず、縮小した段階を拡大表示してぼかしから鮮明への変化に使う。 */
class UiSoftTexture {
    std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>,7> m_levels{};
    int m_count=0; ///< @brief （概要）元画像を含め、正常に準備できた段階数。
public:
    /** @brief （概要）初期化時に一度だけ、透明度を考慮した縮小画像を準備する。
     * @param device （引数）画像を保持する描画装置。
     * @param context （引数）元画像を読み出す描画コンテキスト。
     * @param source （引数）既存の透過PNGを読み込んだ画像。
     * @return （戻り値）平滑化段階を作成できた場合はtrue。失敗時も元画像を使用できる。 */
    bool Initialize(ID3D11Device* device,ID3D11DeviceContext* context,ID3D11ShaderResourceView* source);
    /** @brief （概要）利用可能な最大の平滑化段階を取得する。
     * @return （戻り値）0は元画像のみ。大きいほど柔らかい画像。 */
    int MaxLevel() const {return (std::max)(0,m_count-1);}
    /** @brief （概要）指定段階の表示用画像を取得する。
     * @param level （引数）0なら元画像。範囲外は準備済みの範囲へ制限する。
     * @return （戻り値）表示用画像。元画像もない場合はnullptr。 */
    ID3D11ShaderResourceView* Get(int level) const {return m_count ? m_levels[(std::clamp)(level,0,m_count-1)].Get() : nullptr;}
};
