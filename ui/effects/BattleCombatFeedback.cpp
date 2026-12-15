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
    BossEnemy* healingBoss=nullptr;
    for(const auto& enemy:m_enemies)if((healingBoss=dynamic_cast<BossEnemy*>(enemy.get())))break;
    for(auto& effect:m_healingFeedback)
    {
        const float before=effect.age;effect.age+=seconds;
        /** @details （詳細）0.5秒は光の到着時刻。数値だけを遅らせ、HPの回復は命中時に既に確定済み。 */
        if(before<.5f && effect.age>=.5f && effect.healed>0 &&
            (effect.fromPlayer ? m_player && !m_player->IsDead() : healingBoss && !healingBoss->IsDead()))
        {
            auto number=std::make_unique<DamageNumber>();
            number->StartHealing(effect.healed,(effect.fromPlayer ? m_player->getPos() : healingBoss->getPos())+Vector3(0,32,0),m_camera);
            m_damageNumbers.push_back(std::move(number));
        }
    }
    m_healingFeedback.erase(std::remove_if(m_healingFeedback.begin(),m_healingFeedback.end(),
        [](const HealingFeedback& effect){return effect.age>=.76f;}),m_healingFeedback.end());
	m_guardSoundGate.Advance(seconds);
	const auto guardSettings=m_spacingSettings.spacingBonus.Validated();
	for (auto& sprite:m_feedbackSprites) {
		sprite.age+=seconds;
		/** @details （詳細）膜と火花の寿命は別々。編集中の時間変更を反映し、非表示の部品のために記録を残さない。 */
		if(sprite.kind>=4)sprite.lifetime=guardSettings.guardAppearance[sprite.kind==5 ? 1 : 0].Lifetime(guardSettings.guardMembraneEnabled,guardSettings.guardSparksEnabled);
	}
	m_feedbackSprites.erase(std::remove_if(m_feedbackSprites.begin(),m_feedbackSprites.end(),
		[](const FeedbackSprite& s){return s.age>=s.lifetime;}),m_feedbackSprites.end());
	for (auto& timer:m_hitFeedback) timer=(std::max)(0.0f,timer-seconds);
	for (auto& side:m_resourceFeedback) for (auto& timer:side) timer=(std::max)(0.0f,timer-seconds);
	m_qUnavailableFeedback=(std::max)(0.0f,m_qUnavailableFeedback-seconds);
	m_qMissFeedback=(std::max)(0.0f,m_qMissFeedback-seconds);
}

void BattleScene::AddHealingFeedback(const Vector3& origin,bool fromPlayer,int healed)
{
    if((m_practice.Active()&&m_practice.step!=BattlePracticeState::Step::Flower) || m_spacingMatchEnded)return;
    /** @details （詳細）8件で古い光だけを取り除く。表示制限によって取得や回復量は変えない。 */
    if(m_healingFeedback.size()>=8)m_healingFeedback.erase(m_healingFeedback.begin());
    m_healingFeedback.push_back({origin,fromPlayer,(std::max)(0,healed),0});
}

/** @brief （概要）無敵の防御成立だけに短い光と音を追加する。通常間合い課題以外の練習・陣地被害からは呼ばない。
 * @param q （引数）Qと通常矢の音・膜の大きさを区別する。
 * @param position （引数）弾の掃引判定で確定した接触位置。
 * @param direction （引数）見た目の向きを決める進行方向。 */
void BattleScene::AddGuardFeedback(bool q,const Vector3& position,const Vector3& direction)
{
    if(!m_practice.SpacingEffectsAllowed() || m_spacingMatchEnded)return;
    /** @details （詳細）通常矢0.65・Q0.75は防御音の個別音量倍率。全体SEと対戦SEの音量へ追加で掛ける。1は原音の音程を保つ再生倍率。 */
    if(m_guardSoundGate.TryPlay())m_sound.Play(q ? SOUND_LABEL_GUARD_Q : SOUND_LABEL_GUARD_ARROW,1.f,q ? .75f : .65f);
    const auto settings=m_spacingSettings.spacingBonus.Validated();
    if(!settings.guardMembraneEnabled && !settings.guardSparksEnabled)return;
    /** @details （詳細）同時表示は8接触まで。新しい接触を優先し、他の命中・資源表示はこの上限で削除しない。 */
    /** @details （詳細）8は同時に保持する防御接触の上限。kindの4・5は通常矢・Qの防御表示IDであり、色や攻撃力の値ではない。 */
    if(std::count_if(m_feedbackSprites.begin(),m_feedbackSprites.end(),[](const FeedbackSprite& s){return s.kind>=4;})>=8) {
        const auto oldest=std::find_if(m_feedbackSprites.begin(),m_feedbackSprites.end(),[](const FeedbackSprite& s){return s.kind>=4;});
        m_feedbackSprites.erase(oldest);
    }
    AddCombatFeedback(q ? 5 : 4,position,direction,false);
    m_feedbackSprites.back().lifetime=settings.guardAppearance[q ? 1 : 0].Lifetime(settings.guardMembraneEnabled,settings.guardSparksEnabled);
}

/** @brief （概要）命中結果に対応した少数の画像演出を登録する。
 * @param kind （引数）0は通常命中、1はQ命中、2は資源片、3は空振りの消散、4と5は通常矢とQの防御。
 * @param position （引数）開始するワールド座標。
 * @param direction （引数）弾の方向。
 * @param fromPlayer （引数）攻撃者・取得者がプレイヤーか。 */
void BattleScene::AddCombatFeedback(int kind,const Vector3& position,const Vector3& direction,bool fromPlayer)
{
    /** @details （詳細）実際に成立したQ命中だけへ3Dの柔らかい光を追加する。既存の命中画像と音は維持する。 */
    if(kind==1)m_projectileTrailRenderer.EmitQSoftLight(position,fromPlayer,true);
	/** @details （詳細）種別2の5枚は資源取得の欠片数。他は一接触一表示。96は全演出の保持上限、0.44・0.035・0.3・0.24は実表示秒数と欠片ごとの寿命差。 */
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
	/** @details （詳細）成功は自分の足元と短い文字へ集約する。敵の成功・通常間合い課題以外の練習・メニューには表示せず、頭上HPや資源の色を変えない。 */
	const auto success=m_spacingSettings.spacingSuccess.Validated();
	if (success.enabled && m_practice.SpacingEffectsAllowed() && !m_gameMenu.Paused() && m_spacingSuccess.Visible()>0)
	{
		const float age=m_spacingSuccess.Age();
		const float ringAlpha=std::clamp((success.ringSeconds-age)/(std::min)(.28f,success.ringSeconds),0.f,1.f);
		const float textAlpha=std::clamp((success.textSeconds-age)/(std::min)(.28f,success.textSeconds),0.f,1.f);
		Vector3 foot=m_player->getPos();
		foot.y=m_floorCollision.GetGroundHeight(foot.x,foot.z)+.5f;
		/** @details （詳細）16は初期半径、14は追加の拡大量（ワールド単位）、0.35は拡大に使う実秒数。ringScaleはその半径全体へ掛ける。 */
		const float radius=(16.f+14.f*(std::min)(1.f,age/.35f))*success.ringScale;
		if (success.ringEnabled && ringAlpha>0) for (int ring=0;ring<2;++ring) for (int i=0;i<64;++i)
		{
			const float a=i*2*PI/64,b=(i+1)*2*PI/64,r=radius+ring*3;
			ImVec2 p,q;
			if (project(foot+Vector3(std::cos(a)*r,0,std::sin(a)*r),p) &&
				project(foot+Vector3(std::cos(b)*r,0,std::sin(b)*r),q))
				draw->AddLine(p,q,IM_COL32(255,221,133,static_cast<int>((std::min)(255.f,(ring ? 70 : 210)*ringAlpha*success.ringStrength))),ring ? 1.f : 2.f);
		}
		ImVec2 label;
		if (success.textEnabled && textAlpha>0 && project(m_player->getPos()+Vector3(0,82+age*6,0),label))
		{
			/** @details （詳細）練習の浮き文字は案内パネルと用語を統一する。通常対戦の表記は維持する。 */
            const char* text=m_practice.Active() ? UiUtf8(u8"スペーシング成功") : UiUtf8(u8"間合い成功");
			const float uiScale=viewport->Size.y/720.f;
			label.x+=success.textX*uiScale;label.y+=success.textY*uiScale;
			const float size=success.textSize*uiScale;
			const auto extent=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0,text);
			label.x-=extent.x*.5f;
			draw->AddText(ImGui::GetFont(),size,ImVec2(label.x+1,label.y+2),IM_COL32(12,20,13,static_cast<int>(230*textAlpha)),text);
			draw->AddText(ImGui::GetFont(),size,label,IM_COL32(255,229,160,static_cast<int>(255*textAlpha)),text);
		}
	}
	/** @details （詳細）無敵は成功演出の表示制限と独立した青白い輪で示し、効果がある間だけ表示する。 */
	if(m_spacingSettings.spacingBonus.invulnerabilityRingEnabled && m_practice.SpacingEffectsAllowed() && !m_gameMenu.Paused() && !m_player->IsDead() && m_player->SuccessBonus().Invulnerable()) {
		Vector3 foot=m_player->getPos();foot.y=m_floorCollision.GetGroundHeight(foot.x,foot.z)+1;
		const float glow=m_player->SuccessBonus().InvulnerabilityGlow();
		/** @details （詳細）19は無敵リングの初期半径、4は拡大幅（ワールド単位）、0.07は拡大を終える戦闘秒数。輪郭光とは別の見た目だけの値。 */
		const float radius=19.f+4.f*std::clamp(m_player->SuccessBonus().InvulnerabilityAge()/.07f,0.f,1.f);
		for(int i=0;i<64;++i) {
			const float a=i*2*PI/64,b=(i+1)*2*PI/64;ImVec2 p,q;
			if(project(foot+Vector3(std::cos(a)*radius,0,std::sin(a)*radius),p) &&
				project(foot+Vector3(std::cos(b)*radius,0,std::sin(b)*radius),q)) {
				draw->AddLine(p,q,IM_COL32(136,217,255,static_cast<int>(45*glow)),7);
				draw->AddLine(p,q,IM_COL32(202,242,255,static_cast<int>(170*glow)),1.5f);
			}
		}
	}
    /** @brief （概要）半透明の円を重ね、硬い縁のない黄緑の光を描く。
     * @param point （引数）ワールド位置。現在のカメラで毎回投影する。
     * @param radius （引数）光の半径（ワールド単位）。
     * @param alpha （引数）0～1の不透明度。画像・追加の描画資源は不要。 */
    const auto healingGlow=[&](const Vector3& point,float radius,float alpha)
    {
        ImVec2 p,edge;
        if(alpha<=0 || !project(point,p) || !project(point+right*radius,edge))return;
        const float pixels=(std::max)(1.f,std::abs(edge.x-p.x));
        /** @details （詳細）6層で外側を薄く、中心を黄緑色にする。24は円の分割数で、明るさではない。 */
        for(int layer=6;layer>=1;--layer)
            draw->AddCircleFilled(p,pixels*layer/6.f,IM_COL32(121,255,137,static_cast<int>(24*std::clamp(alpha,0.f,1.f))),24);
        draw->AddCircleFilled(p,pixels*.18f,IM_COL32(229,255,164,static_cast<int>(210*std::clamp(alpha,0.f,1.f))),16);
    };
    for(const auto& effect:m_healingFeedback)
    {
        if(!effect.fromPlayer && !boss)continue;
        const Vector3 actor=effect.fromPlayer ? m_player->getPos() : boss->getPos();
        const Vector3 target=actor+Vector3(0,22,0);
        /** @details （詳細）0.16秒の花の発光、0.5秒までの飛翔、最後0.26秒の身体光。距離によらず合計0.76秒で終える。 */
        const float burst=std::clamp(1.f-effect.age/.16f,0.f,1.f);
        healingGlow(effect.origin,9.f+7.f*(1-burst),burst);
        if(effect.age<.5f)
        {
            /** @brief （概要）粒を花から胸元へ運ぶ短い弧。終点は移動中の取得者へ追従する。
             * @param age （引数）演出開始からの秒数。
             * @param particle （引数）4個の光の軌道を区別する番号。 */
            const auto particlePosition=[&](float age,int particle)
            {
                const float t=std::clamp(age/.5f,0.f,1.f),ease=t*t*(3-2*t);
                const float angle=particle*2.f*PI/4.f;
                const float spread=std::sin(PI*t);
                return Vector3::Lerp(effect.origin,target,ease)+
                    Vector3(std::cos(angle)*9.f*spread,(14.f+particle*2.f)*spread,std::sin(angle)*9.f*spread);
            };
            for(int particle=0;particle<4;++particle)
            {
                /** @details （詳細）直近0.09秒を6区間の細い軌跡にする。線幅は基準720pxに対する倍率で、当たり判定は持たない。 */
                for(int segment=0;segment<6;++segment)
                {
                    const float a=(std::max)(0.f,effect.age-.09f+segment*.015f);
                    const float b=(std::max)(0.f,effect.age-.09f+(segment+1)*.015f);
                    ImVec2 p,q;
                    if(project(particlePosition(a,particle),p)&&project(particlePosition(b,particle),q))
                    {
                        const float size=viewport->Size.y/720.f;
                        draw->AddLine(p,q,IM_COL32(91,246,113,18+segment*8),4.f*size);
                        draw->AddLine(p,q,IM_COL32(181,255,137,35+segment*17),1.3f*size);
                    }
                }
                healingGlow(particlePosition(effect.age,particle),3.2f,1.f);
            }
        }
        const bool alive=effect.fromPlayer ? !m_player->IsDead() : !boss->IsDead();
        if(effect.healed>0 && alive && effect.age>=.5f)
        {
            const float t=std::clamp((effect.age-.5f)/.26f,0.f,1.f);
            /** @details （詳細）身体の周囲を半径12・3粒の薄い緑光が上昇する。閉じた膜や足元の無敵リングにはしない。高さ・半径はワールド単位。 */
            for(int particle=0;particle<3;++particle)
            {
                const float angle=particle*2*PI/3.f+t*1.5f;
                healingGlow(actor+Vector3(std::cos(angle)*12.f,4.f+32.f*t,std::sin(angle)*12.f),
                    8.f,std::sin(PI*t)*.65f);
            }
        }
    }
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
		/** @details （詳細）48・34はQ・通常矢の防御、28は資源片、65・90は通常・Q系の基準幅（ワールド単位）。
		 * 260は720p時の画面上限px。
		 * 色の各整数はRGBAの0～255、線幅は画面px。
		 */
		const float worldWidth=sprite.kind>=4 ? (sprite.kind==5 ? 48.f : 34.f) : (sprite.kind==2 ? 28.f : (sprite.kind==0 ? 65.f : 90.f));
		if (!project(position+right*worldWidth,edge)) continue;
		float width=std::abs(edge.x-center.x);
		width=(std::min)(width,260.f*viewport->Size.y/720.f);
		if (width<1) continue;
		float angle=0;
		if (project(position+sprite.direction*20, direction))
			angle=std::atan2(direction.y-center.y,direction.x-center.x);
		if (sprite.kind>=4)
		{
			if(!m_practice.SpacingEffectsAllowed() || m_spacingMatchEnded || m_gameMenu.Paused())continue;
			const auto settings=m_spacingSettings.spacingBonus.Validated();
			const auto& appearance=settings.guardAppearance[sprite.kind==5 ? 1 : 0];
			const float membraneT=std::clamp(sprite.age/appearance.membrane.seconds,0.f,1.f);
			const float sparksT=std::clamp(sprite.age/appearance.sparks.seconds,0.f,1.f);
			/** @details （詳細）1から正規化経過を引いた値の二乗で消す。濃さは不透明度倍率で、膜・火花の有効時間や無敵時間には影響しない。 */
			const float membraneAlpha=(1-membraneT)*(1-membraneT)*appearance.membrane.opacity;
			const float sparksAlpha=(1-sparksT)*(1-sparksT)*appearance.sparks.opacity;
			const float membraneWidth=width*appearance.membrane.scale,sparksWidth=width*appearance.sparks.scale;
			const float c=std::cos(angle),s=std::sin(angle);
			const auto point=[&](float x,float y){return ImVec2(center.x+x*c-y*s,center.y+x*s+y*c);};
			/** @details （詳細）接触位置の小さな膜を広げて消す。Qの軌道は曲げず、反射したような弾は追加しない。 */
			if(settings.guardMembraneEnabled && membraneAlpha>0) {
				/** @details （詳細）32は膜の楕円の分割数。横半径0.10→0.17、縦半径0.28→0.46は投影基準幅に対する割合。値を増やす方向の半径だけが広がる。 */
				ImVec2 vertices[32];
				for(int i=0;i<32;++i) {
					const float phase=i*2*PI/32;
					vertices[i]=point(std::cos(phase)*membraneWidth*(.10f+.07f*membraneT),std::sin(phase)*membraneWidth*(.28f+.18f*membraneT));
				}
				draw->AddConvexPolyFilled(vertices,32,IM_COL32(142,220,255,static_cast<int>(45*membraneAlpha)));
				draw->AddPolyline(vertices,32,IM_COL32(145,220,255,static_cast<int>(65*membraneAlpha)),ImDrawFlags_Closed,5.f);
				draw->AddPolyline(vertices,32,IM_COL32(222,249,255,static_cast<int>(220*membraneAlpha)),ImDrawFlags_Closed,1.5f);
			}
			if(settings.guardSparksEnabled && sparksAlpha>0) {
				quad(m_combatFeedbackTextures[0],center,sparksWidth*.55f,1,angle,.45f*sparksAlpha);
				/** @details （詳細）5は火花の本数。
				 * PI±0.95ラジアンへ0.475刻みで散らす。
				 * 0.06は初期距離、0.42と0.05は移動幅、0.14は線の長さ、0.6は終盤の短縮率で、いずれも投影幅への割合。
				 */
				for(int i=0;i<5;++i) {
					const float a=PI-.95f+i*.475f;
					const float radius=sparksWidth*(.06f+sparksT*(.42f+.05f*(i%2)));
					const float end=radius+sparksWidth*.14f*(1-.6f*sparksT);
					const ImVec2 p=point(std::cos(a)*radius,std::sin(a)*radius),q=point(std::cos(a)*end,std::sin(a)*end);
					draw->AddLine(p,q,IM_COL32(255,214,132,static_cast<int>(65*sparksAlpha)),4.f);
					draw->AddLine(p,q,IM_COL32(255,244,206,static_cast<int>(245*sparksAlpha)),1.2f);
				}
			}
			continue;
		}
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
