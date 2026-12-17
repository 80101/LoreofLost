/** @file
 * @brief （概要）開始・決着の表示選択とフィールド復帰用表示。
 * @details （詳細）状態はBattleSceneが所有し、呼び出し位置・描画順・時間進行を維持する。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../../gameplay/session/GameSession.h"

#include "../../scene/BattleScene.h"
#include "BattleUiText.h"
#include "../../system/imgui/imgui.h"
#include "../../system/scene/SceneManager.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
using BattleUiDetail::UiUtf8;
#include <cstring>

namespace {
/** @brief （概要）旧オーバーレイの数値置換を従来の形式で行う。 */
	void ReplaceTextToken(std::string& text, const char* token, int value)
	{
		const std::string replacement = std::to_string(value);
		const std::size_t tokenSize = std::strlen(token);
		std::size_t pos = 0;
		while ((pos = text.find(token, pos)) != std::string::npos)
		{
			text.replace(pos, tokenSize, replacement);
			pos += replacement.size();
		}
	}
}
/** @brief （概要）直接対戦とフィールド遭遇の進行に合う画面を描く。 */
void BattleScene::DrawMatchOverlay()
{
	/** @details （詳細）直接対戦では戦闘画面上の決着演出を完了し、リザルトの操作は専用シーンで行う。 */
	if (m_spacingMatchEnded && GameSession::Campaign().directBattle)
	{
		DrawBattleEnding();
		return;
	}
	if (m_matchStarted && !m_matchResultReady)
	{
		if (m_campaignIntroPhase==CampaignIntroPhase::Countdown &&
			(GameSession::Campaign().encounterPending || GameSession::Campaign().directBattle)) DrawBattleCountdown();
		return;
	}
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x < 1.0f || viewport->Size.y < 1.0f) return;
	if (!m_matchStarted && (GameSession::Campaign().encounterPending || GameSession::Campaign().directBattle))
	{
		/** @details （詳細）暗転からアリーナを見せ、入力を受け付ける前に開始を予告する。 */
		ImDrawList* draw=ImGui::GetForegroundDrawList();
		const ImVec2 end(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
		const float fade=m_campaignIntroPhase == CampaignIntroPhase::WaitForDraw ? 1.0f :
			m_campaignIntroPhase == CampaignIntroPhase::FadeIn ?
			(std::clamp)(1.0f-m_campaignIntroTime/0.35f,0.0f,1.0f) : 0.0f;
		if (fade > 0.0f) draw->AddRectFilled(viewport->Pos,end,IM_COL32(0,0,0,static_cast<int>(255*fade)));
		if (m_campaignIntroPhase != CampaignIntroPhase::Countdown) return;
		DrawBattleCountdown();
		return;
	}
	const bool result = m_matchResultReady;
	const float scale = (std::min)(1.0f, (std::min)(viewport->Size.x / 950.0f, viewport->Size.y / 650.0f));
	const ImVec2 center(viewport->Pos.x + viewport->Size.x * 0.5f,
		viewport->Pos.y + viewport->Size.y * 0.5f);
	const ImVec2 panelMin(center.x - 335.0f * scale, center.y - 205.0f * scale);
	const ImVec2 panelMax(center.x + 335.0f * scale, center.y + 205.0f * scale);
	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::SetNextWindowBgAlpha(0.0f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
	if (!ImGui::Begin("##ArenaMatchOverlay", nullptr, flags)) { ImGui::End(); return; }
	ImDrawList* draw = ImGui::GetWindowDrawList();
	ImFont* font = ImGui::GetFont();
	const float fade = std::clamp(m_matchOverlayTime * 3.0f, 0.0f, 1.0f);
	draw->AddRectFilled(viewport->Pos,
		ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
		IM_COL32(4, 12, 15, static_cast<int>(178.0f * fade)));
	draw->AddRectFilled(panelMin, panelMax, IM_COL32(16, 25, 27, 244), 4.0f * scale);
	if (auto* texture = m_arenaFrame.GetShaderResourceView())
	{
		const float xs[] = { panelMin.x, panelMin.x + 20.0f * scale,
			panelMax.x - 20.0f * scale, panelMax.x };
		const float ys[] = { panelMin.y, panelMin.y + 20.0f * scale,
			panelMax.y - 20.0f * scale, panelMax.y };
		const float uv[] = { 0.0f, 0.25f, 0.75f, 1.0f };
		for (int row = 0; row < 3; ++row)
			for (int col = 0; col < 3; ++col)
				draw->AddImage(reinterpret_cast<ImTextureID>(texture),
					ImVec2(xs[col], ys[row]), ImVec2(xs[col + 1], ys[row + 1]),
					ImVec2(uv[col], uv[row]), ImVec2(uv[col + 1], uv[row + 1]),
					IM_COL32(209, 180, 113, 255));
	}
	draw->AddLine(ImVec2(center.x - 215.0f * scale, center.y - 115.0f * scale),
		ImVec2(center.x + 215.0f * scale, center.y - 115.0f * scale),
		IM_COL32(184, 156, 94, 255), 2.0f * scale);
	const auto centered = [&](const char* label, float y, float size, ImU32 color)
	{
		const float width = font->CalcTextSizeA(size * scale, FLT_MAX, 0.0f, label).x;
		draw->AddText(font, size * scale, ImVec2(center.x - width * 0.5f, center.y + y * scale), color, label);
	};
	const auto& line = [this](OverlayLineId id) -> const OverlayLine& { return m_spacingSettings.overlay[id]; };
	const auto color = [&](OverlayLineId id) -> ImU32
	{
		const auto& rgba = line(id).color;
		return ImGui::ColorConvertFloat4ToU32(ImVec4(rgba[0], rgba[1], rgba[2], rgba[3]));
	};
	centered(line(result ? ResultTitle : WelcomeTitle).text.c_str(), -170.0f, 34.0f,
		color(result ? ResultTitle : WelcomeTitle));
	if (result)
	{
		const BossEnemy* boss = nullptr;
		for (const auto& candidate : m_enemies)
			if ((boss = dynamic_cast<const BossEnemy*>(candidate.get()))) break;
		const int playerHP = m_player ? (std::max)(0, m_player->GetHP()) : 0;
		const int enemyHP = boss ? (std::max)(0, boss->GetHP()) : 0;
		const int maxHP = m_player ? m_player->GetMaxHP() : m_spacingSettings.hp;
		const bool won = m_matchWinner == 1;
		centered(line(won ? VictoryText : DefeatText).text.c_str(), -89.0f, 50.0f,
			color(won ? VictoryText : DefeatText));
		std::string score = line(ScoreValue).text;
		ReplaceTextToken(score, "{you}", m_playerDamageDealt);
		ReplaceTextToken(score, "{ai}", m_enemyDamageDealt);
		centered(score.c_str(), -19.0f, 37.0f, color(ScoreValue));
		centered(line(ScoreCaption).text.c_str(), 26.0f, 19.0f, color(ScoreCaption));
		std::string hp = line(HpValue).text;
		ReplaceTextToken(hp, "{playerHP}", playerHP);
		ReplaceTextToken(hp, "{enemyHP}", enemyHP);
		ReplaceTextToken(hp, "{maxHP}", maxHP);
		centered(hp.c_str(), 66.0f, 20.0f, color(HpValue));
		std::string resources = line(ResourceValue).text;
		ReplaceTextToken(resources, "{you}", m_playerResources);
		ReplaceTextToken(resources, "{ai}", m_enemyResources);
		centered(resources.c_str(), 95.0f, 20.0f, color(ResourceValue));
	}
	else
	{
		centered(line(WelcomeHint).text.c_str(), -58.0f, 22.0f, color(WelcomeHint));
		centered(line(WelcomeRule).text.c_str(), -17.0f, 20.0f, color(WelcomeRule));
		centered(line(WelcomeControls).text.c_str(), 63.0f, 18.0f, color(WelcomeControls));
	}
	if (result && GameSession::Campaign().encounterPending)
	{
		centered(UiUtf8(u8"フィールドへ戻ります"), 145.0f, 20.0f, IM_COL32(235,220,180,255));
		ImGui::End();
		if (m_campaignReturnFade >= 0.0f)
		{
			const float opacity=(std::clamp)(m_campaignReturnFade/0.45f,0.0f,1.0f);
			ImGui::GetForegroundDrawList()->AddRectFilled(viewport->Pos,
				ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),
				IM_COL32(0,0,0,static_cast<int>(opacity*255.0f)));
		}
		return;
	}
	/** @details （詳細）タイトルからの直接対戦は、結果を見た後に再戦かタイトルを選ぶ。探索遭遇時の復帰は従来どおり。 */
	const bool directResult=result && GameSession::Campaign().directBattle;
	ImGui::SetCursorScreenPos(ImVec2(center.x - (directResult ? 230.0f : 114.0f) * scale, center.y + 142.0f * scale));
	const OverlayLineId buttonLine = result ? RematchButton : StartButton;
	ImGui::PushStyleColor(ImGuiCol_Text, color(buttonLine));
	const bool pressed = ImGui::Button((line(buttonLine).text + "##arenaAction").c_str(),
		ImVec2(228.0f * scale, 42.0f * scale));
	ImGui::PopStyleColor();
	bool backToTitle=false;
	if (directResult)
	{
		ImGui::SameLine(0,8.0f*scale);
		backToTitle=ImGui::Button(UiUtf8(u8"タイトルに戻る##arenaTitle"),ImVec2(228.0f*scale,42.0f*scale));
	}
	if (pressed)
	{
		if (result && GameSession::Campaign().encounterPending)
		{
			auto& campaign = GameSession::Campaign();
			if (m_matchWinner == 1) campaign.WinBattle(m_player->GetHP());
			else campaign.LoseBattle(m_spacingSettings.hp);
			SceneManager::SetCurrentScene("FieldScene");
		}
		else if (result) RequestRematch();
		else { m_matchStarted = true; m_matchOverlayTime = 0.0f; }
	}
	if (backToTitle)
	{
		/** @details （詳細）画面内の描画中はシーンを破棄せず、次の更新でタイトルへ切り替える。 */
		GameSession::Campaign().directBattle=false;
		SceneManager::SetCurrentScene("TitleScene");
	}
	ImGui::End();
}
