/** @file
 * @brief （概要）地面頂点の画面位置と、光源視点での影参照座標を計算する。
 */
#include "common.hlsl"
cbuffer ShadowBuffer : register(b8)
{
    matrix LightViewProjection;
    float4 ShadowSettings;
};
struct SHADOW_GROUND_IN
{
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float2 TexCoord : TEXCOORD0;
    float4 LightPosition : TEXCOORD1;
};

/** @brief （概要）地面の通常の見た目と、光から見た座標を計算する。 */
SHADOW_GROUND_IN main(VS_IN input)
{
    SHADOW_GROUND_IN output;
    float3x3 normalMatrix = transpose(Inverse3x3(float3x3(World._11, World._12, World._13,
        World._21, World._22, World._23, World._31, World._32, World._33)));
    float3 worldNormal = normalize(mul(input.Normal.xyz, normalMatrix));
    float light = saturate(-dot(Light.Direction.xyz, worldNormal));
    output.Diffuse.xyz = input.Diffuse.xyz * Material.Diffuse.xyz * light * Light.Diffuse.xyz;
    output.Diffuse.xyz += input.Diffuse.xyz * Material.Ambient.xyz * Light.Ambient.xyz;
    output.Diffuse.xyz += Material.Emission.xyz;
    output.Diffuse.a = input.Diffuse.a * Material.Diffuse.a;
    float4 worldPosition = mul(input.Position, World);
    output.Position = mul(mul(worldPosition, View), Projection);
    output.LightPosition = mul(worldPosition, LightViewProjection);
    output.TexCoord = input.TexCoord;
    return output;
}
