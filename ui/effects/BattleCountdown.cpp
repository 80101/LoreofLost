/** @file
 * @brief （概要）開始カウントダウンの画像と効果音。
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

/** @brief （概要）秒読み開始・数字切替・開戦の更新で、対応する単発音を中央定位で再生する。
 * @details （詳細）描画から再生しないため、複数回描画しても音は増えない。前の合図を止めて処理遅延時の重なりも防ぐ。 */
void BattleScene::PlayBattleCountdownCue()
{
	const auto cue=m_countdown.ConsumeCue();
	if (cue==BattleCountdownTimeline::Cue::None) return;
	const SOUND_LABEL labels[]={SOUND_LABEL_COUNTDOWN_3,SOUND_LABEL_COUNTDOWN_2,SOUND_LABEL_COUNTDOWN_1,SOUND_LABEL_BATTLE_START};
	for (auto label:labels) m_sound.Stop(label);
	const auto settings=m_spacingSettings.countdown.Validated();
	const float volume=cue==BattleCountdownTimeline::Cue::Start ? settings.startVolume : settings.countdownVolume;
	/** @details （詳細）音量0でも合図は消費済みにし、後から音量を上げても過去の音を鳴らさない。 */
	if (volume>0) m_sound.Play(labels[static_cast<int>(cue)],1,volume);
}

/** @brief （概要）数字を刻む金の弓章と、操作解禁と同時に現れる開戦プレートを描く。
 * @details （詳細）画像の縦横比を保ち、数字・点灯・光を別描画する。カメラを揺らさず、開戦後0.45秒で消す。 */
void BattleScene::DrawBattleCountdown()
{
	if (!m_countdown.Visible()) return;
	auto* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<1 || viewport->Size.y<1) return;
	auto* draw=ImGui::GetForegroundDrawList(viewport);
	const float t=m_countdown.Elapsed();
	const auto settings=m_spacingSettings.countdown.Validated();
	const bool started=m_countdown.Started();
	const float unit=(std::min)(viewport->Size.x/1280.f,viewport->Size.y/720.f);
	const float scale=unit*(started ? settings.startScale : settings.countdownScale);
	/** @details （詳細）位置は表示倍率から独立させ、大きさを変えても表示中心が動かないようにする。 */
	const ImVec2 center(viewport->Pos.x+viewport->Size.x*.5f+(started ? settings.startX : settings.countdownX)*unit,
		viewport->Pos.y+viewport->Size.y*.46f+(started ? settings.startY : settings.countdownY)*unit);
	/** @brief （概要）元の透明度へ倍率を掛け、1倍を超える光も最終アルファ値まで反映する。
	 * @param color （引数）標準の色と透明度。
	 * @param strength （引数）光の強さ。0で透明。
	 * @return （戻り値）透明度を調整した色。 */
	const auto light=[](ImU32 color,float strength)
	{
		const float alpha=static_cast<float>((color>>IM_COL32_A_SHIFT)&255)/255;
		return ForestUi::Opacity(color|IM_COL32_A_MASK,alpha*strength);
	};
	draw->PushClipRect(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),true);
	/** @brief （概要）数字・文字の中央を固定し、暗い影で地形から読み分けられるようにする。
	 * @param value （引数）表示するUTF-8文字。
	 * @param at （引数）文字の中心座標。
	 * @param size （引数）表示する文字の大きさ。
	 * @param alpha （引数）表示の不透明度。 */
	const auto text=[&](const char* value,ImVec2 at,float size,float alpha)
	{
		auto* font=ImGui::GetFont();
		const auto extent=font->CalcTextSizeA(size,FLT_MAX,0,value);
		const ImVec2 pos(at.x-extent.x*.5f,at.y-extent.y*.5f);
		draw->AddText(font,size,ImVec2(pos.x+2*scale,pos.y+3*scale),ForestUi::Opacity(IM_COL32(0,8,5,240),alpha),value);
		draw->AddText(font,size,pos,ForestUi::Opacity(IM_COL32(255,235,177,255),alpha),value);
	};
	if (!m_countdown.Started())
	{
		const float beat=t-std::floor(t);
		const float settle=ForestUi::Reveal(beat,0,.14f);
		const float alpha=1-ForestUi::Reveal(beat,.8f,.18f);
		const float width=300*scale;
		/** @details （詳細）弓章が上へ張り出す素材なので、画像中心ではなく円形の内側を中央に合わせる。 */
		const ImVec2 low(center.x-width*.495f,center.y-width*.545f);
		if (auto* srv=m_countdownTextures[0].GetShaderResourceView())
			draw->AddImage(reinterpret_cast<ImTextureID>(srv),low,ImVec2(low.x+width,low.y+width),ImVec2(0,0),ImVec2(1,1));
		/** @details （詳細）3・2・1で点灯を1つずつ追加し、最後の光ほど新しい拍で強調する。座標は素材内のソケット中心。 */
		const ImVec2 sockets[]={{.316f,.855f},{.493f,.89f},{.666f,.855f}};
		const int lit=4-m_countdown.Digit();
		for (int i=0;i<lit;++i)
		{
			const ImVec2 p(low.x+width*sockets[i].x,low.y+width*sockets[i].y);
			const float pulse=i==lit-1 ? 1-settle : 0;
			draw->AddCircleFilled(p,(7+3*pulse)*scale,light(IM_COL32(255,199,72,45),settings.countdownLightStrength),20);
			draw->AddCircleFilled(p,4.2f*scale,light(IM_COL32(255,219,120,235),settings.countdownLightStrength),20);
			draw->AddCircleFilled(ImVec2(p.x-scale,p.y-scale),1.5f*scale,light(IM_COL32(255,251,215,255),settings.countdownLightStrength),12);
		}
		/** @details （詳細）円の外側だけに短い光を流し、数字の読みやすさを維持する。 */
		for (int i=0;i<18;++i)
		{
			const float angle=-PI*.5f+2*PI*beat-i*.018f;
			const float next=angle+.018f;
			const float radius=width*.368f;
			draw->AddLine(ImVec2(center.x+std::cos(angle)*radius,center.y+std::sin(angle)*radius),
				ImVec2(center.x+std::cos(next)*radius,center.y+std::sin(next)*radius),
				light(IM_COL32(255,239,172,255),(1-i/18.f)*.8f*settings.countdownLightStrength),2*scale);
		}
		const char* digits[]={"3","2","1"};
		text(digits[3-m_countdown.Digit()],center,94*scale*(1+settings.digitPopStrength*(1-settle)),alpha);
	}
	else
	{
		const float age=t-static_cast<float>(BattleCountdownTimeline::StartSeconds);
		const float reveal=ForestUi::Reveal(age,0,.09f);
		const float alpha=1-ForestUi::Reveal(age,.18f,.27f);
		const float width=700*scale*(.96f+.04f*reveal),height=width/3;
		const ImVec2 low(center.x-width*.5f,center.y-height*.52f);
		if (auto* srv=m_countdownTextures[1].GetShaderResourceView())
			draw->AddImage(reinterpret_cast<ImTextureID>(srv),low,ImVec2(low.x+width,low.y+height),
				ImVec2(0,0),ImVec2(1,1),ForestUi::Opacity(IM_COL32_WHITE,alpha));
		text(UiUtf8(u8"開戦"),center,52*scale*(1+.07f*(1-reveal)),alpha);
		/** @details （詳細）開戦の光は左右へ抜き、最初の移動や照準を隠す大きな全画面発光を避ける。 */
		for (int side:{-1,1})
		{
			const float distance=(110+340*ForestUi::Reveal(age,0,.4f))*scale;
			const ImVec2 head(center.x+side*distance,center.y);
			draw->AddLine(ImVec2(head.x-side*65*scale,head.y),head,light(IM_COL32(255,222,132,220),alpha*settings.startLightStrength),2*scale);
			draw->AddCircleFilled(head,3*scale,light(IM_COL32(255,244,195,240),alpha*settings.startLightStrength),12);
		}
	}
	draw->PopClipRect();
}
