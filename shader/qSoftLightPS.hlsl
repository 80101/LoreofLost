/** @file
 * @brief （概要）既存の白い粒へ陣営色と滑らかな半径減衰を付け、硬い円の輪郭を消す。
 */
#include "common.hlsl"
Texture2D lightTexture : register(t0);
SamplerState lightSampler : register(s0);
float4 main(PS_IN input) : SV_Target
{
    float radius=length(input.TexCoord*2-1);
    // @details （詳細）正規化半径0～1の外側を滑らかに透明にする。3乗で中央の芯と広い薄い光を両立する。
    float falloff=pow(saturate(1-radius*radius),3);
    float4 source=lightTexture.Sample(lightSampler,input.TexCoord);
    return float4(source.rgb*input.Diffuse.rgb,source.a*input.Diffuse.a*falloff);
}
