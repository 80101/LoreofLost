/** @file
 * @brief （概要）飛翔体の軌跡を描くバッファと描画処理。
 */
#include "ProjectileTrailRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <d3d11.h>
#include "CShader.h"
#include "LineDrawer.h"
#include "Dx11Helper.h"
#include "../resources/MeshManager.h"
#include "Camera.h"
#include "../math/Utility.h"

namespace
{
	/** @brief （概要）HLSL側の定数バッファと同じ並びで矢の色を渡す。 */
	struct ProjectileTintConstants
	{
		DirectX::XMFLOAT4 tint;
		DirectX::XMFLOAT4 glow;
	};
	/** @brief （概要）通常攻撃矢専用ピクセルシェーダーの登録名。 */
	constexpr const char* kProjectileTintShader = "ProjectileTintShader";
	/** @brief （概要）矢の色を渡すHLSL定数バッファの番号。 */
	constexpr UINT kProjectileTintSlot = 8;
	/** @brief （概要）軌道帯の画面上の太さ。 */
	constexpr float kProjectileTrailWidth = 3.0f;
	/** @brief （概要）軌道描画後に戻す既定の線幅。 */
	constexpr float kDefaultLineWidth = 3.0f;
	/** @brief （概要）プレイヤー側の矢に使う青色。 */
	const DirectX::XMFLOAT4 kPlayerBlue(0.10f, 0.52f, 1.0f, 1.0f);
	/** @brief （概要）敵側の矢に使う赤色。 */
	const DirectX::XMFLOAT4 kEnemyRed(1.0f, 0.12f, 0.12f, 1.0f);
	/** @brief （概要）プレイヤー側のQを氷らしく見せる水色。 */
	const DirectX::XMFLOAT4 kPlayerIce(0.40f, 0.88f, 1.0f, 1.0f);
	/** @brief （概要）敵側のQを炎らしく見せる橙色。 */
	const DirectX::XMFLOAT4 kEnemyFire(1.0f, 0.34f, 0.06f, 1.0f);
}

bool ProjectileTrailRenderer::Initialize()
{
    /** @details （詳細）既存の白い命中画像を使い、半径方向の減衰は専用PSで作る。新規画像は追加しない。 */
    if(!m_qLightTexture.Load(std::string("assets/texture/hit_particle.png")))return false;
    m_qLightShader.Create("shader/unlitTextureVS.hlsl","shader/qSoftLightPS.hlsl");
    m_qLightMesh.Init(1,1,1,1,Color(1,1,1,1),Vector3(0,0,-1));
    m_qLightRenderer.Init(m_qLightMesh);
    MATERIAL light{};light.Diffuse=Color(1,1,1,1);light.TextureEnable=TRUE;m_qLightMaterial.Create(light);
    D3D11_DEPTH_STENCIL_DESC depth{};depth.DepthEnable=TRUE;depth.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;depth.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
    if(FAILED(Renderer::GetDevice()->CreateDepthStencilState(&depth,m_qLightDepth.GetAddressOf())))return false;
	if (!ShaderManager::Contains(kProjectileTintShader))
	{
		auto shader = std::make_unique<CShader>();
		shader->Create("shader/vertexLightingVS.hlsl", "shader/projectileTintPS.hlsl");
		if (!ShaderManager::Register(kProjectileTintShader, std::move(shader))) return false;
	}

	D3D11_BUFFER_DESC description{};
	description.ByteWidth = sizeof(ProjectileTintConstants);
	description.Usage = D3D11_USAGE_DYNAMIC;
	description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	if (FAILED(Renderer::GetDevice()->CreateBuffer(&description, nullptr, m_tintBuffer.GetAddressOf())))
		return false;

	m_initialized = true;
	return true;
}

void ProjectileTrailRenderer::Advance(float deltaSeconds)
{
	if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f) return;
	const float dt = (std::min)(deltaSeconds, 0.1f);
	m_frameSeconds=dt;
	for (Trail& trail : m_trails)
	{
		for (TrailPoint& point : trail.points) point.age += dt;
		while (!trail.points.empty() && trail.points.front().age >= kTrailLifetime)
			trail.points.pop_front();
	}
	m_trails.erase(std::remove_if(m_trails.begin(), m_trails.end(),
		[](const Trail& trail) { return trail.points.empty(); }), m_trails.end());
}

void ProjectileTrailRenderer::Track(uint64_t order, const Vector3& previous,
	const Vector3& current, bool fromPlayer)
{
	if (order == 0 || (current - previous).LengthSquared() < 0.01f) return;
	auto found = std::find_if(m_trails.begin(), m_trails.end(),
		[order](const Trail& trail) { return trail.order == order; });
	if (found == m_trails.end())
	{
		Trail fresh{};
		fresh.order = order;
		fresh.fromPlayer = fromPlayer;
		fresh.points.push_back({ previous, m_frameSeconds });
		m_trails.push_back(std::move(fresh));
		found = std::prev(m_trails.end());
	}
	found->fromPlayer = fromPlayer;
	/** @brief （概要）固定時間間隔で位置を補間して記録し、高FPSでも履歴が短くならないようにする。
	 * @details （詳細）矢先端だけは毎フレーム更新し、次の記録時に除去する。固定記録の密度は変えない。 */
	if(found->hasHead && !found->points.empty()) found->points.pop_back();
	found->hasHead=false;
	float time=kSampleInterval-found->sampleElapsed;
	for(; time<=m_frameSeconds; time+=kSampleInterval)
	{
		const float t=m_frameSeconds>0 ? time/m_frameSeconds : 1;
		found->points.push_back({previous+(current-previous)*t,m_frameSeconds-time});
	}
	found->sampleElapsed=std::fmod(found->sampleElapsed+m_frameSeconds,kSampleInterval);
	if(found->points.empty() || (found->points.back().position-current).LengthSquared()>0.000001f)
	{
		found->points.push_back({current,0});
		found->hasHead=true;
	}
	while (found->points.size() > kMaxTrailPoints) found->points.pop_front();
}

void ProjectileTrailRenderer::UploadTint(bool fromPlayer, bool qArrow, bool glow, float opacity)
{
	if (!m_initialized || !m_tintBuffer) return;
	const DirectX::XMFLOAT4& tint = qArrow
		? (fromPlayer ? kPlayerIce : kEnemyFire)
		: (fromPlayer ? kPlayerBlue : kEnemyRed);
	const ProjectileTintConstants values{
		tint,
		DirectX::XMFLOAT4(glow ? 1.0f : 0.0f, std::clamp(opacity, 0.0f, 1.0f), 0.0f, 0.0f)
	};
	D3D11_MAPPED_SUBRESOURCE mapped{};
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (FAILED(context->Map(m_tintBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	std::memcpy(mapped.pData, &values, sizeof(values));
	context->Unmap(m_tintBuffer.Get(), 0);
	ShaderManager::Get<CShader>(kProjectileTintShader)->SetGPU();
	context->PSSetConstantBuffers(kProjectileTintSlot, 1, m_tintBuffer.GetAddressOf());
}

void ProjectileTrailRenderer::SetArrowTint(bool fromPlayer)
{
	UploadTint(fromPlayer, false, false, 0.0f);
}

void ProjectileTrailRenderer::SetArrowGlow(bool fromPlayer, float opacity)
{
	UploadTint(fromPlayer, false, true, opacity);
}
void ProjectileTrailRenderer::SetQArrowTint(bool fromPlayer)
{
	UploadTint(fromPlayer, true, false, 0.0f);
}

void ProjectileTrailRenderer::SetQArrowGlow(bool fromPlayer, float opacity)
{
	UploadTint(fromPlayer, true, true, opacity);
}

void ProjectileTrailRenderer::Draw()
{
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthEnable(true);
	SetLineWidth(kProjectileTrailWidth);
	for (const Trail& trail : m_trails)
	{
		const DirectX::XMFLOAT4& tint = trail.fromPlayer ? kPlayerBlue : kEnemyRed;
		for (std::size_t i = 1; i < trail.points.size(); ++i)
		{
			const TrailPoint& tail = trail.points[i - 1];
			const TrailPoint& head = trail.points[i];
			Vector3 direction = head.position - tail.position;
			const float length = direction.Length();
			if (length < 0.01f) continue;
			direction /= length;
			const float fade = std::clamp(1.0f - tail.age / kTrailLifetime, 0.0f, 1.0f);
			LineDrawerDraw(length, tail.position, direction,
				Color(tint.x, tint.y, tint.z, 0.68f * fade));
		}
	}
	SetLineWidth(kDefaultLineWidth);
}

void ProjectileTrailRenderer::Clear()
{
    m_qLights.clear();
	m_trails.clear();
}

void ProjectileTrailRenderer::EmitQSoftLight(const Vector3& position,bool fromPlayer,bool impact)
{
    if(m_qLights.size()>=128)m_qLights.erase(m_qLights.begin());
    /** @details （詳細）発射0.18秒・半径9、命中0.24秒・半径13。少数の周囲光も同じ寿命で広がる。 */
    m_qLights.push_back({position,fromPlayer,0,impact ? .24f:.18f,impact ? 13.f:9.f,true});
    for(int i=0;i<4;++i)
    {
        const float a=i*2*PI/4;
        if(m_qLights.size()>=128)m_qLights.erase(m_qLights.begin());
        m_qLights.push_back({position+Vector3(std::cos(a)*4, std::sin(a)*4,0),fromPlayer,0,.16f,3.f,true});
    }
}

void ProjectileTrailRenderer::TrackQSoftLight(const Vector3& previous,const Vector3& current,float seconds,float& remainder,bool fromPlayer)
{
    if(!std::isfinite(seconds)||seconds<=0)return;
    /** @details （詳細）1/60秒間隔。長いフレームも最大16サンプルに制限し、取得・命中の計算は一切変更しない。 */
    constexpr float interval=1.f/60;
    float next=interval-remainder;
    int count=0;
    while(next<=seconds && count<16)
    {
        if(m_qLights.size()>=128)m_qLights.erase(m_qLights.begin());
        m_qLights.push_back({Vector3::Lerp(previous,current,next/seconds),fromPlayer,seconds-next,.16f,6.f,false});
        next+=interval;++count;
    }
    remainder=std::fmod(remainder+seconds,interval);
}

void ProjectileTrailRenderer::AdvanceQSoftLight(float seconds)
{
    if(!std::isfinite(seconds)||seconds<=0)return;
    for(auto& light:m_qLights)light.age+=seconds;
    m_qLights.erase(std::remove_if(m_qLights.begin(),m_qLights.end(),[](const SoftLight& light){return light.age>=light.lifetime;}),m_qLights.end());
}

void ProjectileTrailRenderer::DrawQSoftLight(const Camera& camera)
{
    if(!m_initialized || m_qLights.empty())return;
    /** @details （詳細）Qの外周だけ半径を15%広げ、濃さを0.35から0.28へ下げる。
     * 芯は同じ寸法のまま濃さを0.65から0.78へ上げる。動き・粒数・寿命・花の光は変更しない。 */
    constexpr float kQOuterRadiusScale=1.15f;
    constexpr float kQOuterOpacity=.28f;
    constexpr float kQCoreOpacity=.78f;
    constexpr float kQOriginalCoreRadiusScale=.34f;
    std::vector<SoftParticle> particles;particles.reserve(m_qLights.size());
    for(const auto& light:m_qLights)
    {
        const float t=std::clamp(light.age/light.lifetime,0.f,1.f),fade=(1-t)*(1-t);
        const float radius=light.radius*(light.burst ? 1+1.5f*t : 1-.7f*t);
        const Color outer=light.fromPlayer ? Color(.2f,.65f,1,kQOuterOpacity*fade) : Color(1,.28f,.05f,kQOuterOpacity*fade);
        const Color core=light.fromPlayer ? Color(.8f,.96f,1,kQCoreOpacity*fade) : Color(1,.85f,.55f,kQCoreOpacity*fade);
        particles.push_back({light.position,radius*kQOuterRadiusScale,outer,core,kQOriginalCoreRadiusScale/kQOuterRadiusScale});
    }
    DrawSoftParticles(camera,particles);
}

void ProjectileTrailRenderer::DrawSoftParticles(const Camera& camera,const std::vector<SoftParticle>& particles)
{
    if(!m_initialized || particles.empty())return;
    auto* context=Renderer::GetDeviceContext();
    ComPtr<ID3D11DepthStencilState> oldDepth;UINT stencil=0;context->OMGetDepthStencilState(oldDepth.GetAddressOf(),&stencil);
    ComPtr<ID3D11BlendState> oldBlend;float factors[4];UINT mask=0;context->OMGetBlendState(oldBlend.GetAddressOf(),factors,&mask);
    ComPtr<ID3D11RasterizerState> oldRaster;context->RSGetState(oldRaster.GetAddressOf());
    context->OMSetDepthStencilState(m_qLightDepth.Get(),0);Renderer::SetBlendState(BS_ADDITIVE);Renderer::SetCullMode(D3D11_CULL_NONE);
    m_qLightShader.SetGPU();m_qLightTexture.SetGPU();
    auto view=camera.GetViewMatrix(),projection=camera.GetProjMatrix();
    Renderer::SetViewMatrix(&view);Renderer::SetProjectionMatrix(&projection);
    for(const auto& light:particles)
    {
        const float radius=light.radius;
        /** @details （詳細）外周は大きく薄い陣営色、芯は小さく白に近い色。サイズは半径から直径へ変換する。 */
        for(int layer=0;layer<2;++layer)
        {
            const float size=2*radius*(layer==0 ? 1.f:light.coreRadiusScale);
            Matrix4x4 world=Matrix4x4::CreateScale(size)*utility::CaliculateBillBoardMtx(camera.GetViewMatrix());
            world._41=light.position.x;world._42=light.position.y;world._43=light.position.z;
            Renderer::SetWorldMatrix(&world);
            const Color color=layer==0 ? light.outer : light.core;
            m_qLightMaterial.SetDiffuse(color);m_qLightMaterial.Update();m_qLightMaterial.SetGPU();m_qLightRenderer.Draw();
        }
    }
    context->OMSetDepthStencilState(oldDepth.Get(),stencil);context->OMSetBlendState(oldBlend.Get(),factors,mask);context->RSSetState(oldRaster.Get());
}
