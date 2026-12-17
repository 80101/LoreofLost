/** @file
 * @brief （概要）光源視点の深度描画と、通常描画へ戻すための影用描画資源。
 */
#include "ShadowMap.h"
#include "Renderer.h"
#include <algorithm>

bool ShadowMap::Init()
{
    auto* device = Renderer::GetDevice();
    if (!device) return false;

    D3D11_TEXTURE2D_DESC texture{};
    texture.Width = texture.Height = kResolution;
    texture.MipLevels = texture.ArraySize = 1;
    texture.Format = DXGI_FORMAT_R32_TYPELESS;
    texture.SampleDesc.Count = 1;
    texture.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device->CreateTexture2D(&texture, nullptr, m_depthTexture.GetAddressOf()))) return false;

    D3D11_DEPTH_STENCIL_VIEW_DESC depthView{};
    depthView.Format = DXGI_FORMAT_D32_FLOAT;
    depthView.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    if (FAILED(device->CreateDepthStencilView(m_depthTexture.Get(), &depthView, m_depthView.GetAddressOf()))) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC resource{};
    resource.Format = DXGI_FORMAT_R32_FLOAT;
    resource.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    resource.Texture2D.MipLevels = 1;
    if (FAILED(device->CreateShaderResourceView(m_depthTexture.Get(), &resource, m_depthResource.GetAddressOf()))) return false;

    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
    sampler.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    sampler.BorderColor[0] = sampler.BorderColor[1] = sampler.BorderColor[2] = sampler.BorderColor[3] = 1.0f;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device->CreateSamplerState(&sampler, m_comparisonSampler.GetAddressOf()))) return false;

    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth = sizeof(Matrix4x4) + sizeof(Vector4);
    buffer.Usage = D3D11_USAGE_DEFAULT;
    buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(device->CreateBuffer(&buffer, nullptr, m_lightBuffer.GetAddressOf()))) return false;

    m_depthShader.Create("shader/shadowSkinVS.hlsl", "shader/shadowDepthPS.hlsl");
    m_groundShader.Create("shader/shadowGroundVS.hlsl", "shader/shadowGroundPS.hlsl");
    m_ready = true;
    return true;
}

bool ShadowMap::Begin(const Vector3& center, float extent)
{
    if (!m_ready || m_rendering) return false;
    auto* context = Renderer::GetDeviceContext();
    UnbindGround();

    /** @details （詳細）元の描画先を保存する。ポスト処理中でも正しい描画先へ戻すため。 */
    context->OMGetRenderTargets(1, m_previousTarget.ReleaseAndGetAddressOf(), m_previousDepth.ReleaseAndGetAddressOf());
    context->OMGetDepthStencilState(m_previousDepthState.ReleaseAndGetAddressOf(), &m_previousStencilRef);
    context->RSGetState(m_previousRasterizer.ReleaseAndGetAddressOf());
    m_previousViewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    context->RSGetViewports(&m_previousViewportCount, m_previousViewports);

    /** @details （詳細）0.0001は光方向の長さ二乗の退化閾値。代替方向(0.5,-1,0.8)は正規化して使う既存の斜め下向き。
     * |Y|>0.98では光方向と上向きがほぼ平行になるため、LookAtの上方向をZ軸へ替える。
     * 1000は光カメラまでの最低ワールド距離、near=1とfar=distance×2は正射影の奥行き範囲。 */
    Vector3 direction(Renderer::GetLight().Direction.x, Renderer::GetLight().Direction.y, Renderer::GetLight().Direction.z);
    if (direction.LengthSquared() < 0.0001f) direction = Vector3(0.5f, -1.0f, 0.8f);
    direction.Normalize();
    const Vector3 up = std::abs(direction.y) > 0.98f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
    const float distance = (std::max)(1000.0f, extent);
    Matrix4x4 view = DirectX::XMMatrixLookAtLH(center - direction * distance, center, up);
    Matrix4x4 projection = DirectX::XMMatrixOrthographicLH(extent, extent, 1.0f, distance * 2.0f);
    m_lightViewProjection = view * projection;
    Renderer::SetViewMatrix(&view);
    Renderer::SetProjectionMatrix(&projection);

    context->OMSetRenderTargets(0, nullptr, m_depthView.Get());
    context->ClearDepthStencilView(m_depthView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    D3D11_VIEWPORT viewport{};
    viewport.Width = viewport.Height = static_cast<float>(kResolution);
    viewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &viewport);
    Renderer::SetDepthEnable(true);
    Renderer::SetCullMode(D3D11_CULL_BACK);
    m_depthShader.SetGPU();
    m_rendering = true;
    return true;
}

void ShadowMap::End()
{
    if (!m_rendering) return;
    auto* context = Renderer::GetDeviceContext();
    ID3D11RenderTargetView* target = m_previousTarget.Get();
    context->OMSetRenderTargets(1, &target, m_previousDepth.Get());
    context->OMSetDepthStencilState(m_previousDepthState.Get(), m_previousStencilRef);
    context->RSSetState(m_previousRasterizer.Get());
    context->RSSetViewports(m_previousViewportCount, m_previousViewports);
    m_previousTarget.Reset();
    m_previousDepth.Reset();
    m_previousDepthState.Reset();
    m_previousRasterizer.Reset();
    m_rendering = false;
}

void ShadowMap::BindGround(float opacity)
{
    if (!m_ready || m_groundBound) return;
    struct ShadowConstants { Matrix4x4 lightViewProjection; Vector4 settings; };
    /** @details （詳細）settingsは順に1テクセルのUV幅・比較深度バイアス0.0008・影の濃さ・未使用成分。
     * バイアスは投影深度0～1上の差で、ワールド距離ではない。
     * b8・t1・s1は対応HLSLの結合番号、API引数の1は資源の個数。
     */
    const ShadowConstants constants{ m_lightViewProjection.Transpose(), Vector4(1.0f / kResolution, 0.0008f, std::clamp(opacity, 0.0f, 1.0f), 0.0f) };
    auto* context = Renderer::GetDeviceContext();
    context->VSGetConstantBuffers(8, 1, m_previousVertexConstants.ReleaseAndGetAddressOf());
    context->PSGetConstantBuffers(8, 1, m_previousPixelConstants.ReleaseAndGetAddressOf());
    context->PSGetShaderResources(1, 1, m_previousResource.ReleaseAndGetAddressOf());
    context->PSGetSamplers(1, 1, m_previousSampler.ReleaseAndGetAddressOf());
    context->UpdateSubresource(m_lightBuffer.Get(), 0, nullptr, &constants, 0, 0);
    context->VSSetConstantBuffers(8, 1, m_lightBuffer.GetAddressOf());
    context->PSSetConstantBuffers(8, 1, m_lightBuffer.GetAddressOf());
    context->PSSetShaderResources(1, 1, m_depthResource.GetAddressOf());
    context->PSSetSamplers(1, 1, m_comparisonSampler.GetAddressOf());
    m_groundShader.SetGPU();
    m_groundBound = true;
}

void ShadowMap::UnbindGround()
{
    if (!m_groundBound) return;
    auto* context = Renderer::GetDeviceContext();
    ID3D11Buffer* vertexConstants = m_previousVertexConstants.Get();
    ID3D11Buffer* pixelConstants = m_previousPixelConstants.Get();
    ID3D11ShaderResourceView* resource = m_previousResource.Get();
    ID3D11SamplerState* sampler = m_previousSampler.Get();
    context->VSSetConstantBuffers(8, 1, &vertexConstants);
    context->PSSetConstantBuffers(8, 1, &pixelConstants);
    context->PSSetShaderResources(1, 1, &resource);
    context->PSSetSamplers(1, 1, &sampler);
    m_previousVertexConstants.Reset();
    m_previousPixelConstants.Reset();
    m_previousResource.Reset();
    m_previousSampler.Reset();
    m_groundBound = false;
}
