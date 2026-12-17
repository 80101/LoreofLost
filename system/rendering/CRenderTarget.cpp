/** @file
 * @brief （概要）画面外描画用のテクスチャ・描画先ビュー・参照ビューを保持し、描画先を切り替える。
 */
#include "CRenderTarget.h"

#include "Renderer.h"

bool CRenderTarget::Init(
    int width,
    int height,
    DXGI_FORMAT format
)
{
    ID3D11Device* device =
        Renderer::GetDevice();

    // ============================================================
    // RenderTarget用Texture
    // ============================================================

    D3D11_TEXTURE2D_DESC textureDesc{};

    textureDesc.Width = width;
    textureDesc.Height = height;

    textureDesc.MipLevels = 1;
    textureDesc.ArraySize = 1;

    // Bloomでは後で明るさを扱いたいのでHDR形式にする
    textureDesc.Format = format;

    textureDesc.SampleDesc.Count = 1;
    textureDesc.SampleDesc.Quality = 0;

    textureDesc.Usage =
        D3D11_USAGE_DEFAULT;

    textureDesc.BindFlags =
        D3D11_BIND_RENDER_TARGET |
        D3D11_BIND_SHADER_RESOURCE;

    textureDesc.CPUAccessFlags = 0;
    textureDesc.MiscFlags = 0;

    HRESULT hr =
        device->CreateTexture2D(
            &textureDesc,
            nullptr,
            m_Texture.GetAddressOf());

    if (FAILED(hr))
    {
        return false;
    }


    // ============================================================
    // RenderTargetView
    // ============================================================

    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};

    rtvDesc.Format =
        textureDesc.Format;

    rtvDesc.ViewDimension =
        D3D11_RTV_DIMENSION_TEXTURE2D;

    rtvDesc.Texture2D.MipSlice = 0;

    hr =
        device->CreateRenderTargetView(
            m_Texture.Get(),
            &rtvDesc,
            m_RenderTargetView.GetAddressOf());

    if (FAILED(hr))
    {
        return false;
    }


    // ============================================================
    // ShaderResourceView
    // ============================================================

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};

    srvDesc.Format =
        textureDesc.Format;

    srvDesc.ViewDimension =
        D3D11_SRV_DIMENSION_TEXTURE2D;

    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = 1;

    hr =
        device->CreateShaderResourceView(
            m_Texture.Get(),
            &srvDesc,
            m_ShaderResourceView.GetAddressOf());

    if (FAILED(hr))
    {
        return false;
    }

    return true;
}

void CRenderTarget::Begin()
{
    Renderer::GetDeviceContext()->OMSetRenderTargets(
        1,
        m_RenderTargetView.GetAddressOf(),
        nullptr
    );
}

void CRenderTarget::Clear()
{
    float clearColor[4] =
    {
        0.0f,
        0.0f,
        0.0f,
        0.0f
    };

    Renderer::GetDeviceContext()->ClearRenderTargetView(
        m_RenderTargetView.Get(),
        clearColor
    );
}

void CRenderTarget::End()
{
    Renderer::SetBackBuffer();
}

void CRenderTarget::Uninit()
{
    m_ShaderResourceView.Reset();
    m_RenderTargetView.Reset();
    m_Texture.Reset();
}
