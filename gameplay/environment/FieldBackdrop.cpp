/** @file
 * @brief （概要）床範囲を囲む森の背景・外周の影・霧を生成し、環境設定に従って描画する。
 */
#include "FieldBackdrop.h"
#include <algorithm>
#include <cmath>

void FieldBackdrop::SetOutlineBounds(const Vector3& minimum, const Vector3& maximum)
{
    m_parameters.bounds = Vector4(minimum.x, maximum.z, 1.0f / (std::max)(1.0f, maximum.x - minimum.x),
        1.0f / (std::max)(1.0f, maximum.z - minimum.z));
}

void FieldBackdrop::Initialize(const Vector3& localMin, const Vector3& localMax, const Matrix4x4& mapWorld, bool rectangular)
{
    if (m_ready) return;
    if (!m_forest.Load(std::string("assets/texture/FieldBackdrop/forest_canopy.png"))) return;
    if (!rectangular && !m_outline.Load(std::string("assets/texture/MiniMap_Field.png"))) return;
    const Vector3 low = Vector3::Transform(localMin, mapWorld);
    const Vector3 high = Vector3::Transform(localMax, mapWorld);
    const float scale = (std::max)(0.1f, std::abs(mapWorld._11));
    m_parameters.bounds = Vector4(low.x, high.z, 1.0f / (std::max)(1.0f, high.x - low.x),
        1.0f / (std::max)(1.0f, high.z - low.z));
    m_parameters.settings = Vector4(low.y - (std::max)(60.0f, 130.0f * scale),
        rectangular ? high.y : mapWorld._42, 650.0f * scale, 0);
    m_parameters.silhouette = Vector4(rectangular ? 1.0f : 0.0f, 0.09f, 0.015f, 0);

    /** @details （詳細）画面全体を覆う四角形から森の平面を計算するので、遠景の板の端が見えない。 */
    std::vector<VERTEX_3D> vertices(4);
    vertices[0].Position = Vector3(-1, 1, 0); vertices[0].TexCoord = Vector2(0, 0);
    vertices[1].Position = Vector3(1, 1, 0); vertices[1].TexCoord = Vector2(1, 0);
    vertices[2].Position = Vector3(-1, -1, 0); vertices[2].TexCoord = Vector2(0, 1);
    vertices[3].Position = Vector3(1, -1, 0); vertices[3].TexCoord = Vector2(1, 1);
    for (auto& vertex : vertices) vertex.Diffuse = Color(1, 1, 1, 1);
    m_vertices.Create(vertices);
    m_indices.Create({0, 1, 2, 2, 1, 3});
    m_shader.Create("shader/fieldBackdropVS.hlsl", "shader/fieldBackdropPS.hlsl");
    if (!CreateConstantBuffer(Renderer::GetDevice(), sizeof(Parameters), m_buffer.GetAddressOf())) return;
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(Renderer::GetDevice()->CreateSamplerState(&sampler, m_sampler.GetAddressOf()))) return;
    m_ready = true;
}

void FieldBackdrop::Draw(const Matrix4x4& view, const Matrix4x4& projection, bool edgeMist, const Settings& tuning)
{
    if (!m_ready) return;
    if (edgeMist && (!tuning.showMist || tuning.mistDensity <= 0.0f)) return;
    if (!edgeMist && !tuning.showForest && (!tuning.showShadow || tuning.shadowOpacity <= 0.0f)) return;
    auto* context = Renderer::GetDeviceContext();
    /** @details （詳細）設定した深度・合成・カリング・サンプラーを元に戻し、キャラクター描画へ持ち越さない。 */
    ComPtr<ID3D11DepthStencilState> depth;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11Buffer> buffer;
    UINT stencil = 0, sampleMask = 0;
    float blendFactor[4]{};
    context->OMGetDepthStencilState(depth.GetAddressOf(), &stencil);
    context->OMGetBlendState(blend.GetAddressOf(), blendFactor, &sampleMask);
    context->RSGetState(raster.GetAddressOf());
    context->PSGetSamplers(0, 1, sampler.GetAddressOf());
    context->PSGetConstantBuffers(8, 1, buffer.GetAddressOf());
    Renderer::SetDepthEnable(false);
    Renderer::SetCullMode(D3D11_CULL_NONE);
    Renderer::SetBlendState(edgeMist || !tuning.showForest ? BS_ALPHABLEND : BS_NONE);
    m_parameters.inverseViewProjection = (view * projection).Invert();
    m_parameters.settings.w = edgeMist ? 1.0f : 0.0f;
    /** @details （詳細）表示調整だけを毎フレーム反映し、素材の再ロードや地形の再構築は行わない。 */
    m_parameters.appearance = Vector4(tuning.brightness, tuning.forestScale, tuning.shadowOpacity, tuning.mistDensity);
    m_parameters.visibility = Vector4(tuning.showForest ? 1.0f : 0.0f, tuning.showShadow ? 1.0f : 0.0f,
        tuning.showMist ? 1.0f : 0.0f, 0);
    context->UpdateSubresource(m_buffer.Get(), 0, nullptr, &m_parameters, 0, 0);
    m_shader.SetGPU();
    m_vertices.SetGPU(); m_indices.SetGPU();
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->PSSetConstantBuffers(8, 1, m_buffer.GetAddressOf());
    context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    ID3D11ShaderResourceView* textures[] = {m_forest.GetShaderResourceView(), m_outline.GetShaderResourceView()};
    context->PSSetShaderResources(0, 2, textures);
    context->DrawIndexed(6, 0, 0);
    ID3D11ShaderResourceView* empty[] = {nullptr, nullptr};
    context->PSSetShaderResources(0, 2, empty);
    context->PSSetConstantBuffers(8, 1, buffer.GetAddressOf());
    context->PSSetSamplers(0, 1, sampler.GetAddressOf());
    context->OMSetDepthStencilState(depth.Get(), stencil);
    context->OMSetBlendState(blend.Get(), blendFactor, sampleMask);
    context->RSSetState(raster.Get());
}
