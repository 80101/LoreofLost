/** @file
 * @brief （概要）関節変形したモデルを光源のビュー・射影行列で変換し、影用の深度へ描く。
 */
#include "common.hlsl"

/** @brief （概要）通常描画と同じ骨格の姿勢を使い、光から見た位置に変換する。 */
PS_IN main(VSONESKIN_IN input)
{
    PS_IN output;
    float4x4 bones = (float4x4)0;
    float weightSum = 0.0;
    for (int i = 0; i < 4; ++i)
    {
        if (input.BoneIndex[i] >= 0 && input.BoneIndex[i] < MAX_BONE && input.BoneWeight[i] > 0.0)
        {
            bones += BoneMatrix[input.BoneIndex[i]] * input.BoneWeight[i];
            weightSum += input.BoneWeight[i];
        }
    }
    float4 position = weightSum > 0.0 ? mul(input.Position, bones / weightSum) : input.Position;
    output.Position = mul(mul(mul(position, World), View), Projection);
    output.TexCoord = input.TexCoord;
    output.Diffuse = input.Diffuse * Material.Diffuse;
    return output;
}
