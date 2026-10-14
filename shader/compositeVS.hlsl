#include "common.hlsl"

PS_IN main(in VS_IN In)
{
    PS_IN Out;

    // フルスクリーンQuadなので
    // そのままNDC座標として使用する
    Out.Position = In.Position;
    Out.TexCoord = In.TexCoord;

    return Out;
}