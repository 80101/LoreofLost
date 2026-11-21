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

    void Draw(
        ID3D11ShaderResourceView* texture,
        int direction
    );

    void Uninit();

    void DrawComposite(
        ID3D11ShaderResourceView* sceneTexture,
        ID3D11ShaderResourceView* bloomTexture,
        float bloomIntensity = 1.0f
    );
};