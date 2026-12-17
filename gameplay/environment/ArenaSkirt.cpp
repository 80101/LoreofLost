/** @file
 * @brief （概要）対戦床の外側に森へつながる斜面を生成・描画し、外周の岩・木の接地高さを返す。
 */
#include "ArenaSkirt.h"
#include <algorithm>
#include <cmath>

void ArenaSkirt::Initialize(const Vector3& minimum, const Vector3& maximum)
{
    if (m_indexCount) return;
    if (!m_texture.Load(std::string("assets/texture/ArenaBackdrop/mossy_cliff.png"))) return;
    m_minimum = minimum; m_maximum = maximum;
    m_shader.Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");
    MATERIAL material{};
    material.Diffuse = Color(1, 1, 1, 1); material.TextureEnable = TRUE;
    m_material.Create(material);
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(Renderer::GetDevice()->CreateSamplerState(&sampler, m_sampler.GetAddressOf()))) return;
    RebuildGeometry();
}

void ArenaSkirt::SetDimensions(float height, float width)
{
    height = (std::clamp)(height, 1.0f, 150.0f);
    width = (std::clamp)(width, 40.0f, 400.0f);
    if (height == m_height && width == m_width) return;
    m_height = height; m_width = width;
    if (m_indexCount) RebuildGeometry();
}

void ArenaSkirt::RebuildGeometry()
{
    const Vector3& minimum = m_minimum;
    const Vector3& maximum = m_maximum;
    const Vector3 center = (minimum + maximum) * 0.5f;
    m_forestHeight = center.y - m_height;
    const float halfWidth = (maximum.x - minimum.x) * 0.5f;
    const float halfDepth = (maximum.z - minimum.z) * 0.5f;
    constexpr int segments = kSegments, rings = kRings;
    /** @details （詳細）高低差を約40へ抑え、広い斜面へ分散する。最外周は森と同じ高さに揃える。 */
    /** @details （詳細）extensionは各輪の床端からの張り出し距離、dropは下げ幅（共にワールド単位）、brightnessは無次元の明度倍率。
     * 210と40は幅・高さ設定を旧形状へ正規化する基準で、最外周を森の高さへ接続する。
     */
    const float extension[rings] = {0, 20, 55, 95, 150, 210};
    const float drop[rings] = {0.6f, 2, 8, 19, 31, 40};
    const float brightness[rings] = {0.90f, 0.88f, 0.82f, 0.76f, 0.70f, 0.66f};
    std::vector<VERTEX_3D> vertices;
    std::vector<unsigned int> indices;
    /** @details （詳細）内側の輪は床の端と接続し、外側へ行くほど低く暗くする。乱数を使わず再戦時の形を保つ。 */
    for (int ring = 0; ring < rings; ++ring)
    for (int i = 0; i <= segments; ++i)
    {
        const float angle = 2.0f * PI * (i % segments) / segments;
        const Vector2 direction(std::cos(angle), std::sin(angle));
        const float radius = (std::min)(halfWidth / (std::max)(0.0001f, std::abs(direction.x)),
            halfDepth / (std::max)(0.0001f, std::abs(direction.y)));
        /** @details （詳細）0.10と0.05は外周距離の揺らぎ率、7と11は一周の凹凸周期数。0.0001は軸方向が0に近い場合の除算下限で、地形の厚みではない。 */
        const float irregularity = 1.0f + 0.10f * std::sin(angle * 7) + 0.05f * std::cos(angle * 11);
        const float distance = radius + extension[ring] * (m_width / 210.0f) * irregularity;
        VERTEX_3D vertex{};
        const float ripple = ring > 0 && ring < rings - 1 ? std::sin(angle * 5) * 0.8f * (m_height / 40.0f) : 0.0f;
        vertex.Position = Vector3(center.x + direction.x * distance,
            center.y - drop[ring] * (m_height / 40.0f) + ripple, center.z + direction.y * distance);
        vertex.Normal = Vector3(0, 1, 0);
        vertex.TexCoord = Vector2(static_cast<float>(i) / segments * 12.0f, drop[ring] / 95.0f);
        const float shade = brightness[ring] * (0.90f + 0.10f * (direction.x * -0.6f + direction.y * 0.8f));
        vertex.Diffuse = Color(shade * 0.90f, shade, shade * 0.84f, 1);
        vertices.push_back(vertex);
    }
    for (int ring = 0; ring < rings - 1; ++ring)
    for (int i = 0; i < segments; ++i)
    {
        const unsigned int a = ring * (segments + 1) + i, b = a + segments + 1;
        indices.insert(indices.end(), {a, b, a + 1, a + 1, b, b + 1});
    }
    if (m_indexCount == 0)
    {
        m_vertices.Create(vertices); m_indices.Create(indices);
    }
    else m_vertices.Modify(vertices);
    m_indexCount = static_cast<unsigned int>(indices.size());
    m_groundVertices = vertices;
    m_groundIndices = indices;
}

float ArenaSkirt::GetGroundHeight(float x, float z) const
{
    if (x >= m_minimum.x && x <= m_maximum.x && z >= m_minimum.z && z <= m_maximum.z)
        return (m_minimum.y + m_maximum.y) * 0.5f;
    const Vector3 center = (m_minimum + m_maximum) * 0.5f;
    float angle = std::atan2(z - center.z, x - center.x);
    if (angle < 0) angle += 2.0f * PI;
    const int segment = (std::min)(kSegments - 1, static_cast<int>(angle / (2.0f * PI) * kSegments));
    /** @details （詳細）対象方向の三角形だけを調べ、全メッシュを毎回走査せず描画面の高さを補間する。 */
    for (int ring = 0; ring < kRings - 1; ++ring)
    for (int triangle = 0; triangle < 2; ++triangle)
    {
        const std::size_t i = (ring * kSegments + segment) * 6 + triangle * 3;
        if (i + 2 >= m_groundIndices.size()) continue;
        const Vector3& a = m_groundVertices[m_groundIndices[i]].Position;
        const Vector3& b = m_groundVertices[m_groundIndices[i + 1]].Position;
        const Vector3& c = m_groundVertices[m_groundIndices[i + 2]].Position;
        const float denominator = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
        if (std::abs(denominator) < 0.00001f) continue;
        const float u = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / denominator;
        const float v = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / denominator;
        const float w = 1.0f - u - v;
        if (u >= -0.00001f && v >= -0.00001f && w >= -0.00001f)
            return a.y * u + b.y * v + c.y * w;
    }
    return m_forestHeight;
}

void ArenaSkirt::Draw()
{
    if (!m_indexCount) return;
    auto* context = Renderer::GetDeviceContext();
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11SamplerState> sampler;
    context->RSGetState(raster.GetAddressOf());
    context->PSGetSamplers(0, 1, sampler.GetAddressOf());
    Renderer::SetDepthEnable(true);
    Renderer::SetCullMode(D3D11_CULL_NONE);
    Matrix4x4 world = Matrix4x4::Identity;
    Renderer::SetWorldMatrix(&world);
    m_shader.SetGPU(); m_material.SetGPU(); m_texture.SetGPU();
    m_vertices.SetGPU(); m_indices.SetGPU();
    context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->DrawIndexed(m_indexCount, 0, 0);
    context->PSSetSamplers(0, 1, sampler.GetAddressOf());
    context->RSSetState(raster.Get());
}
