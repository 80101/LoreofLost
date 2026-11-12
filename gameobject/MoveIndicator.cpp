#include "MoveIndicator.h"
#include "../system/MapCollision.h"
#include "../system/meshmanager.h"
#include <algorithm>
#include <cmath>
#include <cassert>

namespace
{
    /** @brief （概要）クリック受付を見つけやすくする表示時間と、従来比1.3倍の矢印サイズ。 */
    constexpr float kDuration=0.45f;
    constexpr float kMarkerScale=1.3f;
    /** @brief （概要）拡大後の矢印と暗い縁取りまで含めて、床の取得範囲を確保する。 */
    constexpr float kGroundRadius=32.0f;
    float CrossXZ(const Vector3& a,const Vector3& b) { return a.x*b.z-a.z*b.x; }
}
void MoveIndicator::init()
{
    Reset();
    if (!ShaderManager::Contains("MoveIndicatorShader"))
    {
        auto shader=std::make_unique<CShader>();
        shader->Create("shader/unlitTextureVS.hlsl","shader/unlitTexturePS.hlsl");
        ShaderManager::Register("MoveIndicatorShader",std::move(shader));
    }
    MATERIAL material{};
    material.Diffuse=Color(1,1,1,1);
    material.TextureEnable=FALSE;
    m_material.Create(material);
    D3D11_DEPTH_STENCIL_DESC depth{};
    depth.DepthEnable=TRUE;
    depth.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
    depth.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
    HRESULT hr=Renderer::GetDevice()->CreateDepthStencilState(&depth,m_depth.GetAddressOf());
    assert(SUCCEEDED(hr));
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode=D3D11_FILL_SOLID;
    raster.CullMode=D3D11_CULL_NONE;
    raster.DepthClipEnable=TRUE;
    hr=Renderer::GetDevice()->CreateRasterizerState(&raster,m_raster.GetAddressOf());
    assert(SUCCEEDED(hr));
}
void MoveIndicator::Show(const Vector3& pos,bool attackMove)
{
    m_center=pos;
    m_attackMove=attackMove;
    /** @details （詳細）床全体の検索はクリック時だけ行い、描画中は近くの面だけを使う。 */
    m_triangles=m_ground ? m_ground->GetGroundTriangles(pos,kGroundRadius) : std::vector<std::array<Vector3,3>>{};
    m_lifeTime=kDuration;
    m_active=!m_triangles.empty();
}
void MoveIndicator::update(uint64_t delta)
{
    if (!m_active) return;
    m_lifeTime=(std::max)(0.0f,m_lifeTime-static_cast<float>(delta)/1000000.0f);
    if (m_lifeTime<=0) Reset();
}
void MoveIndicator::Project(const std::vector<Vector3>& shape,const Color& color,std::vector<VERTEX_3D>& vertices) const
{
    for (const auto& t : m_triangles)
    {
        const float area=CrossXZ(t[1]-t[0],t[2]-t[0]);
        if (std::abs(area)<0.0001f) continue;
        std::vector<Vector3> polygon=shape;
        /** @details （詳細）床の3辺で図形を切り抜く。断片ごとに床の傾きを使うので、折れ目でも埋まらない。 */
        for (int edge=0;edge<3 && !polygon.empty();++edge)
        {
            const Vector3 a=t[edge],b=t[(edge+1)%3];
            const auto side=[&](const Vector3& p) { return CrossXZ(b-a,p-a)*(area>0 ? 1.0f : -1.0f); };
            std::vector<Vector3> clipped;
            Vector3 previous=polygon.back();
            float previousSide=side(previous);
            for (const auto& point : polygon)
            {
                const float currentSide=side(point);
                if ((currentSide>=0)!=(previousSide>=0))
                    clipped.push_back(previous+(point-previous)*(previousSide/(previousSide-currentSide)));
                if (currentSide>=0) clipped.push_back(point);
                previous=point;
                previousSide=currentSide;
            }
            polygon=std::move(clipped);
        }
        Vector3 normal=(t[1]-t[0]).Cross(t[2]-t[0]);
        normal.Normalize();
        if (normal.y<0) normal=-normal;
        const auto vertex=[&](Vector3 p)
        {
            const float u=CrossXZ(p-t[0],t[2]-t[0])/area;
            const float v=CrossXZ(t[1]-t[0],p-t[0])/area;
            p.y=t[0].y+u*(t[1].y-t[0].y)+v*(t[2].y-t[0].y);
            VERTEX_3D out{};
            /** @details （詳細）法線へ0.3浮かせ、地面と同じ深度でちらつく現象を防ぐ。 */
            out.Position=p+normal*0.3f;
            out.Normal=normal;
            out.Diffuse=color;
            return out;
        };
        for (size_t i=1;i+1<polygon.size();++i)
        {
            vertices.push_back(vertex(polygon[0]));
            vertices.push_back(vertex(polygon[i]));
            vertices.push_back(vertex(polygon[i+1]));
        }
    }
}
void MoveIndicator::draw(uint64_t)
{
    if (!m_active) return;
    const float elapsed=kDuration-m_lifeTime;
    const float gather=(std::min)(1.0f,elapsed/0.15f);
    const float ease=1.0f-(1.0f-gather)*(1.0f-gather);
    /** @details （詳細）出現時は最初から不透明にし、入力受付を即座に知らせる。最後の0.18秒だけ薄くする。 */
    const float alpha=(std::min)(1.0f,m_lifeTime/0.18f);
    std::vector<VERTEX_3D> vertices;
    const Color border(0.055f,0.065f,0.035f,alpha*0.95f);
    const Color gold=m_attackMove ? Color(1.0f,0.68f,0.38f,alpha) : Color(1.0f,0.96f,0.73f,alpha);
    const Color inner=m_attackMove ? Color(0.8f,0.15f,0.08f,alpha) : Color(0.43f,0.85f,0.52f,alpha);
    for (int i=0;i<3;++i)
    {
        const float angle=i*6.2831853f/3.0f;
        const Vector3 outward(std::sin(angle),0,std::cos(angle));
        const Vector3 tangent(outward.z,0,-outward.x);
        const Vector3 center=m_center+outward*((15.0f-7.0f*ease)*kMarkerScale);
        /** @details （詳細）サイズを1.3倍にし、V字の内側の折れ点も広げて線を太くする。
         * 中心へ寄る距離は従来より増やすが、矢印そのものの大きさは保つ。 */
        const Vector3 tip=center-outward*(4.0f*kMarkerScale);
        const Vector3 notch=center+outward*(1.6f*kMarkerScale);
        /** @details （詳細）暗い縁、明るい本体、緑の内側の順に重ねる。
         * 同じ床への投影と深度テストを全レイヤーに使い、斜面や人物との前後関係を保つ。 */
        for (int layer=0;layer<3;++layer)
        {
            for (float sign : {-1.0f,1.0f})
            {
                const Vector3 wing=center+outward*(4.5f*kMarkerScale)+tangent*(4.5f*sign*kMarkerScale);
                const Vector3 middle=(tip+wing+notch)/3.0f;
                const float scale=layer==0 ? 1.32f : (layer==1 ? 1.0f : 0.52f);
                Project({middle+(tip-middle)*scale,middle+(wing-middle)*scale,middle+(notch-middle)*scale},
                    layer==0 ? border : (layer==1 ? gold : inner),vertices);
            }
        }
    }
    const Vector3 borderX(3.0f,0,0),borderZ(0,0,3.0f);
    Project({m_center+borderX,m_center+borderZ,m_center-borderX,m_center-borderZ},border,vertices);
    const Vector3 x(1.6f*kMarkerScale,0,0),z(0,0,1.6f*kMarkerScale);
    Project({m_center+x,m_center+z,m_center-x,m_center-z},gold,vertices);
    if (vertices.empty()) return;
    if (vertices.size()>m_vertexCapacity)
    {
        m_vertices.Create(vertices);
        m_vertexCapacity=vertices.size();
    }
    else m_vertices.Modify(vertices);
    auto* context=Renderer::GetDeviceContext();
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> oldDepth;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> oldRaster;
    UINT oldStencil=0;
    context->OMGetDepthStencilState(oldDepth.GetAddressOf(),&oldStencil);
    context->RSGetState(oldRaster.GetAddressOf());
    /** @details （詳細）人物の深度で隠し、自身は深度を書かない。後から描く人物も遮らない。描画後に設定を戻す。 */
    context->OMSetDepthStencilState(m_depth.Get(),0);
    context->RSSetState(m_raster.Get());
    Matrix4x4 world=Matrix4x4::Identity;
    Renderer::SetWorldMatrix(&world);
    ShaderManager::Get<CShader>("MoveIndicatorShader")->SetGPU();
    m_material.SetGPU();
    m_vertices.SetGPU();
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->Draw(static_cast<UINT>(vertices.size()),0);
    context->OMSetDepthStencilState(oldDepth.Get(),oldStencil);
    context->RSSetState(oldRaster.Get());
}
