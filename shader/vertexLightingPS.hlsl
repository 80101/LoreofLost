/** @file
 * @brief （概要）頂点段から受け取った色へ材質・テクスチャを反映する。
 */
#include "common.hlsl"

Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

float4 main(in PS_IN In)  : SV_Target
{	
    float4 outDiffuse;

	if (Material.TextureEnable)
	{
		outDiffuse = g_Texture.Sample(g_SamplerState, In.TexCoord);
		outDiffuse *= In.Diffuse;
   }
	else
	{
		outDiffuse.xyz = In.Diffuse.xyz;
		outDiffuse = In.Diffuse;
		outDiffuse.a = In.Diffuse.a;
    }

    return outDiffuse;
}