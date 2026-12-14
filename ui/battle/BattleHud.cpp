/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../../gameplay/session/GameSession.h"
/** @file
 * @brief （概要）頭上表示・攻撃対象・操作ガイドと画面端警告。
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
#include "../../system/math/Utility.h"

/** @brief （概要）HPバーの真上に資源5個と通常攻撃・Qの待ち時間を一列で表示する。
 * @details （詳細）HPバーと同じビルボード平面を投影し、カメラの移動・ズームに合わせて位置と大きさを求める。
 * 通常攻撃は開始時に確定した周期、Qは使用開始時の待ち時間を基準に円を進める。 */
void BattleScene::DrawOverheadStatus()
{
	/** @details （詳細）対戦開始前もカウントダウン中は両者の資源と待ち時間を表示する。
	 * 暗転や開始案内の段階では隠し、戦闘の更新開始タイミングは変えない。 */
	const bool countdown=!m_matchStarted && m_campaignIntroPhase==CampaignIntroPhase::Countdown &&
		(GameSession::Campaign().directBattle || GameSession::Campaign().encounterPending);
	if ((!m_matchStarted && !countdown) || !m_player) return;
	const ImGuiViewport* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<=0 || viewport->Size.y<=0) return;
	for (const auto& texture:m_overheadStatusTextures) if (!texture.GetShaderResourceView()) return;
	const Matrix4x4 view=m_camera.GetViewMatrix();
	const Matrix4x4 vp=view*m_camera.GetProjMatrix();
	const Matrix4x4 billboard=utility::CaliculateBillBoardMtx(view);
	const Vector3 right(billboard._11,billboard._12,billboard._13);
	const Vector3 up(billboard._21,billboard._22,billboard._23);
	const auto project=[&](const Vector3& p,ImVec2& result)
	{
		const Vector4 clip=Vector4::Transform(Vector4(p.x,p.y,p.z,1),vp);
		if (clip.w<=0.0001f || clip.z<0 || clip.z>clip.w) return false;
		result=ImVec2(viewport->Pos.x+(clip.x/clip.w+1)*viewport->Size.x*0.5f,
			viewport->Pos.y+(1-clip.y/clip.w)*viewport->Size.y*0.5f);
		return std::isfinite(result.x) && std::isfinite(result.y);
	};
	ImDrawList* draw=ImGui::GetForegroundDrawList();
	draw->PushClipRect(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),true);
	const auto drawStatus=[&](const HPBar* bar,int resources,float autoRemaining,float autoCycle,const PokeState& q,bool playerSide)
	{
		if (!bar) return;
		const Vector3 center=bar->GetPosition();
		ImVec2 left,rightEdge,top;
		if (!project(center-right*(bar->GetWidth()*0.5f),left) ||
			!project(center+right*(bar->GetWidth()*0.5f),rightEdge) ||
			!project(center+up*(bar->GetHeight()*0.5f),top)) return;
		const float barWidth=std::abs(rightEdge.x-left.x);
		if (barWidth<1) return;
		/** @details （詳細）HPバーへ被弾用の縁は重ねず、資源取得の強調に使う陣営だけを識別する。 */
		const int side=playerSide ? 0 : 1;
		const float rowWidth=barWidth*1.12f;
		const float iconSize=rowWidth*0.19f, gemSize=rowWidth*0.083f;
		const float middle=(left.x+rightEdge.x)*0.5f;
		const auto& layout=m_spacingSettings.overheadLayout[playerSide ? 0 : 1];
		const float rowY=top.y-iconSize-2.0f+layout.offset.y;
		const float x0=middle-rowWidth*0.5f+layout.offset.x;
		const auto& parts=m_spacingSettings.overhead[playerSide ? 0 : 1];
		const bool hasContents=parts[0].visible || parts[1].visible || parts[2].visible;
		/** @details （詳細）基準はHPバーの真上。全体補正をすべてのパーツへ共通に加える。 */
		if (layout.showOrigin)
		{
			const ImVec2 p(middle+layout.offset.x,top.y-2+layout.offset.y);
			draw->AddLine(ImVec2(p.x-7,p.y),ImVec2(p.x+7,p.y),IM_COL32(255,240,100,255),2);
			draw->AddLine(ImVec2(p.x,p.y-7),ImVec2(p.x,p.y+7),IM_COL32(255,240,100,255),2);
		}
		if (!hasContents && !parts[3].visible) return;
		/** @details （詳細）画像内の透明余白をUVで除き、枠・宝石・アイコンの配置を見た目に合わせる。 */
		const auto image=[&](int index,ImVec2 a,ImVec2 b,ImVec2 uv0,ImVec2 uv1,ImU32 color)
		{
			draw->AddImage(reinterpret_cast<ImTextureID>(m_overheadStatusTextures[index].GetShaderResourceView()),a,b,uv0,uv1,color);
			if (layout.showBounds) draw->AddRect(a,b,index==0 ? IM_COL32(255,210,80,255) : IM_COL32(90,230,255,255),0.0f,ImDrawFlags_None,1.0f);
		};
		if (parts[3].visible)
		{
			/** @details （詳細）背景の基準寸法は固定する。内容の移動や非表示で背景は変化しない。 */
			const auto& frame=parts[3];
			const ImVec2 low(x0,rowY),high(x0+rowWidth,rowY+iconSize);
			const ImVec2 center((low.x+high.x)*0.5f+frame.offset.x,(low.y+high.y)*0.5f+frame.offset.y);
			/** @details （詳細）中心位置を保ち、全体倍率に横幅・縦幅の個別倍率を掛ける。 */
			const ImVec2 half((high.x-low.x)*0.5f*frame.scale*frame.frameSize.x,(high.y-low.y)*0.5f*frame.scale*frame.frameSize.y);
			image(0,ImVec2(center.x-half.x,center.y-half.y),ImVec2(center.x+half.x,center.y+half.y),
				ImVec2(195.0f/2172,237.0f/724),ImVec2(1974.0f/2172,483.0f/724),IM_COL32_WHITE);
		}
		for (int i=0;parts[0].visible && i<5;++i)
		{
			const float baseSize=gemSize*parts[0].scale;
			const float flash=std::clamp(m_resourceFeedback[side][i]/0.75f,0.0f,1.0f);
			const float size=baseSize*(1.0f+0.35f*flash);
			const float x=x0+rowWidth*(0.09f+i*0.078f*parts[0].scale)+parts[0].offset.x;
			const float y=rowY+(iconSize-baseSize)*0.5f+parts[0].offset.y;
			const ImVec2 center(x+baseSize*.5f,y+baseSize*.5f);
			if (flash>0) draw->AddCircleFilled(center,size*.75f,IM_COL32(171,73,255,static_cast<int>(65*flash)),20);
			image(1,ImVec2(center.x-size*.5f,center.y-size*.5f),ImVec2(center.x+size*.5f,center.y+size*.5f),
				ImVec2(618.0f/1536,357.0f/1024),ImVec2(918.0f/1536,660.0f/1024),
				i<resources ? IM_COL32_WHITE : IM_COL32(75,68,80,220));
			if (flash>0) draw->AddQuad(ImVec2(center.x,center.y-size*.58f),ImVec2(center.x+size*.58f,center.y),
				ImVec2(center.x,center.y+size*.58f),ImVec2(center.x-size*.58f,center.y),IM_COL32(255,222,141,static_cast<int>(240*flash)),1.5f);
		}
		const ImU32 activeColor=playerSide ? IM_COL32(89,221,246,255) : IM_COL32(255,125,86,255);
		const auto drawCooldown=[&](int index,float x,float remaining,float duration,bool locked,bool showNumber)
		{
			const auto& item=parts[index-1];
			if (!item.visible) return;
			const float size=iconSize*item.scale;
			x+=item.offset.x;
			const float y=rowY+(iconSize-size)*0.5f+item.offset.y;
			const ImVec2 a(x,y),b(x+size,y+size),c(x+size*0.5f,y+size*0.5f);
			const bool waiting=remaining>0.001f || locked;
			const bool fastAttack=playerSide && index==2 && !m_practice.Active() && m_player->SuccessBonus().AttackReady();
			image(index,a,b,index==2 ? ImVec2(405.0f/1536,150.0f/1024) : ImVec2(153.0f/1262,132.0f/1246),
				index==2 ? ImVec2(1116.0f/1536,864.0f/1024) : ImVec2(1077.0f/1262,1062.0f/1246),
				fastAttack ? IM_COL32(255,220,125,255) : (waiting ? IM_COL32(150,150,150,255) : IM_COL32_WHITE));
			const float r=size*0.48f,thickness=(std::max)(1.0f,size*0.085f);
			/** @details （詳細）未消費の高速反撃は通常攻撃アイコンだけを金色にし、Qの準備表示とは混同させない。 */
			if(fastAttack)draw->AddCircle(c,r+3,IM_COL32(255,218,125,210),32,2.f);
			/** @details （詳細）準備中は金色、空振りは青い薄い輪で区別し、残り秒数の描画は保つ。 */
			if (playerSide && index==3 && (m_qUnavailableFeedback>0 || m_qMissFeedback>0))
			{
				const bool unavailable=m_qUnavailableFeedback>0;
				const float flash=std::clamp((unavailable ? m_qUnavailableFeedback : m_qMissFeedback)/0.65f,0.0f,1.0f);
				const ImU32 color=unavailable ? IM_COL32(255,219,139,static_cast<int>(255*flash)) : IM_COL32(128,198,236,static_cast<int>(205*flash));
				draw->AddCircle(c,r*(1.05f+0.3f*(1-flash)),color,32,2.0f);
				const char* notice=unavailable ? UiUtf8(u8"準備中") : UiUtf8(u8"空振り");
				const float fontSize=std::clamp(size*.36f,10.0f,16.0f);
				const auto extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,notice);
				/** @details （詳細）HPバー側へ文字を重ねないよう、Qアイコンの上へ通知を配置する。 */
				const ImVec2 noticePosition(c.x-extent.x*.5f,a.y-fontSize-4);
				draw->AddText(ImGui::GetFont(),fontSize,ImVec2(noticePosition.x+1,noticePosition.y+1),
					IM_COL32(5,12,14,static_cast<int>(210*flash)),notice);
				draw->AddText(ImGui::GetFont(),fontSize,noticePosition,color,notice);
			}
			/** @details （詳細）アイコン画像に文字を焼き込まず、Qで発動するスキルだと分かるようにする。 */
			if (index==3 && size>=12)
			{
				const float labelSize=(std::max)(8.0f,size*0.32f);
				draw->AddText(ImGui::GetFont(),labelSize,ImVec2(a.x+size*0.10f,a.y),IM_COL32(255,240,201,255),"Q");
			}
			draw->AddCircle(c,r,IM_COL32(26,30,28,230),32,thickness);
			const float progress=remaining>0 ? 1-std::clamp(remaining/(std::max)(0.001f,duration),0.0f,1.0f) : (locked ? 0.0f : 1.0f);
			if (progress>=0.999f) draw->AddCircle(c,r,activeColor,32,thickness);
			else if (progress>0) { draw->PathArcTo(c,r,-PI*0.5f,-PI*0.5f+2*PI*progress,32); draw->PathStroke(activeColor,0,thickness); }
			if (showNumber && remaining>0.05f && size>=12)
			{
				const std::string text=std::to_string(static_cast<int>(std::ceil(remaining)));
				const float fontSize=(std::max)(9.0f,size*0.49f);
				const ImVec2 extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,text.c_str());
				const ImVec2 p(c.x-extent.x*0.5f,c.y-extent.y*0.5f);
				draw->AddText(ImGui::GetFont(),fontSize,ImVec2(p.x+1,p.y+1),IM_COL32(0,0,0,255),text.c_str());
				draw->AddText(ImGui::GetFont(),fontSize,p,IM_COL32_WHITE,text.c_str());
			}
		};
		drawCooldown(2,x0+rowWidth*0.58f,autoRemaining,autoCycle,false,false);
		drawCooldown(3,x0+rowWidth*0.79f,q.cooldownTimer,q.cooldownDuration,q.aiming || q.windingUp || q.recoveryTimer>0,true);
	};
	if (!m_player->IsDead()) drawStatus(m_playerHPBar.get(),m_playerResources,m_player->GetSpacingAttackCooldown(),m_player->GetSpacingAttackCycle(),m_playerPoke,true);
	for (const auto& candidate:m_enemies)
	{
		auto* boss=dynamic_cast<BossEnemy*>(candidate.get());
		if (boss && !boss->IsDead()) drawStatus(boss->GetHPBar(),m_enemyResources,boss->GetSpacingAttackCooldown(),boss->GetSpacingAttackCycle(),m_enemyPoke,false);
	}
	draw->PopClipRect();
}

/** @brief （概要）両者が攻撃指定した対象の強調表示を描く。 */
void BattleScene::DrawAttackTargetMarkers()
{
	if (!m_matchStarted || m_spacingMatchEnded ||
		!m_player || m_player->IsDead()) return;
	if (!m_spacingSettings.showAttackTargetMarker && !m_spacingSettings.showEnemyAttackTargetMarker) return;
	constexpr ImU32 playerColor = IM_COL32(255, 211, 92, 235);
	constexpr ImU32 enemyColor = IM_COL32(255, 96, 132, 235);
	const auto drawResourceMarker = [&](ImU32 color, float extraPadding)
	{
		const auto& sphere = m_resource.GetWorldBoundingSphere();
		DrawAttackTargetMarker(sphere.center + Vector3(0.0f, m_spacingSettings.resourceModelOffsetY, 0.0f),
			Vector3(sphere.radius, sphere.radius, sphere.radius), color, extraPadding);
	};
	const DamageTarget* target = m_spacingSettings.showAttackTargetMarker
		? m_player->GetActiveAttackTargetForDisplay() : nullptr;
	// ホバーではなく攻撃命令に追従。確定済みの一射は発射まで元の対象を示す。
	// 表示側ではポインタを保持せず、現在のシーンに存在する対象だけを参照する。
	const enemy* targetEnemy = nullptr;
	if (target && target != &m_resource && !m_garden.Find(const_cast<DamageTarget*>(target)))
	{
		for (const auto& candidate : m_enemies)
			if (candidate.get() == target) { targetEnemy = candidate.get(); break; }
		if (!targetEnemy) target = nullptr;
	}
	if (target && target->IsDead()) target = nullptr;
	if (target == &m_resource)
	{
		drawResourceMarker(playerColor, 0.0f);
	}
    else if (target && m_garden.Find(const_cast<DamageTarget*>(target)))
    {
        const auto& sphere=target->GetWorldBoundingSphere();
        DrawAttackTargetMarker(sphere.center,Vector3(27,23,27),playerColor);
    }
	else if (target)
	{
		const auto& sphere = target->GetWorldBoundingSphere();
		const float radius = sphere.radius * m_spacingSettings.enemyHitRadiusScale;
		DrawAttackTargetMarker(sphere.center + Vector3(0.0f, m_spacingSettings.enemyHitOffsetY, 0.0f),
			Vector3(radius, radius + m_spacingSettings.enemyHitAxisLength * 0.5f, radius), playerColor);
	}

	if (!m_spacingSettings.showEnemyAttackTargetMarker) return;
	for (const auto& candidate : m_enemies)
	{
		const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
		if (!boss || boss->IsDead()) continue;
		// AIの意図名ではなく、発射処理と同じ優先順位・対象世代で表示する。
		switch (boss->GetSpacingAttackTargetForDisplay(m_resource.GetGeneration()))
		{
		case BossEnemy::SpacingAttackTarget::Player:
		{
			const auto& sphere = m_player->GetWorldBoundingSphere();
			const float radius = sphere.radius * m_spacingSettings.playerHitRadiusScale;
			DrawAttackTargetMarker(sphere.center + Vector3(0.0f, m_spacingSettings.playerHitOffsetY, 0.0f),
				Vector3(radius, radius + m_spacingSettings.playerHitAxisLength * 0.5f, radius), enemyColor);
			break;
		}
		case BossEnemy::SpacingAttackTarget::Resource:
			// 同じ資源を狙う時はAIの枠を外側に描き、片方の色が隠れるのを防ぐ。
			if (!m_resource.IsDead()) drawResourceMarker(enemyColor, target == &m_resource ? 8.0f : 0.0f);
			break;
		case BossEnemy::SpacingAttackTarget::None:
			break;
        case BossEnemy::SpacingAttackTarget::Flower:
            if(auto* flower=boss->GetHealingFlowerTarget();flower && !flower->IsDead())
                DrawAttackTargetMarker(flower->getPos(),Vector3(27,23,27),enemyColor,target==flower ? 8.f : 0.f);
            break;
		}
	}
}

/** @brief （概要）対象の三次元範囲を画面に投影して枠画像を描く。 */
void BattleScene::DrawAttackTargetMarker(const Vector3& center, const Vector3& extent, uint32_t color, float extraPadding)
{
	auto* texture = m_attackTargetMarker.GetShaderResourceView();
	if (!texture) return;
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	if (viewport->Size.x <= 0.0f || viewport->Size.y <= 0.0f) return;
	const Matrix4x4 viewProjection = m_camera.GetViewMatrix() * m_camera.GetProjMatrix();
	const auto project = [&](const Vector3& position, ImVec2& screen)
	{
		const Vector4 clip = Vector4::Transform(Vector4(position.x, position.y, position.z, 1.0f), viewProjection);
		if (clip.w <= 0.0001f || clip.z < 0.0f || clip.z > clip.w) return false;
		screen = ImVec2(viewport->Pos.x + (clip.x / clip.w + 1.0f) * viewport->Size.x * 0.5f,
			viewport->Pos.y + (1.0f - clip.y / clip.w) * viewport->Size.y * 0.5f);
		return true;
	};
	// カメラ移動・ズームに合わせて対象の範囲を投影する。小さく見える時も枠は読める大きさに保つ。
	ImVec2 screenCenter;
	if (!project(center, screenCenter)) return;
	float halfWidth = 0.0f, halfHeight = 0.0f;
	for (int corner = 0; corner < 8; ++corner)
	{
		ImVec2 point;
		if (!project(center + Vector3((corner & 1) ? extent.x : -extent.x,
			(corner & 2) ? extent.y : -extent.y, (corner & 4) ? extent.z : -extent.z), point)) return;
		halfWidth = (std::max)(halfWidth, std::abs(point.x - screenCenter.x));
		halfHeight = (std::max)(halfHeight, std::abs(point.y - screenCenter.y));
	}
	const float uiScale = std::clamp(viewport->Size.y / 900.0f, 0.6f, 2.0f);
	halfWidth = (std::max)(24.0f * uiScale, halfWidth + 6.0f * uiScale) + extraPadding * uiScale;
	halfHeight = (std::max)(24.0f * uiScale, halfHeight + 6.0f * uiScale) + extraPadding * uiScale;
	const ImVec2 topLeft(screenCenter.x - halfWidth, screenCenter.y - halfHeight);
	const ImVec2 bottomRight(screenCenter.x + halfWidth, screenCenter.y + halfHeight);
	ImDrawList* draw = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
	draw->PushClipRect(viewport->Pos,
		ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y), true);
	const ImTextureID image = reinterpret_cast<ImTextureID>(texture);
	const float shadow = 1.5f * uiScale;
	draw->AddImage(image, ImVec2(topLeft.x + shadow, topLeft.y + shadow),
		ImVec2(bottomRight.x + shadow, bottomRight.y + shadow), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(20, 12, 5, 200));
	draw->AddImage(image, topLeft, bottomRight, ImVec2(0, 0), ImVec2(1, 1), color);
	draw->PopClipRect();
}

/** @brief （概要）陣地警告と操作ガイドを既存の表示条件で描く。 */
void BattleScene::DrawMatchHUD()
{
	if (!m_player) return;
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	if (viewport->Size.x <= 0.0f || viewport->Size.y <= 0.0f) return;
	const float scale = (std::min)(1.25f,
		(std::min)(viewport->Size.x / 900.0f, viewport->Size.y / 600.0f)) * m_spacingSettings.hudScale;
	ImDrawList* draw = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
    /** @details （詳細）花はホバー・攻撃指定時だけ用途を案内し、既存メニューより後面へ描く。 */
    if(m_matchStarted && !m_spacingMatchEnded && m_garden.Enabled())
    {
        HealingFlower* hovered=m_garden.Pick(GetMouseRay());
        const Matrix4x4 vp=m_camera.GetViewMatrix()*m_camera.GetProjMatrix();
        for(auto& flower:m_garden.Flowers())
        {
            if(flower.IsDead() || (&flower!=hovered && m_player->GetAttackTarget()!=&flower))continue;
            const Vector3 point=flower.ground+Vector3(0,45,0);
            const Vector4 clip=Vector4::Transform(Vector4(point.x,point.y,point.z,1),vp);
            if(clip.w<=.0001f || clip.z<0 || clip.z>clip.w)continue;
            const ImVec2 position(viewport->Pos.x+(clip.x/clip.w+1)*viewport->Size.x*.5f,
                viewport->Pos.y+(1-clip.y/clip.w)*viewport->Size.y*.5f);
            const char* text=UiUtf8(u8"通常攻撃で回復 +50 HP");
            /** @details （詳細）16は文字サイズ、8・5は背景の左右・上下余白。画面pxに共通scaleを掛ける。 */
            const float size=16.f*scale;
            const ImVec2 extent=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0,text);
            const ImVec2 start(position.x-extent.x*.5f,position.y-extent.y);
            draw->AddRectFilled(ImVec2(start.x-8*scale,start.y-5*scale),
                ImVec2(start.x+extent.x+8*scale,start.y+extent.y+5*scale),IM_COL32(9,26,15,225),4*scale);
            draw->AddText(ImGui::GetFont(),size,start,IM_COL32(213,240,171,255),text);
        }
    }
	/** @brief （概要）敵陣の危険を、画面の四辺から内側へ薄くなる色で伝える。 */
	if (m_practice.TerritoryDamageEnabled(m_spacingSettings.territoryPenaltyEnabled) && m_playerTerritoryTimer > 0.0f)
	{
		const float remaining = std::clamp(1.0f - static_cast<float>(m_playerTerritoryTimer) /
			(std::max)(0.01f, m_spacingSettings.territoryGraceSeconds), 0.0f, 1.0f);
		const auto& c = m_spacingSettings.territoryEdgeColor;
		if (m_spacingSettings.showTerritoryEdgeWarning)
		{
			/** @details （詳細）侵入直後は薄くし、猶予が尽きる瞬間に設定濃度へ到達させる。 */
			const float dangerProgress = 1.0f - remaining;
			const int alpha = static_cast<int>(255.0f *
				std::clamp(m_spacingSettings.territoryEdgeOpacity, 0.0f, 1.0f) * dangerProgress);
			const ImU32 outer = IM_COL32(static_cast<int>(c[0] * 255), static_cast<int>(c[1] * 255),
				static_cast<int>(c[2] * 255), alpha);
			const ImU32 inner = IM_COL32(static_cast<int>(c[0] * 255), static_cast<int>(c[1] * 255),
				static_cast<int>(c[2] * 255), 0);
			const float left = viewport->Pos.x;
			const float top = viewport->Pos.y;
			const float right = left + viewport->Size.x;
			const float bottom = top + viewport->Size.y;
			const float width = (std::min)(140.0f * scale, (std::min)(viewport->Size.x, viewport->Size.y) * 0.22f);
			draw->AddRectFilledMultiColor(ImVec2(left, top), ImVec2(right, top + width), outer, outer, inner, inner);
			draw->AddRectFilledMultiColor(ImVec2(left, bottom - width), ImVec2(right, bottom), inner, inner, outer, outer);
			draw->AddRectFilledMultiColor(ImVec2(left, top), ImVec2(left + width, bottom), outer, inner, inner, outer);
			draw->AddRectFilledMultiColor(ImVec2(right - width, top), ImVec2(right, bottom), inner, outer, outer, inner);
		}
	}
	if (!m_spacingMatchEnded) DrawControlGuide();
}

/** @brief （概要）文字を画像に焼き込まず、操作方式と現在の入力状態に合わせてガイドを描画する。
 * @details （詳細）入力を受け取らない描画だけのUIとし、頭上のHP・クールダウン表示やゲーム操作を妨げない。 */
void BattleScene::DrawControlGuide()
{
	const bool easy=(ControlMode::Get()==ControlMode::Mode::Easy);
	const auto& layout=m_spacingSettings.controlGuides[easy ? 0 : 1];
	if (!layout.visible) return;
	auto* vp=ImGui::GetMainViewport();
	const float unit=(std::min)(vp->Size.x/1280.0f,vp->Size.y/720.0f)*layout.scale;
	if (unit<=0) return;
	const ImVec2 root(vp->Pos.x+vp->Size.x*0.5f+layout.offset.x*unit,
		vp->Pos.y+vp->Size.y-42*unit+layout.offset.y*unit);
	auto* draw=ImGui::GetBackgroundDrawList(vp);
	draw->PushClipRect(vp->Pos,ImVec2(vp->Pos.x+vp->Size.x,vp->Pos.y+vp->Size.y),true);
	/** @brief （概要）透過余白を除いた素材を、指定した矩形と色で描く。
	 * @param texture （引数）一度読み込んだ共有画像。
	 * @param center （引数）画像の画面上の中心。
	 * @param size （引数）表示寸法。
	 * @param uv0 （引数）切り出し領域の左上。
	 * @param uv1 （引数）切り出し領域の右下。
	 * @param color （引数）画像へ乗算する色と透明度。 */
	const auto image=[&](CTexture& texture,ImVec2 center,ImVec2 size,ImVec2 uv0,ImVec2 uv1,ImU32 color)
	{
		if (auto* srv=texture.GetShaderResourceView()) draw->AddImage(reinterpret_cast<ImTextureID>(srv),
			ImVec2(center.x-size.x*0.5f,center.y-size.y*0.5f),
			ImVec2(center.x+size.x*0.5f,center.y+size.y*0.5f),uv0,uv1,color);
	};
	if (layout.backgroundVisible) image(m_controlGuideTextures[2],
		ImVec2(root.x+layout.backgroundOffset.x*unit,root.y+layout.backgroundOffset.y*unit),
		ImVec2(1040*layout.backgroundSize.x*unit,76*layout.backgroundSize.y*unit),
		ImVec2(64.f/2172,264.f/724),ImVec2(2096.f/2172,456.f/724),IM_COL32(255,255,255,175));
	const char* labels[]={UiUtf8(u8"移動・対象を攻撃"),UiUtf8(u8"攻撃移動"),UiUtf8(u8"構える → 離して発射"),UiUtf8(u8"停止")};
	const float starts[]={-470,-195,30,365};
	for (int i=0;i<4;++i)
	{
		const auto& part=layout.parts[i];
		if (!part.visible) continue;
		const float size=unit*part.scale;
		const ImVec2 origin(root.x+(starts[i]+part.offset.x)*unit,root.y+part.offset.y*unit);
		/** @details （詳細）アイコンと説明文を共通の項目基準から独立して配置し、アイコンの拡縮で文字を押し出さない。 */
		const ImVec2 iconOrigin(origin.x+part.iconOffset.x*unit,origin.y+part.iconOffset.y*unit);
		const float iconSize=size*part.iconScale;
		const bool active=(i==1 && m_attackMoveArmed) || (i==2 && (m_playerPoke.aiming || m_playerPoke.windingUp));
		const ImU32 tint=active ? IM_COL32(255,238,165,255) : IM_COL32(240,229,202,235);
		float cursor=iconOrigin.x;
		/** @brief （概要）空白キーへキー名を中央配置する。
		 * @param name （引数）A・Q・Sのキー名。
		 * @param offset （引数）キー枠とキー名だけへ適用する位置補正。他パーツの基準は動かさない。 */
		const auto key=[&](const char* name,const Vector2& offset)
		{
			const ImVec2 center(cursor+16*iconSize+offset.x*unit,iconOrigin.y+offset.y*unit);
			image(m_controlGuideTextures[0],center,ImVec2(32*iconSize,32*iconSize),
				ImVec2(192.f/1254,192.f/1254),ImVec2(1064.f/1254,1072.f/1254),tint);
			const float fontSize=18*iconSize;
			const auto extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,name);
			draw->AddText(ImGui::GetFont(),fontSize,ImVec2(center.x-extent.x*.5f,center.y-extent.y*.5f),tint,name);
			cursor+=32*iconSize;
		};
		if (i==1 && !easy)
		{
			key("A",part.aKeyOffset);
			/** @details （詳細）＋の従来の中心を固定して拡縮し、A・マウス・説明文の位置や寸法は変えない。 */
			const float basePlusSize=16*iconSize;
			const float plusSize=basePlusSize*part.plusScale;
			const auto baseExtent=ImGui::GetFont()->CalcTextSizeA(basePlusSize,FLT_MAX,0,"+");
			const auto plusExtent=ImGui::GetFont()->CalcTextSizeA(plusSize,FLT_MAX,0,"+");
			draw->AddText(ImGui::GetFont(),plusSize,
				ImVec2(cursor+4*iconSize+(baseExtent.x-plusExtent.x)*0.5f+part.plusOffset.x*unit,
					iconOrigin.y-8*iconSize+(baseExtent.y-plusExtent.y)*0.5f+part.plusOffset.y*unit),tint,"+");
			cursor+=20*iconSize;
		}
		if (i<2)
		{
			const float x=i==0 ? 1136.f : 248.f;
			/** @details （詳細）通常操作の左クリックだけを個別補正し、A・＋・説明文の基準には反映しない。 */
			const Vector2 mouseOffset=(i==1 && !easy) ? part.leftMouseOffset : Vector2::Zero;
			image(m_controlGuideTextures[1],ImVec2(cursor+13*iconSize+mouseOffset.x*unit,iconOrigin.y+mouseOffset.y*unit),ImVec2(26*iconSize,40*iconSize),
				ImVec2(x/1774,136.f/887),ImVec2((x+392)/1774,744.f/887),tint);
		}
		else key(i==2 ? "Q" : "S",Vector2::Zero);
		const float fontSize=16*size*part.textScale;
		const auto extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,labels[i]);
		const float nominalIconWidth=(i==1 && !easy) ? 78.f : (i<2 ? 26.f : 32.f);
		draw->AddText(ImGui::GetFont(),fontSize,
			ImVec2(origin.x+(nominalIconWidth+10)*size+part.textOffset.x*unit,
				origin.y+part.textOffset.y*unit-extent.y*.5f),tint,labels[i]);
	}
	draw->PopClipRect();
}
