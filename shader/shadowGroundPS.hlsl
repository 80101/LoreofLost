#include "common.hlsl"
cbuffer ShadowBuffer : register(b8)
{
    matrix LightViewProjection;
    float4 ShadowSettings;
};
Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);
Texture2D<float> ShadowDepth : register(t1);
SamplerComparisonState ShadowSampler : register(s1);
struct SHADOW_GROUND_IN
{
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float2 TexCoord : TEXCOORD0;
    float4 LightPosition : TEXCOORD1;
};

/** @brief （概要）地面の深さとキャラクターの深さを比較し、影の端を少しぼかす。 */
float4 main(SHADOW_GROUND_IN input) : SV_Target
{
    float4 color = Material.TextureEnable ? g_Texture.Sample(g_SamplerState, input.TexCoord) * input.Diffuse : input.Diffuse;
    float3 projected = input.LightPosition.xyz / input.LightPosition.w;
    float2 uv = float2(projected.x * 0.5 + 0.5, 0.5 - projected.y * 0.5);
    if (projected.z >= 0.0 && projected.z <= 1.0 && all(uv >= 0.0) && all(uv <= 1.0))
    {
        float lit = 0.0;
        [unroll] for (int y = -1; y <= 1; ++y)
        {
            [unroll] for (int x = -1; x <= 1; ++x)
                lit += ShadowDepth.SampleCmpLevelZero(ShadowSampler, uv + float2(x, y) * ShadowSettings.x,
                    projected.z - ShadowSettings.y);
        }
        color.rgb *= 1.0 - ShadowSettings.z * (1.0 - lit / 9.0);
    }
    return color;
}
