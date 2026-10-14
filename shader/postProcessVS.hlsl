#include "common.hlsl"

PS_IN main(in VS_IN In)
{
    PS_IN Out;

    Out.Position = In.Position;
    Out.TexCoord = In.TexCoord;

    return Out;
}