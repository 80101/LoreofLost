#include "common.hlsl"

float4 main(in PS_IN In) : SV_Target
{
    return In.Diffuse;
}