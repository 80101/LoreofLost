/** @file
 * @brief （概要）画面画像の方向別ぼかしと、世界画像・ブルーム・減彩度の合成を行う。
 */
#include "CPostProcess.h"

#include "Renderer.h"
#include "../../Application.h"

bool CPostProcess::Init()
{
    std::vector<VERTEX_3D> vertices;
    vertices.resize(4);

    vertices[0].Position = Vector3(-1.0f, 1.0f, 0.0f);
    vertices[1].Position = Vector3(1.0f, 1.0f, 0.0f);
    vertices[2].Position = Vector3(-1.0f, -1.0f, 0.0f);
    vertices[3].Position = Vector3(1.0f, -1.0f, 0.0f);

    vertices[0].TexCoord = Vector2(0.0f, 0.0f);
    vertices[1].TexCoord = Vector2(1.0f, 0.0f);
    vertices[2].TexCoord = Vector2(0.0f, 1.0f);
    vertices[3].TexCoord = Vector2(1.0f, 1.0f);

    for (auto& vertex : vertices)
    {
        vertex.Normal = Vector3(0.0f, 0.0f, -1.0f);

        vertex.Diffuse =
            Color(1.0f, 1.0f, 1.0f, 1.0f);

        vertex.BoneIndex[0] = 0;
        vertex.BoneIndex[1] = 0;
        vertex.BoneIndex[2] = 0;
        vertex.BoneIndex[3] = 0;

        vertex.BoneWeight[0] = 0.0f;
        vertex.BoneWeight[1] = 0.0f;
        vertex.BoneWeight[2] = 0.0f;
        vertex.BoneWeight[3] = 0.0f;
    }

    m_VertexBuffer.Create(vertices);

    std::vector<unsigned int> indices =
    {
        0, 1, 2, 3
    };

    m_IndexBuffer.Create(indices);

    m_shader.Create(
        "shader/postProcessVS.hlsl",
        "shader/blurPS.hlsl"
    );

    m_CompositeShader.Create(
        "shader/compositeVS.hlsl",
        "shader/compositePS.hlsl"
    );

    MATERIAL material{};

    material.Ambient = Color(0, 0, 0, 0);
    material.Diffuse = Color(1, 1, 1, 1);
    material.Specular = Color(0, 0, 0, 0);
    material.Emission = Color(0, 0, 0, 0);
    material.Shiness = 0.0f;

    material.TextureEnable = TRUE;

    m_material.Create(material);

    D3D11_BUFFER_DESC desc{};

    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.ByteWidth = sizeof(BlurConstantBuffer);
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

    D3D11_SUBRESOURCE_DATA data{};

    BlurConstantBuffer bufferData{};

    bufferData.TexelSize =
        DirectX::XMFLOAT2(
            1.0f / Application::GetWidth(),
            1.0f / Application::GetHeight()
        );

    bufferData.BlurDirection =
        DirectX::XMFLOAT2(1.0f, 0.0f);

    data.pSysMem = &bufferData;

    HRESULT hr =
        Renderer::GetDevice()->CreateBuffer(
            &desc,
            &data,
            m_BlurConstantBuffer.GetAddressOf()
        );

    if (FAILED(hr))
    {
        return false;
    }

    D3D11_BUFFER_DESC cbDesc{};

    cbDesc.Usage =
        D3D11_USAGE_DEFAULT;

    cbDesc.ByteWidth =
        sizeof(float) * 4;

    cbDesc.BindFlags =
        D3D11_BIND_CONSTANT_BUFFER;

    cbDesc.CPUAccessFlags = 0;

    HRESULT hr2 =
        Renderer::GetDevice()->CreateBuffer(
            &cbDesc,
            nullptr,
            m_CompositeConstantBuffer.GetAddressOf()
        );

    if (FAILED(hr2))
    {
        return false;
    }

    return true;
}


void CPostProcess::Draw(
    ID3D11ShaderResourceView* texture,
    int direction
)
{
    ID3D11DeviceContext* context =
        Renderer::GetDeviceContext();

    BlurConstantBuffer bufferData{};

    bufferData.TexelSize =
        DirectX::XMFLOAT2(
            1.0f / Application::GetWidth(),
            1.0f / Application::GetHeight()
        );

    if (direction == 0)
    {
        // 横方向
        bufferData.BlurDirection =
            DirectX::XMFLOAT2(1.0f, 0.0f);
    }
    else
    {
        // 縦方向
        bufferData.BlurDirection =
            DirectX::XMFLOAT2(0.0f, 1.0f);
    }

    context->UpdateSubresource(
        m_BlurConstantBuffer.Get(),
        0,
        nullptr,
        &bufferData,
        0,
        0
    );

    context->PSSetConstantBuffers(
        8,
        1,
        m_BlurConstantBuffer.GetAddressOf()
    );

    Renderer::SetWorldViewProjection2D();

    Renderer::SetBlendState(BS_NONE);

    Renderer::SetDepthEnable(false);

    context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
    );

    m_shader.SetGPU();

    m_VertexBuffer.SetGPU();

    m_IndexBuffer.SetGPU();

    m_material.SetGPU();

    context->PSSetShaderResources(
        0,
        1,
        &texture
    );

    context->DrawIndexed(
        4,
        0,
        0
    );

    ID3D11ShaderResourceView* nullSRV = nullptr;

    context->PSSetShaderResources(
        0,
        1,
        &nullSRV
    );

    Renderer::SetBlendState(BS_ALPHABLEND);

    Renderer::SetDepthEnable(true);
}


void CPostProcess::Uninit()
{
}

void CPostProcess::DrawComposite(
    ID3D11ShaderResourceView* sceneTexture,
    ID3D11ShaderResourceView* bloomTexture,
    float bloomIntensity,
    float desaturation
)
{
    ID3D11DeviceContext* context =
        Renderer::GetDeviceContext();

    // ============================================================
    // 描画設定
    // ============================================================

    Renderer::SetDepthEnable(false);
    Renderer::DisableCulling();

    Renderer::SetBlendState(BS_NONE);

    // ============================================================
    // Composite Shader
    // ============================================================

    m_CompositeShader.SetGPU();

    // ============================================================
    // FullScreen Quad
    // ============================================================

    m_VertexBuffer.SetGPU();
    m_IndexBuffer.SetGPU();

    context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
    );

    // ============================================================
    // Composite ConstantBuffer
    // ============================================================

    struct CompositeCB
    {
        float BloomIntensity;
        float Desaturation; ///< @brief （概要）0は元の色、1は灰色。呼び出し省略時は従来の色を維持する。
        float Padding[2];
    };

    CompositeCB cb{};
    cb.BloomIntensity = bloomIntensity;
    cb.Desaturation = desaturation;

    context->UpdateSubresource(
        m_CompositeConstantBuffer.Get(),
        0,
        nullptr,
        &cb,
        0,
        0
    );

    context->PSSetConstantBuffers(
        9,
        1,
        m_CompositeConstantBuffer.GetAddressOf()
    );

    // ============================================================
    // Scene Texture
    // t0
    // ============================================================

    context->PSSetShaderResources(
        0,
        1,
        &sceneTexture
    );

    // ============================================================
    // Bloom Texture
    // t1
    // ============================================================

    context->PSSetShaderResources(
        1,
        1,
        &bloomTexture
    );

    // ============================================================
    // Draw
    // ============================================================

    context->DrawIndexed(
        4,
        0,
        0
    );

    // ============================================================
    // SRV解除
    // ============================================================

    ID3D11ShaderResourceView* nullSRV[2] =
    {
        nullptr,
        nullptr
    };

    context->PSSetShaderResources(
        0,
        2,
        nullSRV
    );

    // ============================================================
    // 元の状態に戻す
    // ============================================================

    Renderer::SetDepthEnable(true);
    Renderer::DisableCulling(false);
    Renderer::SetBlendState(BS_ALPHABLEND);
}
