/** @file
 * @brief （概要）開花する花弁の位置と法線を同じ関節で変換し、既存の環境光へ接続する。
 * @details （詳細）人物専用の三点照明や、ゲームの当たり判定には影響しない。
 */
#include "common.hlsl"
PS_IN main(in VSONESKIN_IN In)
{
    PS_IN Out;
    float4x4 skin=(float4x4)0;
    float weight=0;
    [unroll] for(int i=0;i<4;++i)
    {
        if(In.BoneIndex[i]>=0 && In.BoneIndex[i]<MAX_BONE && In.BoneWeight[i]>0)
        {skin+=BoneMatrix[In.BoneIndex[i]]*In.BoneWeight[i];weight+=In.BoneWeight[i];}
    }
    float4 position=In.Position;
    float4 normal=float4(In.Normal.xyz,0);
    if(weight>0){position=mul(position,skin/weight);normal=mul(normal,skin/weight);}
    float3 worldNormal=normalize(mul(normal,World).xyz);
    // @details （詳細）0.5の半球照明は既存地形と同じ。一様スケールで使用し、花の明るさを地面になじませる。
    float light=saturate(-dot(Light.Direction.xyz,worldNormal)*.5+.5);
    Out.Diffuse=In.Diffuse*Material.Diffuse*light*Light.Diffuse;
    Out.Diffuse+=In.Diffuse*Material.Ambient*Light.Ambient+Material.Emission;
    Out.Diffuse.a=In.Diffuse.a*Material.Diffuse.a;
    Out.Position=mul(mul(mul(position,World),View),Projection);
    Out.TexCoord=In.TexCoord;
    return Out;
}
