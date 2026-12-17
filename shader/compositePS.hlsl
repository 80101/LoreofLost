/** @file
 * @brief （概要）世界画像とブルームを合成し、指定量だけ彩度を下げる。
 */
#include "common.hlsl"

Texture2D g_SceneTexture : register(t0);
Texture2D g_BloomTexture : register(t1);

SamplerState g_SamplerState : register(s0);

cbuffer CompositeBuffer : register(b9)
{
    float BloomIntensity;
    float Desaturation; // 世界の成功演出だけに使用。UIはこの合成後に描画する。
    float2 Padding2;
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

    /** @details （詳細）0.2126・0.7152・0.0722はRec.709/sRGB原色の線形RGBに対する輝度重み。
     * 和は1。
     * 入力がガンマ符号値の場合は物理輝度と一致しないため、ここでは既存描画に対する減彩度の見た目を維持する。
     */
    const float luminance = dot(finalColor.rgb, float3(0.2126, 0.7152, 0.0722));
    finalColor.rgb = lerp(finalColor.rgb, luminance.xxx, saturate(Desaturation));
    finalColor.a = sceneColor.a;

    return finalColor;
}
