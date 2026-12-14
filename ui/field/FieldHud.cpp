/** @file
 * @brief （概要）探索案内と遭遇前後の画面表示。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../../scene/FieldScene.h"
#include "../../gameplay/session/GameSession.h"
#include "../../system/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>

/** @brief （概要）フィールド操作を実際に試しながら読める案内を表示する。
 * @details （詳細）小さいウィンドウだけがマウスを受け取り、その他の場所ではゲームを操作できる。 */
void FieldScene::DrawTutorialHud()
{
    auto& tutorial=GameSession::Campaign();
    if (tutorial.tutorialStep!=FieldCampaignState::TutorialStep::Move && tutorial.tutorialStep!=FieldCampaignState::TutorialStep::Attack) return;
    const ImGuiViewport* viewport=ImGui::GetMainViewport();
    if (!viewport) return;
    const auto text=[](const auto* value) { return reinterpret_cast<const char*>(value); };
    const float width=(std::min)(460.0f,viewport->Size.x*0.60f);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x+(viewport->Size.x-width)*0.5f,viewport->Pos.y+18.0f));
    ImGui::SetNextWindowSize(ImVec2(width,0));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(0.05f,0.08f,0.06f,0.94f));
    ImGui::PushStyleColor(ImGuiCol_Border,ImVec4(0.72f,0.54f,0.25f,1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,2.0f);
    ImGui::Begin("###FieldTutorial",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::TextColored(ImVec4(0.95f,0.79f,0.42f,1),"%s",text(u8"探索の手引き"));
    ImGui::Separator();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width-35.0f);
    if (tutorial.tutorialStep==FieldCampaignState::TutorialStep::Move)
        ImGui::TextWrapped("%s",text(u8"地面を右クリックして移動しましょう。画面端にカーソルを寄せるとカメラも動かせます。"));
    else if (!tutorial.tutorialArrowFired)
        ImGui::TextWrapped("%s",text(u8"守備敵を右クリックして通常攻撃しましょう。射程外なら近づいてから矢を放ちます。"));
    else
        ImGui::TextWrapped("%s",text(u8"矢が敵に当たるか、敵の矢が自分に当たると1対1が始まります。"));
    ImGui::PopTextWrapPos();
    if (ImGui::Button(text(u8"チュートリアルをスキップ"))) tutorial.tutorialStep=FieldCampaignState::TutorialStep::Disabled;
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

/** @brief （概要）先制命中の明滅と、シーン遷移前後の暗転を表示する。 */
void FieldScene::DrawEncounterTransition()
{
    const ImGuiViewport* viewport=ImGui::GetMainViewport();
    if (!viewport) return;
    ImDrawList* draw=ImGui::GetForegroundDrawList();
    const ImVec2 end(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
    if (m_firstImpactTime >= 0.0f && m_encounterFade < 0.0f && m_time-m_firstImpactTime < 0.12f)
        draw->AddRectFilled(viewport->Pos,end,IM_COL32(255,230,190,70));
    const float opacity=m_encounterFade >= 0.0f ? (std::clamp)(m_encounterFade/0.45f,0.0f,1.0f) :
        (std::clamp)(m_returnFade/0.45f,0.0f,1.0f);
    if (opacity > 0.0f)
        draw->AddRectFilled(viewport->Pos,end,IM_COL32(0,0,0,static_cast<int>(opacity*255.0f)));
}


