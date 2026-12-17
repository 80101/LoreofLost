/** @file
 * @brief （概要）画面外描画用のテクスチャ・描画先ビュー・参照ビューを保持し、描画先を切り替える。
 */
#pragma once

#include <d3d11.h>
#include <wrl/client.h>

class CRenderTarget
{
private:

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_Texture;

    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_RenderTargetView;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_ShaderResourceView;

public:

    bool Init(
        int width,
        int height,
        DXGI_FORMAT format = DXGI_FORMAT_R16G16B16A16_FLOAT
    );

    void Begin();

    void Clear();

    void End();

    ID3D11ShaderResourceView* GetShaderResourceView() const
    {
        return m_ShaderResourceView.Get();
    }

    ID3D11RenderTargetView* GetRenderTargetView() const
    {
        return m_RenderTargetView.Get();
    }

    ID3D11Texture2D* GetTexture() const
    {
        return m_Texture.Get();
    }

    void Uninit();
};