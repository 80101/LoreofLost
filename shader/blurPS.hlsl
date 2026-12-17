/** @file
 * @brief （概要）画像の一方向の近傍をサンプリングしてぼかすピクセルシェーダー。
 */
#include "common.hlsl"

Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

cbuffer BlurBuffer : register(b8)
{
    float2 TexelSize;
    float2 BlurDirection;
};

float4 main(in PS_IN In) : SV_Target
{
    float2 uv = In.TexCoord;

    /** @details （詳細）中心と±1・±2テクセルの5点を使う分離ぼかし。
     * 重みは順に0.06136・0.24477・0.38774・0.24477・0.06136で、合計1にして一定色の明るさを保つ。
     * BlurDirectionで横・縦を切り替える。
     */
    float4 color = 0.0f;

    color += g_Texture.Sample(
        g_SamplerState,
        uv - BlurDirection * TexelSize * 2.0f
    ) * 0.06136f;

    color += g_Texture.Sample(
        g_SamplerState,
        uv - BlurDirection * TexelSize
    ) * 0.24477f;

    color += g_Texture.Sample(
        g_SamplerState,
        uv
    ) * 0.38774f;

    color += g_Texture.Sample(
        g_SamplerState,
        uv + BlurDirection * TexelSize
    ) * 0.24477f;

    color += g_Texture.Sample(
        g_SamplerState,
        uv + BlurDirection * TexelSize * 2.0f
    ) * 0.06136f;

    return color;
}