/** @file
 * @brief （概要）矢などの画像・材質へ指定の色と透明度を反映する。
 */
#include "common.hlsl"

Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

cbuffer ProjectileTintBuffer : register(b8)
{
    float4 ProjectileTint;
    float4 ProjectileGlow;
}

float4 main(in PS_IN In) : SV_Target
{
    float4 color;
    if (Material.TextureEnable)
        color = g_Texture.Sample(g_SamplerState, In.TexCoord) * In.Diffuse;
    else
        color = In.Diffuse;

    if (ProjectileGlow.x > 0.5f)
    {
        /** @brief （概要）拡大した矢モデルを陣営色の半透明な光として描く。 */
        color.rgb = ProjectileTint.rgb;
        color.a *= ProjectileGlow.y;
    }
    else
    {
        color.rgb *= ProjectileTint.rgb;
        color.a *= ProjectileTint.a;
    }
    return color;
}
