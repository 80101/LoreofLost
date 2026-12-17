/** @file
 * @brief （概要）関節変形を反映し、法線方向へ膨張させた輪郭用の頂点を画面へ渡す。
 */
#include "common.hlsl"

PS_IN main(in VSONESKIN_IN In)
{
    PS_IN Out;

    float4x4 skin = (float4x4) 0;
    float weightSum = 0.0f;
    for (int i = 0; i < 4; ++i)
    {
        const int boneIndex = In.BoneIndex[i];
        const float weight = In.BoneWeight[i];
        if (boneIndex >= 0 && boneIndex < MAX_BONE && weight > 0.0f)
        {
            skin += BoneMatrix[boneIndex] * weight;
            weightSum += weight;
        }
    }

    float4 position = In.Position;
    float4 normal = float4(In.Normal.xyz, 0.0f);
    if (weightSum > 0.0f)
    {
        skin /= weightSum;
        position = mul(position, skin);
        normal = mul(normal, skin);
    }

    float3 worldPosition = mul(position, World).xyz;
    const float3 worldNormal = normalize(mul(normal, World).xyz);
    worldPosition += worldNormal * OutlineWidth;

    Out.Position = mul(float4(worldPosition, 1.0f), mul(View, Projection));
    Out.Position.z += OutlineDepthOffset * Out.Position.w;
    Out.Diffuse = OutlineColor;
    Out.TexCoord = In.TexCoord;
    return Out;
}
