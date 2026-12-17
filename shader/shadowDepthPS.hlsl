/** @file
 * @brief （概要）光源から見た形状を深度描画するためのピクセル段。画面への色描画とは分ける。
 */
#include "common.hlsl"
Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

/** @brief （概要）透明な部分を除いて、キャラクターの深さを影用画像へ書き込む。 */
void main(PS_IN input)
{
    if (Material.TextureEnable)
        clip(g_Texture.Sample(g_SamplerState, input.TexCoord).a * input.Diffuse.a - 0.25);
}
