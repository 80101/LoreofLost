/** @file
 * @brief （概要）勝利・敗北の決着画像と段階別効果音。
 * @details （詳細）状態はBattleSceneが所有し、呼び出し位置・描画順・時間進行を維持する。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../../scene/BattleScene.h"
#include "../battle/BattleUiText.h"
#include "../../system/imgui/imgui.h"
#include "../../system/scene/SceneManager.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
using BattleUiDetail::UiUtf8;
#include "../common/ForestUi.h"

/** @brief （概要）描画と共通の進行度に従って決着・登場・鐘を1度ずつ鳴らし、余韻を暗転へなじませる。
 * @details （詳細）音程は変えず、演出時間の設定は再生開始位置に反映する。無音でも合図は消費する。 */
void BattleScene::UpdateBattleEndingAudio()
{
	const bool won=m_matchWinner==1;
	const auto settings=m_spacingSettings.battleEnding[won ? 0 : 1].Validated(won);
	const auto cue=m_battleEnding.ConsumeAudioCue(settings,won);
	const SOUND_LABEL labels[]={SOUND_LABEL_DECISION_SOFT,
		won ? SOUND_LABEL_VICTORY_REVEAL : SOUND_LABEL_DEFEAT_REVEAL,
		won ? SOUND_LABEL_VICTORY_CHIME : SOUND_LABEL_DEFEAT_CHIME};
	/** @details （詳細）最後の攻撃音を隠さないよう共通決着音は小さくし、主役の鐘を基準音量とする。 */
	const float weights[]={.45f,.8f,1};
	const float volume=settings.volume*m_battleEnding.AudioGain();
	if (cue!=BattleEndingTimeline::AudioCue::None && volume>0)
	{
		const int index=static_cast<int>(cue);
		m_sound.Play(labels[index],1,volume*weights[index]);
	}
	/** @details （詳細）再生中の音量だけを変更し、音を先頭から鳴らし直さずに暗転・音量調整へ追従する。 */
	for (int i=0;i<3;++i) m_sound.SetVolume(labels[i],volume*weights[i]);
}

/** @brief （概要）にじんだ装飾が輪郭を取り戻して手前へ浮かび、文字・余韻から暗転へつながる勝敗演出を描く。
 * @details （詳細）素材の2:1の縦横比を保ち、勝利は青白と金、敗北は赤銅の光で区別する。左右分割は行わない。 */
void BattleScene::DrawBattleEnding()
{
	m_battleEndingBlackDrawn=false;
	auto* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<1 || viewport->Size.y<1) return;
	auto* draw=ImGui::GetForegroundDrawList(viewport);
	const ImVec2 screenEnd(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
	draw->PushClipRect(viewport->Pos,screenEnd,true);
	const bool won=m_matchWinner==1;
	const auto settings=m_spacingSettings.battleEnding[won ? 0 : 1].Validated(won);
	/** @details （詳細）描画と遷移を同じ登場・保持・退場の設定へ合わせ、時間調整で演出が途中切断されないようにする。 */
	const float t=settings.VisualTime(m_battleEnding.Elapsed(),won);
	const float scale=(std::min)(viewport->Size.x/1280.f,viewport->Size.y/720.f);
	const float entrance=ForestUi::Reveal(t,.1f,.38f);
	const float focus=ForestUi::Reveal(t,BattleEndingTimeline::RevealStart,won ? .62f : .78f);
	const float exit=1-ForestUi::Reveal(t,1.42f,.32f);
	const float opacity=entrance*(.22f+.78f*focus)*exit;
	const ImU32 accent=won ? IM_COL32(255,224,142,255) : IM_COL32(209,130,101,255);
	draw->AddRectFilled(viewport->Pos,screenEnd,IM_COL32(3,9,8,static_cast<int>(155*ForestUi::Reveal(t,.08f,.36f))));
	const float pulse=ForestUi::Pulse(t,won ? .62f : .8f,.3f);
	const float startZoom=1/settings.popScale;
	const float bounce=won ? .012f*pulse*std::clamp((settings.popScale-1)/(1/.88f-1),0.f,1.f) : 0;
	const float zoom=startZoom+(1-startZoom)*focus+bounce;
	const float width=900*scale*zoom,height=width*.5f;
	const ImVec2 center(viewport->Pos.x+viewport->Size.x*.5f,
		viewport->Pos.y+viewport->Size.y*.48f+(won ? 18.f : 12.f)*scale*(1-focus));
	const ImVec2 low(center.x-width*.5f,center.y-height*.5f),high(center.x+width*.5f,center.y+height*.5f);
	/** @details （詳細）勝利は短い青白い波紋、敗北は少数の赤銅の粒で、元の戦闘を背景に決着を伝える。 */
	if (pulse>0)
		draw->AddCircle(ImVec2(center.x,low.y+height*.34f),(70+130*ForestUi::Reveal(t,won ? .62f : .8f,.3f))*scale,
			won ? IM_COL32(139,219,255,static_cast<int>(75*pulse)) : IM_COL32(158,77,62,static_cast<int>(40*pulse)),64,2*scale);
	for (int i=0;i<(won ? 14 : 7);++i)
	{
		const float age=t-.55f-i*.025f;
		if (age<0 || age>.9f) continue;
		const float phase=age/.9f;
		const ImVec2 p(center.x+(i%2 ? 1.f : -1.f)*(50+(i*37)%320)*scale,
			low.y+height*.5f+(won ? -1.f : 1.f)*phase*(35+i*3)*scale);
		draw->AddCircleFilled(p,(i%3==0 ? 1.7f : 1.f)*scale,
			ForestUi::Opacity(accent,std::sin(phase*PI)*exit*.7f),8);
	}
	const auto& soft=m_battleEndingSoft[won ? 0 : 1];
	if (soft.Get(0))
	{
		/** @details （詳細）隣り合う平滑化段階を重ねて境目をなくし、分裂や二重輪郭を作らず鮮明化する。 */
		const float level=std::clamp(soft.MaxLevel()*settings.blurStrength*std::pow(1-focus,1.1f),0.f,static_cast<float>(soft.MaxLevel()));
		const int sharpLevel=static_cast<int>(std::floor(level));
		const int softLevel=(std::min)(soft.MaxLevel(),sharpLevel+1);
		const float blend=level-sharpLevel;
		/** @details （詳細）鮮明な前景を描いた後も背景のぼかしが残るよう、通常のアルファ合成に合わせて重みを配分する。 */
		const float sharpAlpha=opacity*(1-blend);
		const float softAlpha=opacity*blend/(std::max)(.001f,1-sharpAlpha);
		/** @brief （概要）同じ中心・縦横比のまま指定段階の装飾を描く。
		 * @param index （引数）平滑化段階。0は元画像。
		 * @param alpha （引数）表示の不透明度。
		 * @param expansion （引数）中心を保つ追加の拡大率。 */
		const auto image=[&](int index,float alpha,float expansion)
		{
			if (alpha<=.001f) return;
			const ImVec2 half(width*.5f*expansion,height*.5f*expansion);
			draw->AddImage(reinterpret_cast<ImTextureID>(soft.Get(index)),ImVec2(center.x-half.x,center.y-half.y),
				ImVec2(center.x+half.x,center.y+half.y),ImVec2(0,0),ImVec2(1,1),ForestUi::Opacity(IM_COL32_WHITE,alpha));
		};
		/** @details （詳細）出始めの淡いにじみだけを少し外へ広げ、輪郭がまとまると発光も収める。 */
		image(soft.MaxLevel(),.12f*settings.blurStrength*entrance*(1-focus)*exit,1.035f);
		image(softLevel,softAlpha,1);
		image(sharpLevel,sharpAlpha,1);
	}
	else
	{
		draw->AddRectFilled(ImVec2(low.x,low.y+height*.51f),ImVec2(high.x,low.y+height*.76f),ForestUi::Opacity(IM_COL32(7,22,15,245),opacity),8*scale);
	}
	/** @details （詳細）文字の到着を枠より少し遅らせ、勝敗と決着理由をプレート内の二段へ収める。 */
	const auto text=[&](const char* value,float y,float fontSize,ImU32 color)
	{
		const float reveal=ForestUi::Reveal(t,BattleEndingTimeline::TextRevealStart(won),.28f);
		const float alpha=reveal*exit;
		const float textSize=fontSize*(.96f+.04f*reveal);
		const auto size=ImGui::GetFont()->CalcTextSizeA(textSize,FLT_MAX,0,value);
		const ImVec2 p(center.x-size.x*.5f,y-size.y*.5f+6*scale*(1-reveal));
		draw->AddText(ImGui::GetFont(),textSize,ImVec2(p.x+2*scale,p.y+3*scale),ForestUi::Opacity(IM_COL32(0,5,4,235),alpha),value);
		draw->AddText(ImGui::GetFont(),textSize,p,ForestUi::Opacity(color,alpha),value);
	};
	text(won ? UiUtf8(u8"勝利") : UiUtf8(u8"敗北"),low.y+height*.59f,64*scale,
		won ? IM_COL32(255,239,183,255) : IM_COL32(238,197,177,255));
	const bool resource=(won ? m_playerResources : m_enemyResources)>=5;
	const char* reason=won ? (resource ? UiUtf8(u8"資源勝利") : UiUtf8(u8"撃破勝利")) :
		(resource ? UiUtf8(u8"資源敗北") : UiUtf8(u8"撃破敗北"));
	text(reason,low.y+height*.705f,34*scale,resource ? IM_COL32(222,185,255,255) : IM_COL32(227,218,193,255));
	const float light=(t-1.0f)/.4f;
	ForestUi::PerimeterLight(ImVec2(low.x+width*.049f,low.y+height*.51f),ImVec2(high.x-width*.049f,low.y+height*.75f),
		25*scale,light,opacity*.8f,scale,accent,draw);
	const float fade=m_battleEnding.Fade();
	if (fade>0) draw->AddRectFilled(viewport->Pos,screenEnd,IM_COL32(0,0,0,static_cast<int>(255*fade)));
	m_battleEndingBlackDrawn=fade>=1;
	draw->PopClipRect();
}
