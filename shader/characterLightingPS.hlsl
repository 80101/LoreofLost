/** @file
 * @brief （概要）関節変形後の法線を使い、キャラクター専用の三点照明と材質色を合成する。
 */
#include "common.hlsl"

/** @brief （概要）C++のCharacterLighting::Constantsと同じ7個のfloat4。b10はキャラクター専用。 */
cbuffer CharacterLightingBuffer : register(b10){
    float4 KeyDirection,KeyColor,FillDirection,FillColor,BackDirection,BackColor,AmbientColor;
};
Texture2D SurfaceTexture : register(t0);
SamplerState SurfaceSampler : register(s0);
struct CHARACTER_IN {
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float2 TexCoord : TEXCOORD0;
    float3 WorldNormal : TEXCOORD1;
    float3 WorldPosition : TEXCOORD2;
};

/** @brief （概要）3方向の拡散光を1回の通常描画で計算する。追加の影・発光輪郭は生成しない。
 * @details （詳細）補間した法線をピクセルで正規化する。既存の材質色・テクスチャ・透明度を維持し、
 * キーの方向は地面の影と共通。補助光はキャラクターの暗部を見せるために限定する。 */
float4 main(CHARACTER_IN input) : SV_Target {
    /** @details （詳細）1e-12は法線の長さの二乗が退化しているかの下限。
     * 逆平方根の発散を防ぎ、無効な法線は上向き(0,1,0)へ代替する。
     * saturateの0～1は裏側の拡散光を0にする範囲。
     */
    float lengthSquared=dot(input.WorldNormal,input.WorldNormal);
    float3 n=lengthSquared>1e-12 ? input.WorldNormal*rsqrt(max(lengthSquared,1e-12)) : float3(0,1,0);
    float3 light=saturate(dot(n,-KeyDirection.xyz))*KeyColor.rgb+
        saturate(dot(n,-FillDirection.xyz))*FillColor.rgb+saturate(dot(n,-BackDirection.xyz))*BackColor.rgb;
    float4 surface=input.Diffuse;
    if(Material.TextureEnable)surface*=SurfaceTexture.Sample(SurfaceSampler,input.TexCoord);
    return float4(surface.rgb*(Material.Diffuse.rgb*light+Material.Ambient.rgb*AmbientColor.rgb+Material.Emission.rgb),
        surface.a*Material.Diffuse.a);
}
