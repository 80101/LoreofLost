/** @file
 * @brief （概要）世界画像とブルームを合成する全画面矩形の頂点・UVを渡す。
 */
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