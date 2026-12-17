/** @file
 * @brief （概要）画面画像のぼかし・後処理に使う矩形の位置とUVを渡す。
 */
#include "common.hlsl"

PS_IN main(in VS_IN In)
{
    PS_IN Out;

    Out.Position = In.Position;
    Out.TexCoord = In.TexCoord;

    return Out;
}