/** @file
 * @brief （概要）静的モデルの頂点を法線方向へ膨張させ、輪郭として描く。
 */
#include "common.hlsl"

PS_IN main(in VS_IN In)
{
    PS_IN Out;

    // ワールド空間の法線
    float3 worldNormal =
        normalize(
            mul(
                float4(In.Normal.xyz, 0.0f),
                World
            ).xyz
        );

    // ワールド座標
    float3 worldPosition =
        mul(
            float4(In.Position.xyz, 1.0f),
            World
        ).xyz;

    // 法線方向に膨らませる
    worldPosition += worldNormal * OutlineWidth;

    // ワールド → ビュー → プロジェクション
    Out.Position =
        mul(
            float4(worldPosition, 1.0f),
            mul(View, Projection)
        );

    // =====================================
    // Depthを奥へずらす
    // =====================================

    Out.Position.z += OutlineDepthOffset * Out.Position.w;

    Out.Diffuse = OutlineColor;
    Out.TexCoord = In.TexCoord;

    return Out;
}