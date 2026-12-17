/** @file
 * @brief （概要）森の画像・外周の影・霧を、設定した色と不透明度で表示する。
 */
#include "common.hlsl"

Texture2D Forest : register(t0);
Texture2D MapOutline : register(t1);
SamplerState BackdropSampler : register(s0);
cbuffer BackdropParameters : register(b8)
{
    row_major float4x4 InverseViewProjection;
    float4 MapBounds;
    float4 Settings;
    float4 Appearance;
    float4 Visibility;
    float4 Silhouette;
};

/** @brief （概要）地図画像の透明度から、矩形ではない実際の地形輪郭を読む。 */
float Outline(float2 uv)
{
    float outline = 0;
    // @details （詳細）対戦では探索マップの形を流用せず、アリーナ外周に合う輪郭を距離から作る。
    if (Silhouette.x > 0.5f)
    {
        float radius = Silhouette.y;
        float2 q = abs(uv - 0.5f) - (0.5f - radius);
        float distance = length(max(q, 0)) + min(max(q.x, q.y), 0) - radius;
        outline = 1 - smoothstep(-Silhouette.z, Silhouette.z, distance);
    }
    else
    {
        float inside = step(0, uv.x) * step(0, uv.y) * step(uv.x, 1) * step(uv.y, 1);
        outline = MapOutline.SampleLevel(BackdropSampler, saturate(uv), 0).a * inside;
    }
    return outline;
}

/** @brief （概要）輪郭を周囲へぼかし、外周の柔らかい影と霧の幅を作る。 */
float BlurOutline(float2 uv, float radius)
{
    float value = Outline(uv) * 4;
    value += (Outline(uv + float2(radius, 0)) + Outline(uv - float2(radius, 0)) +
        Outline(uv + float2(0, radius)) + Outline(uv - float2(0, radius))) * 2;
    value += Outline(uv + float2(radius, radius)) + Outline(uv + float2(-radius, radius)) +
        Outline(uv + float2(radius, -radius)) + Outline(uv - float2(radius, radius));
    return value / 16;
}

float4 main(PS_IN input) : SV_Target
{
    float2 clip = input.TexCoord * float2(2, -2) + float2(-1, 1);
    float4 nearPoint = mul(float4(clip, 0, 1), InverseViewProjection);
    float4 farPoint = mul(float4(clip, 1, 1), InverseViewProjection);
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;
    float3 ray = farPoint.xyz - nearPoint.xyz;
    float planeY = Settings.w > 0.5f ? Settings.y : Settings.x;
    // @details （詳細）水平に近い視線でも異常な座標を作らず、暗い霧へつなぐ。
    float downward = abs(ray.y) > 0.00001f ? ray.y : -0.00001f;
    float t = max(0, (planeY - nearPoint.y) / downward);
    float3 world = nearPoint.xyz + ray * t;
    float2 uv = float2((world.x - MapBounds.x) * MapBounds.z, (MapBounds.y - world.z) * MapBounds.w);
    float nearMask = BlurOutline(uv, 0.025f);
    float wideMask = BlurOutline(uv, 0.085f);
    const float3 fogColor = float3(0.10f, 0.16f, 0.135f);
    if (Settings.w > 0.5f)
    {
        // @details （詳細）霧は外周だけに薄く重ねる。地形中央やキャラクターは覆わない。
        float rim = saturate(wideMask - Outline(uv) * 0.8f);
        return float4(fogColor, saturate(rim * 0.18f * Appearance.w));
    }
    float shadow = Visibility.y * nearMask * Appearance.z;
    // @details （詳細）森を非表示にしても、外周の影だけは独立して重ねられる。
    if (Visibility.x < 0.5f) return float4(float3(0.02f, 0.04f, 0.03f), shadow);
    // @details （詳細）森は地形より低い位置へ投影し、カメラ移動時の視差を作る。
    float2 forestUV = world.xz / (Settings.z * max(0.1f, Appearance.y));
    forestUV = 1 - abs(frac(forestUV * 0.5f) * 2 - 1);
    float3 forest = Forest.Sample(BackdropSampler, forestUV).rgb * float3(0.78f, 0.86f, 0.82f) * Appearance.x;
    forest *= 1 - shadow;
    float distanceOutside = length(max(abs(uv - 0.5f) - 0.5f, 0));
    float haze = saturate(lerp(0.10f, 0.62f, smoothstep(0.1f, 1.2f, distanceOutside)) * Appearance.w * Visibility.z);
    forest = lerp(forest, fogColor, haze);
    return float4(forest, 1);
}
