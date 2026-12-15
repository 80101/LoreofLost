/** @file
 * @brief （概要）地形上の射程・Q照準・資源・飛翔体の表示。
 * @details （詳細）状態はBattleSceneが所有し、呼び出し位置・描画順・時間進行を維持する。
 */
#include "../../scene/BattleScene.h"
#include "BattleUiText.h"
#include "../../system/imgui/imgui.h"
#include "../../system/scene/SceneManager.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
using BattleUiDetail::UiUtf8;
#include "../../settings/ControlMode.h"
#include "../../system/rendering/Renderer.h"
#include "../../system/rendering/CShader.h"
#include "../../system/resources/MeshManager.h"
#include "../../system/rendering/LineDrawer.h"
#include "../../system/rendering/PlaneDrawer.h"
#include "../../system/rendering/SphereDrawer.h"
#include "../../system/rendering/CapsuleDrawer.h"

/** @brief （概要）プレイヤーQの照準画像と流光を地形上へ描く。 */
void BattleScene::DrawPlayerQAimTelegraph()
{
	if (!m_matchStarted || m_spacingMatchEnded) return;
	if (!m_qAimReady)
	{
		// Keep aiming readable if the optional texture cannot be loaded.
		SetLineWidth(m_spacingSettings.qWidth * 2.0f);
		LineDrawerDraw(m_spacingSettings.qRange, m_playerPoke.start,
			m_playerPoke.direction, Color(0.38f, 0.82f, 1.0f, m_spacingSettings.qAimOpacity*0.615f));
		SetLineWidth(3.0f);
		return;
	}

	// qWidth is the radius used by SetBoundingCapsule for the flying Q.
	// Scaling local X from -1 to +1 gives the same 2 * qWidth diameter.
	const Vector3& direction = m_playerPoke.direction;
	const float yaw = std::atan2(direction.x, direction.z);
	const float groundY = m_floorCollision.GetGroundHeight(
		m_playerPoke.start.x, m_playerPoke.start.z) + 8.0f;
	Matrix4x4 world =
		Matrix4x4::CreateScale(m_spacingSettings.qWidth, 1.0f, m_spacingSettings.qRange) *
		Matrix4x4::CreateRotationY(yaw) *
		Matrix4x4::CreateTranslation(m_playerPoke.start.x, groundY, m_playerPoke.start.z);
	Renderer::SetWorldMatrix(&world);
	// Aiming is UI: keep it visible even where the visual map sits above the
	// collision mesh. Characters are drawn afterwards and remain in front.
	Renderer::SetDepthEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetCullMode(D3D11_CULL_NONE);
	Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	ShaderManager::Get<CShader>("QAimTelegraphShader")->SetGPU();
	m_qAimVertices.SetGPU();
	m_qAimIndices.SetGPU();
	/** @details （詳細）本体の濃さだけを描画時に反映し、内側の光の濃さとは独立させる。 */
	m_qAimMaterial.SetDiffuse(Color(1,1,1,m_spacingSettings.qAimOpacity)); m_qAimMaterial.Update();
	m_qAimMaterial.SetGPU();
	m_qAimTexture.SetGPU();
	Renderer::GetDeviceContext()->DrawIndexed(4, 0, 0);
	if(m_qAimFlowReady)
	{
		/** @details （詳細）光は根元5%から先端手前まで内側を移動し、周期の前後で薄く消す。
		 * 外枠や矢じりは動かさず、表示射程・攻撃判定・予告方向は変更しない。 */
		const float travel=0.05f+0.70f*m_qAimFlowPhase;
		const Vector3 start=m_playerPoke.start+direction*(m_spacingSettings.qRange*travel);
		Matrix4x4 flowWorld=Matrix4x4::CreateScale(m_spacingSettings.qWidth*0.24f,1.0f,m_spacingSettings.qRange*0.22f)*
			Matrix4x4::CreateRotationY(yaw)*Matrix4x4::CreateTranslation(start.x,groundY,start.z);
		Renderer::SetWorldMatrix(&flowWorld);
		m_qAimFlowVertices.SetGPU(); m_qAimFlowTexture.SetGPU();
		m_qAimMaterial.SetDiffuse(Color(1,1,1,m_spacingSettings.qAimFlowOpacity*std::sin(PI*m_qAimFlowPhase)));
		m_qAimMaterial.Update(); m_qAimMaterial.SetGPU();
		Renderer::GetDeviceContext()->DrawIndexed(4,0,0);
		m_qAimMaterial.SetDiffuse(Color(1,1,1,1)); m_qAimMaterial.Update();
	}
	/** @details （詳細）光画像が未読込の場合も共用マテリアルの不透明度を白へ戻す。 */
	m_qAimMaterial.SetDiffuse(Color(1,1,1,1)); m_qAimMaterial.Update();
	Renderer::SetCullMode(D3D11_CULL_BACK);
	Renderer::SetDepthEnable(true);
}

/** @brief （概要）両者の射程輪郭を画像で描き、操作時と危険な距離だけを強調する。
 * @details （詳細）画像の円周は中心から画像半幅の約0.79倍にあるため、表示倍率で実際の射程に合わせる。
 * 床の後、キャラクターの前に描くことで、画像が人物に重ならないようにする。 */
void BattleScene::DrawAttackRanges()
{
	if (!m_matchStarted || m_spacingMatchEnded || !m_player || m_player->IsDead()) return;
	constexpr float imageRadius=0.79f;
	const auto ground=[this](const Vector3& p) { return Vector3(p.x,m_floorCollision.GetGroundHeight(p.x,p.z)+8.0f,p.z); };
	const auto drawCircle=[&](CTexture& texture,const Vector3& p,float radius,float fraction,float opacity,float angle=0.0f)
	{
		const Vector3 center=ground(p);
		const float width=2.0f*radius/fraction;
		Matrix4x4 world=Matrix4x4::CreateScale(width,width,1)*Matrix4x4::CreateRotationX(PI*0.5f)*
			Matrix4x4::CreateRotationY(angle)*Matrix4x4::CreateTranslation(center);
		PlaneDrawerDrawTextured(world,texture,Color(1,1,1,opacity));
	};
	Renderer::SetDepthEnable(false);
	Renderer::SetCullMode(D3D11_CULL_NONE);
	Renderer::SetBlendState(BS_ALPHABLEND);
	const bool showPlayer=ControlMode::Get()==ControlMode::Mode::Easy || m_attackMoveArmed || m_playerRangeFlash>0;
	if (showPlayer)
	{
		const float radius=m_player->GetAttackRange();
		if (m_rangeFillReady && m_playerRangeFlash>0)
			drawCircle(m_rangeFillTexture,m_player->getPos(),radius,1.0f,m_spacingSettings.rangeFillOpacity*(m_playerRangeFlash/m_playerRangeFlashDuration));
		if (m_playerRangeReady) drawCircle(m_playerRangeOutline,m_player->getPos(),radius,imageRadius,m_spacingSettings.playerRangeOpacity,m_rangeRotationAngles[0]);
	}
	if (m_showEnemyAttackRange && m_enemyRangeReady)
	{
		for (const auto& candidate:m_enemies)
		{
			const auto* boss=dynamic_cast<const BossEnemy*>(candidate.get());
			if (!boss || boss->IsDead()) continue;
			const Vector3 enemyPos=boss->getPos();
			const float radius=boss->GetAttackRange();
			drawCircle(m_enemyRangeOutline,enemyPos,radius,imageRadius,m_spacingSettings.enemyRangeOpacity,m_rangeRotationAngles[1]);
			const Vector3 diff=m_player->getPos()-enemyPos;
			if (diff.x*diff.x+diff.z*diff.z>radius*radius || m_spacingSettings.enemyRangeHighlight<=0.0f) continue;
			/** @details （詳細）強調用の扇形には輪郭の回転角を加えず、常にプレイヤー側の輪郭を明るくする。 */
			const float yaw=-std::atan2(diff.z,diff.x);
			const float half=radius/imageRadius;
			Matrix4x4 world=Matrix4x4::CreateScale(half,1,half)*Matrix4x4::CreateRotationY(yaw)*Matrix4x4::CreateTranslation(ground(enemyPos));
			Renderer::SetWorldMatrix(&world);
			ShaderManager::Get<CShader>("QAimTelegraphShader")->SetGPU();
			/** @details （詳細）強調の不透明度だけを一時変更し、描画後はQの予告線用に白へ戻す。 */
			m_qAimMaterial.SetDiffuse(Color(1,1,1,m_spacingSettings.enemyRangeHighlight));
			m_qAimMaterial.Update(); m_qAimMaterial.SetGPU(); m_enemyRangeOutline.SetGPU(); m_enemyRangeHighlight.SetGPU();
			Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			Renderer::GetDeviceContext()->Draw(32*6,0);
			m_qAimMaterial.SetDiffuse(Color(1,1,1,1)); m_qAimMaterial.Update();
		}
	}
	Renderer::SetCullMode(D3D11_CULL_BACK);
	Renderer::SetDepthEnable(true);
}

/** @brief （概要）射程・陣地猶予・資源・Qと矢の表示を既存順序で描く。 */
void BattleScene::DrawSpacingMatch()
{
	DrawAttackRanges();
	/** @brief （概要）敵陣の残り猶予を、プレイヤーの足元の地面に沿う円弧で描く。 */
	if (m_player && !m_player->IsDead() && m_matchStarted && !m_spacingMatchEnded &&
		m_practice.TerritoryDamageEnabled(m_spacingSettings.territoryPenaltyEnabled) && m_spacingSettings.showTerritoryRing &&
		m_playerTerritoryTimer > 0.0)
	{
		const float remaining = std::clamp(1.0f - static_cast<float>(m_playerTerritoryTimer) /
			(std::max)(0.01f, m_spacingSettings.territoryGraceSeconds), 0.0f, 1.0f);
		const Vector3 center = m_player->getPos();
		const auto& rgb = m_spacingSettings.territoryEdgeColor;
		constexpr int segments = 64;
		constexpr float radius = 27.0f;
		float opacity = std::clamp(m_spacingSettings.territoryRingOpacity, 0.0f, 1.0f);
		/** @details （詳細）猶予の残り25%に入ったら点滅を始め、期限直前ほど速くする。 */
		if (remaining <= 0.25f)
		{
			const float urgency = 1.0f - remaining / 0.25f;
			const float blinkHz = 2.0f + 6.0f * urgency;
			const float blink = 0.35f + 0.65f * (0.5f + 0.5f * std::sinf(
				static_cast<float>(m_combatTime) * 2.0f * PI * blinkHz));
			opacity *= blink;
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		SetLineWidth(2.4f);
		for (int i = 0; i < segments; ++i)
		{
			const float a0 = -PI * 0.5f + 2.0f * PI * i / segments;
			const float a1 = -PI * 0.5f + 2.0f * PI * (i + 1) / segments;
			Vector3 p0(center.x + cosf(a0) * radius, 0.0f, center.z + sinf(a0) * radius);
			Vector3 p1(center.x + cosf(a1) * radius, 0.0f, center.z + sinf(a1) * radius);
			p0.y = m_floorCollision.GetGroundHeight(p0.x, p0.z) + 8.0f;
			p1.y = m_floorCollision.GetGroundHeight(p1.x, p1.z) + 8.0f;
			const Vector3 edge = p1 - p0;
			const bool timeLeft = static_cast<float>(i) / segments < remaining;
			LineDrawerDraw(edge.Length(), p0, edge, timeLeft
				? Color(rgb[0], rgb[1], rgb[2], opacity)
				: Color(0.12f, 0.11f, 0.09f, opacity * 0.55f));
		}
		SetLineWidth(3.0f);
	}
	const bool resourceReady = !m_resource.IsDead();
	const float previewSeconds = (std::min)(m_spacingSettings.resourcePreviewSeconds,
		m_spacingSettings.resourceInterval);
	/** @brief （概要）資源の位置に石台座を常設し、地面に沿って待機時間の円を描く。 */
	{
		const Vector3 center = m_resource.getPos();
		const float groundY = m_floorCollision.GetGroundHeight(center.x, center.z);
		constexpr float pedestalScale = 15.0f;
		SRT pedestal{};
		pedestal.pos = Vector3(center.x, groundY - 0.5f, center.z) + m_resourcePedestalLocalOffset * pedestalScale;
		pedestal.scale = Vector3(pedestalScale, pedestalScale, pedestalScale);
		pedestal.rot = m_resourcePedestalRotation;
		Matrix4x4 world = pedestal.GetMatrix();
		Renderer::SetWorldMatrix(&world);
		Renderer::SetDepthEnable(true);
		Renderer::SetCullMode(D3D11_CULL_BACK);
		Renderer::SetBlendState(BS_ALPHABLEND);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		MeshManager::getRenderer<CStaticMeshRenderer>("shitou_02.FBX")->DrawWithMaterial(m_resourcePedestalMaterial);

		/** @details （詳細）取得直後から次の出現まで円を伸ばし、取得可能な間は完成状態を保つ。 */
		const float progress = resourceReady ? 1.0f : (m_resourceWaitDuration > 0.0f
			? std::clamp(1.0f - m_resourceTimer / m_resourceWaitDuration, 0.0f, 1.0f) : 0.0f);
		const float flash = resourceReady ? std::clamp(1.0f - m_resourceVisualAge / 0.45f, 0.0f, 1.0f) : 0.0f;
		constexpr int segments = 96;
		constexpr float radius = 21.0f;
		/** @details （詳細）暗い石色の幅広い縁を敷き、その上に進行分だけ金色の帯を重ねる。 */
		for (int i = 0; i < segments; ++i)
		{
			const float a0 = -PI * 0.5f + 2.0f * PI * i / segments;
			const float a1 = -PI * 0.5f + 2.0f * PI * (i + 1) / segments;
			const Vector3 p0(center.x + cosf(a0) * radius, groundY, center.z + sinf(a0) * radius);
			const Vector3 p1(center.x + cosf(a1) * radius, groundY, center.z + sinf(a1) * radius);
			const Vector3 edge = p1 - p0;
			const Vector3 midpoint = (p0 + p1) * 0.5f;
			const float yaw = std::atan2(-edge.z, edge.x);
			const Vector3 rotation(PI * 0.5f, yaw, 0.0f);
			const float segmentGround = m_floorCollision.GetGroundHeight(midpoint.x, midpoint.z);
			PlaneDrawerDraw(rotation, edge.Length() * 1.08f, 5.0f,
				Color(0.10f, 0.09f, 0.07f, 0.95f), midpoint.x, segmentGround + 1.7f, midpoint.z);

			/** @details （詳細）端の区間も時間に比例して伸ばし、取得可能時には短く明るくする。 */
			const float filled = std::clamp(progress * segments - static_cast<float>(i), 0.0f, 1.0f);
			if (filled > 0.0f)
			{
				const Vector3 goldCenter = p0 + edge * (filled * 0.5f);
				const float goldGround = m_floorCollision.GetGroundHeight(goldCenter.x, goldCenter.z);
				PlaneDrawerDraw(rotation, edge.Length() * filled * 1.04f, 3.3f + flash * 0.7f,
					Color(0.78f + flash * 0.22f, 0.50f + flash * 0.36f, 0.10f + flash * 0.32f, 0.96f),
					goldCenter.x, goldGround + 1.9f, goldCenter.z);
			}
		}
	}
	if (resourceReady || (previewSeconds > 0.0f && m_resourceTimer <= previewSeconds))
	{
		const Vector3 center = m_resource.getPos();
		const float previewProgress = resourceReady ? 1.0f :
			std::clamp(1.0f - m_resourceTimer / previewSeconds, 0.0f, 1.0f);
		const float previewEased = 1.0f - (1.0f - previewProgress) * (1.0f - previewProgress) * (1.0f - previewProgress);
		const float growthProgress = !resourceReady || m_spacingSettings.resourceAppearSeconds <= 0.0f ?
			(resourceReady ? 1.0f : 0.0f) :
			std::clamp(m_resourceVisualAge / m_spacingSettings.resourceAppearSeconds, 0.0f, 1.0f);
		const float growthEased = 1.0f - (1.0f - growthProgress) * (1.0f - growthProgress) * (1.0f - growthProgress);
		SRT resourceSrt{};
		resourceSrt.pos = center + Vector3(0.0f,
			m_spacingSettings.resourceModelOffsetY - m_spacingSettings.resourceRiseDistance * (1.0f - previewEased), 0.0f);
		const float visibleScale = m_spacingSettings.resourceModelScale *
			m_spacingSettings.resourcePreviewScale * previewEased +
			m_spacingSettings.resourceModelScale * (1.0f - m_spacingSettings.resourcePreviewScale) * growthEased;
		resourceSrt.scale = Vector3(visibleScale, visibleScale, visibleScale);
		resourceSrt.rot = Vector3::Zero;
		Matrix4x4 resourceWorld = resourceSrt.GetMatrix();
		Renderer::SetWorldMatrix(&resourceWorld);
		if (resourceReady && (m_hoverResource || m_resourceSelectedTimer > 0.0f))
		{
			constexpr float selectedDuration = 0.45f;
			const float progress = 1.0f - m_resourceSelectedTimer / selectedDuration;
			const float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
			const float width = m_resourceSelectedTimer > 0.0f ?
				1.5f + (0.8f - 1.5f) * eased : 0.8f;
			Renderer::SetOutline(width, 1.0f, 0.0f, 0.0f, 1.0f);
			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);
			ShaderManager::Get<CShader>("OutlineShader")->SetGPU();
			MeshManager::getRenderer<CStaticMeshRenderer>("nexus.obj")->Draw();
		}
		Renderer::SetDepthEnable(true);
		Renderer::SetCullMode(D3D11_CULL_BACK);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		MeshManager::getRenderer<CStaticMeshRenderer>("nexus.obj")->Draw();
	}
	if (m_spacingSettings.showQTelegraph)
	{
		if (m_playerPoke.aiming || m_playerPoke.windingUp)
			DrawPlayerQAimTelegraph();
	}
	/** @brief （概要）敵のQため中に、発射方向を薄い炎色で予告する。 */
	if (m_enemyPoke.windingUp)
	{
		const float progress = m_enemyPoke.windupDuration > 0.0f
			? std::clamp(1.0f - m_enemyPoke.windupTimer / m_enemyPoke.windupDuration, 0.0f, 1.0f)
			: 1.0f;
		Vector3 warningStart = m_enemyPoke.start;
		warningStart.y = m_floorCollision.GetGroundHeight(warningStart.x, warningStart.z) + 8.0f;
		Renderer::SetBlendState(BS_ALPHABLEND);
		SetLineWidth(1.5f + progress * 1.5f);
		LineDrawerDraw(m_spacingSettings.qRange, warningStart, m_enemyPoke.direction,
			Color(1.0f, 0.34f, 0.08f, 0.14f + progress * 0.22f));
		SetLineWidth(3.0f);
	}
	if (m_spacingSettings.showQProjectile)
	{
		auto* qArrowRenderer = MeshManager::getRenderer<CStaticMeshRenderer>("Arrrow.obj");
		/** @brief （概要）周囲を回りながらQの矢へ集まる小さな魔力を描く。 */
		const auto drawConvergingEnergy = [this](const PokeState& charge, bool fromPlayer)
		{
			if (!charge.windingUp) return;
			const float progress = charge.windupDuration > 0.0f
				? std::clamp(1.0f - charge.windupTimer / charge.windupDuration, 0.0f, 1.0f)
				: 1.0f;
			const float time = static_cast<float>(m_combatTime);
			const Color energyColor = fromPlayer
				? Color(0.38f, 0.82f, 1.0f, 1.0f)
				: Color(1.0f, 0.28f, 0.06f, 1.0f);
			Renderer::SetBlendState(BS_ADDITIVE);
			Renderer::SetDepthEnable(true);
			for (int i = 0; i < 10; ++i)
			{
				const float seed = static_cast<float>(i) * 2.39996f;
				const float travel = std::fmod(time * (1.1f + progress * 0.7f) +
					static_cast<float>(i) * 0.137f, 1.0f);
				const float angle = seed + travel * 2.8f + time * 0.18f;
				const float remaining = 1.0f - travel;
				const float radius = 48.0f * remaining + 2.0f;
				const float lift = std::sin(seed + travel * 5.0f + time * 0.7f) * 17.0f * remaining;

				SRT mote{};
				mote.pos = charge.start + Vector3(std::cos(angle) * radius, lift, std::sin(angle) * radius);
				const float size = 1.0f + 1.5f * travel + 0.35f * progress;
				mote.scale = Vector3(size, size, size);
				const float alpha = (0.18f + 0.42f * progress) * remaining;
				SphereDrawerDraw(mote, Color(energyColor.x, energyColor.y, energyColor.z, alpha));
			}
			Renderer::SetBlendState(BS_ALPHABLEND);
		};
		/** @brief （概要）集まった魔力の量に合わせて、矢と周囲の光を少しずつ大きくする。 */
		const auto drawChargingArrow = [this, qArrowRenderer](const PokeState& charge, bool fromPlayer)
		{
			if (!charge.windingUp) return;
			const float progress = charge.windupDuration > 0.0f
				? std::clamp(1.0f - charge.windupTimer / charge.windupDuration, 0.0f, 1.0f)
				: 1.0f;
			// ため始めはほぼ見えない大きさにし、魔力が集まるほど通常サイズへ近づける。
			const float gatheredPower = progress * progress;
			const float chargeScale = 0.025f + 0.775f * gatheredPower;
			SRT arrowSrt{};
			arrowSrt.pos = charge.start;
			arrowSrt.rot = Vector3(0.0f,
				std::atan2(-charge.direction.x, -charge.direction.z) - PI * 0.5f, 0.0f);
			const float scale = 3.0f * m_spacingSettings.qArrowModelScale * chargeScale;
			arrowSrt.scale = Vector3(scale, scale, scale);
			Renderer::SetBlendState(BS_ALPHABLEND);
			Matrix4x4 arrowWorld = arrowSrt.GetMatrix();
			Renderer::SetWorldMatrix(&arrowWorld);
			m_projectileTrailRenderer.SetQArrowTint(fromPlayer);
			qArrowRenderer->Draw();

			Renderer::SetBlendState(BS_ADDITIVE);
			const float glowScales[] = { 1.2f + 0.45f * gatheredPower, 1.6f + 0.65f * gatheredPower };
			const float glowOpacities[] = { 0.02f + 0.14f * gatheredPower, 0.01f + 0.07f * gatheredPower };
			for (int layer = 0; layer < 2; ++layer)
			{
				SRT glowSrt = arrowSrt;
				glowSrt.scale.x *= glowScales[layer];
				glowSrt.scale.y *= glowScales[layer];
				glowSrt.scale.z *= glowScales[layer];
				Matrix4x4 glowWorld = glowSrt.GetMatrix();
				Renderer::SetWorldMatrix(&glowWorld);
				m_projectileTrailRenderer.SetQArrowGlow(fromPlayer, glowOpacities[layer]);
				qArrowRenderer->Draw();
			}
		};
		drawConvergingEnergy(m_playerPoke, true);
		drawConvergingEnergy(m_enemyPoke, false);
		drawChargingArrow(m_playerPoke, true);
		drawChargingArrow(m_enemyPoke, false);
		for (const PokeShot& shot : m_pokeShots)
		{
			const float shotAge = static_cast<float>((std::max)(0.0, m_combatTime - shot.launchedAt));
			SRT arrowSrt{};
			arrowSrt.pos = shot.position;
			arrowSrt.rot = Vector3(0.0f,
				std::atan2(-shot.direction.x, -shot.direction.z) - PI * 0.5f, 0.0f);
			const float qArrowScale = 3.0f * m_spacingSettings.qArrowModelScale;
			arrowSrt.scale = Vector3(qArrowScale, qArrowScale, qArrowScale);
			Matrix4x4 world = arrowSrt.GetMatrix();
			Renderer::SetWorldMatrix(&world);
			Renderer::SetBlendState(BS_ALPHABLEND);
			m_projectileTrailRenderer.SetQArrowTint(shot.fromPlayer);
			qArrowRenderer->Draw();
			/** @brief （概要）矢の発射直後に、圧縮した魔力がほどける短い光の輪を描く。 */
			const float burstProgress = std::clamp(shotAge / 0.14f, 0.0f, 1.0f);
			const float burstFade = 1.0f - burstProgress;
			if (burstFade > 0.0f)
			{
				const Color burstColor = shot.fromPlayer
					? Color(0.38f, 0.82f, 1.0f, 1.0f)
					: Color(1.0f, 0.28f, 0.06f, 1.0f);
				const Vector3 launchPoint = shot.position - shot.direction * (shot.speed * shotAge);
				const float ringRadius = 2.0f + 14.0f * burstProgress;
				Renderer::SetBlendState(BS_ADDITIVE);
				for (int spark = 0; spark < 8; ++spark)
				{
					const float angle = static_cast<float>(spark) * (PI * 0.25f);
					SRT mote{};
					mote.pos = launchPoint + Vector3(std::cos(angle) * ringRadius,
						std::sin(angle * 2.0f) * ringRadius * 0.25f,
						std::sin(angle) * ringRadius);
					const float size = 1.4f * burstFade;
					mote.scale = Vector3(size, size, size);
					SphereDrawerDraw(mote, Color(burstColor.x, burstColor.y, burstColor.z,
						0.55f * burstFade));
				}
			}

			/** @brief （概要）Qの矢に氷色または炎色の二層の光を重ねて特別な攻撃と分かるようにする。 */
			Renderer::SetBlendState(BS_ADDITIVE);
			const float glowScales[] = { 1.65f, 2.25f };
			const float launchGlow = 1.0f + 0.8f * burstFade;
			const float glowOpacities[] = { 0.32f * launchGlow, 0.14f * launchGlow };
			for (int layer = 0; layer < 2; ++layer)
			{
				SRT glowSrt = arrowSrt;
				glowSrt.scale.x *= glowScales[layer];
				glowSrt.scale.y *= glowScales[layer];
				glowSrt.scale.z *= glowScales[layer];
				Matrix4x4 glowWorld = glowSrt.GetMatrix();
				Renderer::SetWorldMatrix(&glowWorld);
				m_projectileTrailRenderer.SetQArrowGlow(shot.fromPlayer, glowOpacities[layer]);
				qArrowRenderer->Draw();
			}
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	}
	/** @brief （概要）Qの実際の移動区間と判定半径を白いカプセルで表示する。 */
	if (m_spacingSettings.showQHitbox)
	{
		for (const PokeShot& shot : m_pokeShots)
		{
			Vector3 axis = shot.position - shot.previousPosition;
			const float axisLength = axis.Length() * m_spacingSettings.qHitboxDisplayLengthScale;
			if (axis.LengthSquared() < 1.0e-8f) axis = shot.direction;
			axis.Normalize();
			const Matrix4x4 correction =
				Matrix4x4::CreateRotationY(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayYawDegrees)) *
				Matrix4x4::CreateRotationX(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayPitchDegrees));
			axis = Vector3::Transform(axis, correction);
			const Vector3 center = (shot.previousPosition + shot.position) * 0.5f;
			const Vector3 halfAxis = axis * (axisLength * 0.5f);
			CapsuleDrawerDraw(center - halfAxis, center + halfAxis,
				shot.radius * m_spacingSettings.qHitboxDisplayRadiusScale,
				Color(1.0f, 1.0f, 1.0f, 0.85f));
		}
	}
	if (!m_spacingMatchEnded && (m_spacingSettings.showAutoAttackTelegraph || m_spacingSettings.showResourceAttackTelegraph))
	{
		if (m_player && m_player->IsAttackWindup() && m_player->GetAttackTarget() &&
			(m_player->GetAttackTarget() == &m_resource ?
				m_spacingSettings.showResourceAttackTelegraph : m_spacingSettings.showAutoAttackTelegraph))
		{
			Vector3 toTarget = m_player->GetAttackTarget()->getPos() - m_player->getPos();
			toTarget.y = 0.0f;
			LineDrawerDraw(toTarget.Length(), m_player->getPos() + Vector3(0.0f, 42.0f, 0.0f),
				toTarget, Color(1.0f, 0.8f, 0.2f, 0.9f));
		}
		for (const auto& candidate : m_enemies)
		{
			const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
			if (boss && boss->IsSpacingMatchWindup() &&
				(boss->IsSpacingResourceWindup() ?
					m_spacingSettings.showResourceAttackTelegraph : m_spacingSettings.showAutoAttackTelegraph))
			{
				Vector3 aim = boss->GetAttackTargetPosition() - boss->getPos();
				aim.y = 0.0f;
				LineDrawerDraw(aim.Length(), boss->getPos() + Vector3(0.0f, 42.0f, 0.0f),
					aim, Color(1.0f, 0.4f, 0.2f, 0.9f));
			}
		}
	}

	/** @brief （概要）調整用の矢を試合中の弾とは別に固定位置へ描く。
	 *  @details （詳細）設定値を見た目へ即時反映し、モデルと判定を動かさず確認できるようにする。
	 */
	if (m_spacingSettings.showAutoArrowPreview || m_spacingSettings.showQArrowPreview)
	{
		const float centerX = (m_mapMinX + m_mapMaxX) * 0.5f;
		const float previewZ = m_mapMaxZ - 55.0f;
		const Vector3 previewDirection(1.0f, 0.0f, 0.0f);
		const float previewGroundY = m_floorCollision.GetGroundHeight(centerX, previewZ);
		auto* previewArrowRenderer = MeshManager::getRenderer<CStaticMeshRenderer>("Arrrow.obj");

		/** @brief （概要）陣営色と光を反映し、静止状態の矢モデルを一つ描く。
		 *  @param position （引数）固定表示するワールド座標。
		 *  @param fromPlayer （引数）プレイヤー側の見た目ならtrue。
		 *  @param qArrow （引数）Q用の氷・炎色を使うならtrue。
		 */
		const auto drawPreviewArrow = [&](const Vector3& position, bool fromPlayer, bool qArrow)
		{
			SRT previewSrt{};
			previewSrt.pos = position;
			previewSrt.rot.y = std::atan2(-previewDirection.x, -previewDirection.z) - PI * 0.5f;
			const float modelScale = qArrow ? 3.0f * m_spacingSettings.qArrowModelScale
				: 3.0f * m_spacingSettings.autoArrowModelScale;
			previewSrt.scale = Vector3(modelScale, modelScale, modelScale);
			Matrix4x4 previewWorld = previewSrt.GetMatrix();
			Renderer::SetBlendState(BS_ALPHABLEND);
			Renderer::SetWorldMatrix(&previewWorld);
			if (qArrow) m_projectileTrailRenderer.SetQArrowTint(fromPlayer);
			else m_projectileTrailRenderer.SetArrowTint(fromPlayer);
			previewArrowRenderer->Draw();

			Renderer::SetBlendState(BS_ADDITIVE);
			const float outerScales[] = { 1.55f, 2.1f };
			for (int layer = 0; layer < 2; ++layer)
			{
				SRT glowSrt = previewSrt;
				const float glowScale = qArrow ? (layer == 0 ? 1.65f : 2.25f)
					: outerScales[layer] * m_spacingSettings.autoArrowGlowScale;
				glowSrt.scale *= glowScale;
				Matrix4x4 glowWorld = glowSrt.GetMatrix();
				Renderer::SetWorldMatrix(&glowWorld);
				const float opacity = qArrow ? (layer == 0 ? 0.32f : 0.14f) :
					(layer == 0 ? 0.24f : 0.10f) * m_spacingSettings.autoArrowGlowIntensity;
				if (qArrow) m_projectileTrailRenderer.SetQArrowGlow(fromPlayer, opacity);
				else m_projectileTrailRenderer.SetArrowGlow(fromPlayer, opacity);
				previewArrowRenderer->Draw();
			}
		};

		const float spacing = 46.0f;
		if (m_spacingSettings.showAutoArrowPreview)
		{
			const Vector3 playerPosition(centerX - spacing * 1.5f, previewGroundY + 75.0f, previewZ);
			const Vector3 enemyPosition(centerX - spacing * 0.5f, previewGroundY + 75.0f, previewZ);
			drawPreviewArrow(playerPosition, true, false);
			drawPreviewArrow(enemyPosition, false, false);

			if (m_spacingSettings.showAutoProjectileHitbox)
			{
				const float previewTravel = m_spacingSettings.autoProjectileSpeed / 60.0f;
				for (const Vector3& start : { playerPosition, enemyPosition })
					CapsuleDrawerDraw(start, start + previewDirection * previewTravel,
						m_spacingSettings.autoProjectileHitRadius, Color(1.0f, 1.0f, 1.0f, 0.85f));
			}
		}

		if (m_spacingSettings.showQArrowPreview)
		{
			const Vector3 playerPosition(centerX + spacing * 0.5f, previewGroundY + 75.0f, previewZ);
			const Vector3 enemyPosition(centerX + spacing * 1.5f, previewGroundY + 75.0f, previewZ);
			drawPreviewArrow(playerPosition, true, true);
			drawPreviewArrow(enemyPosition, false, true);

			if (m_spacingSettings.showQHitbox)
			{
				const Matrix4x4 correction =
					Matrix4x4::CreateRotationY(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayYawDegrees)) *
					Matrix4x4::CreateRotationX(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayPitchDegrees));
				const Vector3 axis = Vector3::Transform(previewDirection, correction);
				const float previewTravel = m_spacingSettings.qProjectileSpeed / 60.0f *
					m_spacingSettings.qHitboxDisplayLengthScale;
				const Vector3 halfAxis = axis * (previewTravel * 0.5f);
				const float radius = m_spacingSettings.qWidth * m_spacingSettings.qHitboxDisplayRadiusScale;
				for (const Vector3& center : { playerPosition, enemyPosition })
					CapsuleDrawerDraw(center - halfAxis, center + halfAxis, radius,
						Color(1.0f, 1.0f, 1.0f, 0.85f));
			}
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	}
}

/** @brief （概要）既存の開花進捗を3Dの白画像パーティクルへ渡す。時間・取得・保存値は変更しない。
 * @details （詳細）Qと同じ描画器の深度テスト・深度書込なし・加算合成を共用し、ImGuiの前面描画から分離する。 */
void BattleScene::DrawFlowerBloomLight()
{
    if(!m_matchStarted || m_spacingMatchEnded || !m_garden.Enabled())return;
    std::vector<ProjectileTrailRenderer::SoftParticle> particles;
    particles.reserve(32); // @brief （概要）2株の光を一括描画する初期容量。永続的な粒や別の時計は増やさない。
    const auto bloom=m_spacingSettings.flowerBloom.Validated();
    if(bloom.enabled && m_garden.Enabled())for(auto& flower:m_garden.Flowers())
    {
        const auto& growth=flower.growth;
        if(!growth.enabled)continue;
        const Vector3 center=flower.getPos();
        const auto glow=[&](const Vector3& p,float radius,float alpha)
        {
            const float opacity=std::clamp(alpha*bloom.strength,0.f,1.f);
            if(opacity<=0)return;
            // @details （詳細）既存の半径・動き・濃さ設定を維持し、Qと同じ二層の白画像へ金緑色を乗せる。
            /** @details （詳細）株の表面へ埋まらないよう描画中心だけ4ワールド単位上げる。軌道・開花高さの設定・取得判定は維持する。 */
            particles.push_back({p+Vector3(0,4,0),radius*bloom.scale,Color(.47f,1.f,.54f,.35f*opacity),Color(.9f,1.f,.64f,.8f*opacity)});
        };
        if(!growth.Ready())
        {
            const float opening=growth.OpenFraction(),elapsed=growth.waitDuration-growth.remaining;
            /** @details （詳細）3つの小さな光をつぼみの継ぎ目付近へ置く。半径6・高さ6はワールド単位、2は待機光の角速度（rad/秒）。 */
            for(int i=0;i<3;++i)
            {
                const float a=i*2*PI/3.f;
                glow(center+Vector3(std::cos(a)*6,6,std::sin(a)*6),3,bloom.bud*(.7f+.3f*std::sin(elapsed*2)));
            }
            if(opening>0)
            {
                /** @details （詳細）下降は開花アニメーションの進捗に同期する。短い成長間隔でも、その時間内に中心へ届く。 */
                const Vector3 orb=center+Vector3(0,(1-opening)*bloom.height*bloom.scale,0);
                const float fade=(std::min)(1.f,opening*5);
                glow(orb,6,bloom.preview*fade);
                for(int i=0;i<5;++i)
                {
                    const float a=i*2*PI/5.f+opening*2,r=15.f*(1-opening)*bloom.scale;
                    glow(orb+Vector3(std::cos(a)*r,5*(1-opening),std::sin(a)*r),2,bloom.preview*fade*.7f);
                }
            }
        }
        else
        {
            const float age=growth.readyAge,t=std::clamp(age/bloom.burstSeconds,0.f,1.f);
            glow(center,8+18*t,bloom.bloom*(1-t));
            const float pulse=.65f+.35f*std::sin(age*2*PI/bloom.pulseSeconds);
            glow(center,5,bloom.ready*pulse);
            /** @details （詳細）開花直後の8粒が最大半径20へ広がり、以降は3粒が高さ18まで上昇する（ワールド単位）。取得判定は持たない。 */
            if(t<1)for(int i=0;i<8;++i)
            {
                const float a=i*2*PI/8;
                glow(center+Vector3(std::cos(a)*20*t*bloom.scale,14*t,std::sin(a)*20*t*bloom.scale),2,bloom.pollen*(1-t));
            }
            for(int i=0;i<3;++i)
            {
                const float f=std::fmod(age/bloom.pulseSeconds+i/3.f,1.f),a=i*2*PI/3;
                glow(center+Vector3(std::cos(a)*8,18*f,std::sin(a)*8),1.6f,bloom.pollen*std::sin(PI*f)*.5f);
            }
        }
    }
    m_projectileTrailRenderer.DrawSoftParticles(m_camera,particles);
}
