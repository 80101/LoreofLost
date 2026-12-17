/** @file
 * @brief （概要）輪郭用の一定色を出力する。形状の膨張は頂点段が担当する。
 */
#include "common.hlsl"

float4 main(in PS_IN In) : SV_Target
{
    return In.Diffuse;
}