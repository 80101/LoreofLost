/** @file
 * @brief （概要）位置・法線をスキニングし、キャラクター照明用のワールド座標をピクセル段へ渡す。
 */
#include "common.hlsl"

struct CHARACTER_IN {
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float2 TexCoord : TEXCOORD0;
    float3 WorldNormal : TEXCOORD1;
    float3 WorldPosition : TEXCOORD2;
};

/** @brief （概要）位置と法線を同じボーン変形へ合わせ、ピクセル照明用の情報を出力する。
 * @details （詳細）法線は合成変形の逆転置を使う。小さいモデル倍率で逆行列が特異扱いにならないよう
 * 線形部分を共通倍率で正規化してから計算する。重みなし頂点はWorldだけを使う。 */
CHARACTER_IN main(VSONESKIN_IN input){
    float4x4 skin=(float4x4)0;float weightSum=0;
    for(int i=0;i<4;++i)if(input.BoneIndex[i]>=0 && input.BoneIndex[i]<MAX_BONE && input.BoneWeight[i]>0){
        skin+=BoneMatrix[input.BoneIndex[i]]*input.BoneWeight[i];weightSum+=input.BoneWeight[i];
    }
    float4x4 transform=World;
    if(weightSum>0)transform=mul(skin/weightSum,World);
    float4 worldPosition=mul(input.Position,transform);
    float3x3 linearTransform=(float3x3)transform;
    float magnitude=max(max(length(linearTransform[0]),length(linearTransform[1])),length(linearTransform[2]));
    float3x3 normalMatrix=transpose(Inverse3x3(linearTransform/max(magnitude,1e-8)));
    float3 normal=mul(input.Normal.xyz,normalMatrix);
    if(dot(normal,normal)<1e-12)normal=mul(input.Normal.xyz,linearTransform);
    CHARACTER_IN output;
    output.Position=mul(mul(worldPosition,View),Projection);
    output.WorldNormal=normal;output.WorldPosition=worldPosition.xyz;
    output.Diffuse=input.Diffuse;output.TexCoord=input.TexCoord;return output;
}
