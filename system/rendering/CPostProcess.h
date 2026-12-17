/** @file
 * @brief （概要）画面画像の方向別ぼかしと、世界画像・ブルーム・減彩度の合成を行う。
 */
#pragma once

#include "CShader.h"
#include "CVertexBuffer.h"
#include "CIndexBuffer.h"
#include "CMaterial.h"

class CPostProcess
{
private:

    CShader m_shader;
    CShader m_CompositeShader;

    CVertexBuffer<VERTEX_3D> m_VertexBuffer;
    CIndexBuffer m_IndexBuffer;

    CMaterial m_material;

    struct BlurConstantBuffer
    {
        DirectX::XMFLOAT2 TexelSize;
        DirectX::XMFLOAT2 BlurDirection;
    };

    Microsoft::WRL::ComPtr<ID3D11Buffer> m_BlurConstantBuffer;

    Microsoft::WRL::ComPtr<ID3D11Buffer> m_CompositeConstantBuffer;

public:

    bool Init();

    /** @brief （概要）指定画像へ横または縦のぼかしを適用し、現在の描画先へ出力する。
     * @param texture （引数）入力画像への非所有参照。
     * @param direction （引数）0は横、0以外は縦。TexelSizeは画面幅・高さの逆数（UV／画素）。 */
    void Draw(
        ID3D11ShaderResourceView* texture,
        int direction
    );

    void Uninit();

    /** @brief （概要）世界とブルームを合成し、指定時だけ彩度を落とす。
     * @param sceneTexture （引数）合成前の世界画像。
     * @param bloomTexture （引数）ぼかした発光画像。
     * @param bloomIntensity （引数）発光の倍率。
     * @param desaturation （引数）0～1の減彩度量。省略時は既存シーンの色を維持する。 */
    void DrawComposite(
        ID3D11ShaderResourceView* sceneTexture,
        ID3D11ShaderResourceView* bloomTexture,
        float bloomIntensity = 1.0f,
        float desaturation = 0.0f
    );
};
