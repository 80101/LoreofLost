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