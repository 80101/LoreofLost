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
	m_trails.clear();
}
