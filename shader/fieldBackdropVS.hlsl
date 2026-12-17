/** @file
 * @brief （概要）森と外周表示の頂点をワールド・ビュー・射影行列で画面へ変換する。
 */
#include "common.hlsl"

/** @brief （概要）遠景描画用の四角形を画面全体へ配置する。 */
PS_IN main(VS_IN input)
{
    PS_IN output;
    output.Position = float4(input.Position.xy, 0.999f, 1.0f);
    output.TexCoord = input.TexCoord;
    output.Diffuse = float4(1, 1, 1, 1);
    return output;
}
