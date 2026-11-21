/** @file
 * @brief （概要）命中・資源取得・Q空振りの一時的な反応。
 * @details （詳細）状態はBattleSceneが所有し、呼び出し位置・描画順・時間進行を維持する。
 */
#include "../../scene/BattleScene.h"
#include "../battle/BattleUiText.h"
#include "../../system/imgui/imgui.h"
#include "../../system/scene/SceneManager.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
using BattleUiDetail::UiUtf8;
#include "../../system/math/Utility.h"

/** @brief （概要）描画回数やFPSに依存せず、一時的な戦闘反応を進める。
 * @param seconds （引数）前回更新から経過した秒数。 */
void BattleScene::UpdateCombatFeedback(float seconds)
{
	if (!std::isfinite(seconds) || seconds<=0) return;
	for (auto& sprite:m_feedbackSprites) sprite.age+=seconds;
	m_feedbackSprites.erase(std::remove_if(m_feedbackSprites.begin(),m_feedbackSprites.end(),
		[](const FeedbackSprite& s){return s.age>=s.lifetime;}),m_feedbackSprites.end());
	for (auto& timer:m_hitFeedback) timer=(std::max)(0.0f,timer-seconds);
	for (auto& side:m_resourceFeedback) for (auto& timer:side) timer=(std::max)(0.0f,timer-seconds);
	m_qUnavailableFeedback=(std::max)(0.0f,m_qUnavailableFeedback-seconds);
	m_qMissFeedback=(std::max)(0.0f,m_qMissFeedback-seconds);
}

/** @brief （概要）命中結果に対応した少数の画像演出を登録する。
 * @param kind （引数）0は通常命中、1はQ命中、2は資源片、3は空振りの消散。
 * @param position （引数）開始するワールド座標。
 * @param direction （引数）弾の方向。
 * @param fromPlayer （引数）攻撃者・取得者がプレイヤーか。 */
void BattleScene::AddCombatFeedback(int kind,const Vector3& position,const Vector3& direction,bool fromPlayer)
{
	const int count=kind==2 ? 5 : 1;
	for (int i=0;i<count;++i)
	{
		/** @details （詳細）連続命中でも演出が際限なく増えないよう、古い表示から上限96枚へ収める。 */
		if (m_feedbackSprites.size()>=96) m_feedbackSprites.erase(m_feedbackSprites.begin());
		FeedbackSprite sprite;
		sprite.kind=kind; sprite.position=position; sprite.direction=direction; sprite.fromPlayer=fromPlayer;
		sprite.lifetime=kind==2 ? 0.44f+i*0.035f : (kind==3 ? 0.3f : 0.24f);
		sprite.variant=i;
		m_feedbackSprites.push_back(sprite);
	}
}

/** @brief （概要）命中光、取得者へ向かう紫の欠片、Qの消散を現在のカメラで投影する。
 * @details （詳細）頭上UIより先に描き、カメラ移動中もワールド位置へ追従する。判定や移動は変更しない。 */
void BattleScene::DrawCombatFeedback()
{
	if (!m_player || !m_matchStarted) return;
	auto* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<=0 || viewport->Size.y<=0) return;
	const Matrix4x4 view=m_camera.GetViewMatrix(),vp=view*m_camera.GetProjMatrix();
	const Matrix4x4 billboard=utility::CaliculateBillBoardMtx(view);
	const Vector3 right(billboard._11,billboard._12,billboard._13);
	/** @brief （概要）カメラの背面・描画範囲外の奥行きを除いてワールド座標を画面へ写す。
	 * @param p （引数）ワールド座標。
	 * @param out （引数）変換した画面座標の出力先。
	 * @return （戻り値）有効な投影ならtrue。 */
	const auto project=[&](const Vector3& p,ImVec2& out)
	{
		const Vector4 clip=Vector4::Transform(Vector4(p.x,p.y,p.z,1),vp);
		if (clip.w<=0.0001f || clip.z<0 || clip.z>clip.w) return false;
		out=ImVec2(viewport->Pos.x+(clip.x/clip.w+1)*viewport->Size.x*.5f,
			viewport->Pos.y+(1-clip.y/clip.w)*viewport->Size.y*.5f);
		return std::isfinite(out.x) && std::isfinite(out.y);
	};
	const BossEnemy* boss=nullptr;
	for (const auto& e:m_enemies) if ((boss=dynamic_cast<const BossEnemy*>(e.get()))) break;
	auto* draw=ImGui::GetForegroundDrawList(viewport);
	draw->PushClipRect(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),true);
	/** @brief （概要）画像の縦横比を保った矩形を中心回転させて描く。
	 * @param texture （引数）透過付きの画像。
	 * @param center （引数）画面上の中心。
	 * @param width （引数）画面上の横幅。
	 * @param aspect （引数）高さを横幅で割った比。
	 * @param angle （引数）画面内の回転角度。
	 * @param alpha （引数）表示の不透明度。 */
	const auto quad=[&](CTexture& texture,ImVec2 center,float width,float aspect,float angle,float alpha)
	{
		if (!texture.GetShaderResourceView()) return;
		const float c=std::cos(angle),s=std::sin(angle),h=width*aspect;
		const auto point=[&](float x,float y){return ImVec2(center.x+x*c-y*s,center.y+x*s+y*c);};
		draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture.GetShaderResourceView()),
			point(-width*.5f,-h*.5f),point(width*.5f,-h*.5f),point(width*.5f,h*.5f),point(-width*.5f,h*.5f),
			ImVec2(0,0),ImVec2(1,0),ImVec2(1,1),ImVec2(0,1),IM_COL32(255,255,255,static_cast<int>(255*std::clamp(alpha,0.0f,1.0f))));
	};
	for (const auto& sprite:m_feedbackSprites)
	{
		const float t=std::clamp(sprite.age/sprite.lifetime,0.0f,1.0f);
		Vector3 position=sprite.position;
		if (sprite.kind==2)
		{
			if (!sprite.fromPlayer && !boss) continue;
			const Vector3 target=(sprite.fromPlayer ? m_player->getPos() : boss->getPos())+Vector3(0,22,0);
			const float f=std::clamp((t-.16f)/.84f,0.0f,1.0f),ease=f*f*(3-2*f);
			const float angle=sprite.variant*(2*PI/5);
			const Vector3 burst(std::cos(angle)*11,6+sprite.variant*1.5f,std::sin(angle)*11);
			position=Vector3::Lerp(sprite.position+burst*(std::min)(1.f,t/.16f),target,ease);
			position.y+=std::sin(PI*f)*8;
		}
		ImVec2 center,edge,direction;
		if (!project(position,center)) continue;
		const float worldWidth=sprite.kind==2 ? 28.f : (sprite.kind==0 ? 65.f : 90.f);
		if (!project(position+right*worldWidth,edge)) continue;
		float width=std::abs(edge.x-center.x);
		width=(std::min)(width,260.f*viewport->Size.y/720.f);
		if (width<1) continue;
		float angle=0;
		if (project(position+sprite.direction*20, direction))
			angle=std::atan2(direction.y-center.y,direction.x-center.x);
		if (sprite.kind==2)
			quad(m_combatFeedbackTextures[2],center,width*(1-.25f*t),1,(sprite.variant-2)*.3f+t*.6f,(std::min)(1.f,(1-t)*5));
		else if (sprite.kind==3)
		{
			/** @details （詳細）空振りは衝撃光を出さず、既存のQの流光を細い3本へほどいて消す。 */
			for (int i=-1;i<=1;++i)
			{
				const float spread=i*width*.12f*t;
				quad(m_qAimFlowTexture,ImVec2(center.x-std::sin(angle)*spread,center.y+std::cos(angle)*spread),
					width*(1-.55f*t),.07f,angle,.42f*(1-t));
			}
		}
		else
		{
			const float alpha=(1-t)*(1-t);
			quad(m_combatFeedbackTextures[sprite.kind],center,width*(.75f+.35f*t),sprite.kind==1 ? 962.f/1635 : 1,angle,alpha);
			if (sprite.kind==1)
				draw->AddText(ImGui::GetFont(),14.f*viewport->Size.y/720.f,ImVec2(center.x+8,center.y-18-10*t),
					IM_COL32(164,224,255,static_cast<int>(230*alpha)),"Q");
		}
	}
	/** @details （詳細）頭上Qを非表示にした設定でも準備中・空振りを区別できるよう、自分の上に短く補足する。 */
	if (!m_spacingSettings.overhead[0][2].visible && (m_qUnavailableFeedback>0 || m_qMissFeedback>0))
	{
		ImVec2 p;
		if (project(m_player->getPos()+Vector3(0,38,0),p))
		{
			const bool waiting=m_qUnavailableFeedback>0;
			const char* text=waiting ? UiUtf8(u8"Q 準備中") : UiUtf8(u8"Q 空振り");
			const float alpha=(waiting ? m_qUnavailableFeedback : m_qMissFeedback)/.65f;
			const float size=14.f*viewport->Size.y/720.f;
			const auto extent=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0,text);
			draw->AddText(ImGui::GetFont(),size,ImVec2(p.x-extent.x*.5f,p.y),
				waiting ? IM_COL32(255,222,145,static_cast<int>(255*alpha)) : IM_COL32(144,205,235,static_cast<int>(220*alpha)),text);
		}
	}
	draw->PopClipRect();
}
