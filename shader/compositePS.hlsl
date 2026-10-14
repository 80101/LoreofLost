#include "common.hlsl"

Texture2D g_SceneTexture : register(t0);
Texture2D g_BloomTexture : register(t1);

SamplerState g_SamplerState : register(s0);

cbuffer CompositeBuffer : register(b9)
{
    float BloomIntensity;
    float3 Padding2;
};

float4 main(in PS_IN In) : SV_Target
{
    float4 sceneColor =
        g_SceneTexture.Sample(
            g_SamplerState,
            In.TexCoord
        );

    float4 bloomColor =
        g_BloomTexture.Sample(
            g_SamplerState,
            In.TexCoord
        );

    float4 finalColor =
        sceneColor +
        bloomColor * BloomIntensity;

    finalColor.a = sceneColor.a;

    return finalColor;
}