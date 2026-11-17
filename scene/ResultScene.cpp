#include "ResultScene.h"
#include "../system/SceneClassFactory.h"
#include "../system/scenemanager.h"
#include "../system/DebugUI.h"
#include <algorithm>
#include <string>

namespace {
    /** @brief （概要）UTF-8文字列を描画API用の文字列へ変換する。
     * @param value （引数）表示するUTF-8文字列。
     * @return （戻り値）同じデータを参照する文字列。 */
    const char* Text(const char8_t* value) { return reinterpret_cast<const char*>(value); }
}

void ResultScene::init()
{
    DebugUI::ClearDebugFunctions();
    DebugUI::SetTitleScreen(true);
    DebugUI::RegisterHUD([this] { DrawHud(); });
}

void ResultScene::dispose()
{
    DebugUI::ClearDebugFunctions();
    DebugUI::SetTitleScreen(false);
}

void ResultScene::update(uint64_t delta)
{
    if (m_drawn) m_time+=static_cast<float>(delta)/1000000.0f;
    if (!m_action) return;
    /** @details （詳細）ボタン描画中にはシーンを破棄しない。再戦は設定を引き継ぎ、案内を繰り返さず開始カウントへ進む。 */
    if (m_action==1) {
        auto& campaign=SceneManager::Campaign();
        campaign.directBattle=true;
        campaign.encounterPending=false;
        campaign.tutorialStep=FieldCampaignState::TutorialStep::Done;
        /** @details （詳細）ランダム選択でも再抽選せず、結果に記録した実際の相手を引き継ぐ。 */
        SceneManager::Opponent().type=std::clamp(SceneManager::Result().enemyType,0,2);
        SceneManager::SetCurrentScene("BattleScene");
    } else {
        SceneManager::Campaign()=FieldCampaignState{};
        SceneManager::Opponent().openSelection=m_action==3;
        SceneManager::SetCurrentScene("TitleScene");
    }
}

void ResultScene::DrawHud()
{
    const auto* viewport=ImGui::GetMainViewport();
    if (!viewport || viewport->Size.x<=0 || viewport->Size.y<=0) return;
    const auto& result=SceneManager::Result();
    const float scale=(std::min)(viewport->Size.x/1000.0f,viewport->Size.y/700.0f);
    const ImVec2 center(viewport->Pos.x+viewport->Size.x*0.5f,viewport->Pos.y+viewport->Size.y*0.5f);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::Begin("###BattleResult",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoBringToFrontOnFocus);
    auto* draw=ImGui::GetWindowDrawList();
    draw->AddRectFilled(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),IM_COL32(5,13,11,255));
    const ImVec2 low(center.x-340*scale,center.y-240*scale),high(center.x+340*scale,center.y+240*scale);
    draw->AddRectFilled(low,high,IM_COL32(13,23,19,255),10*scale);
    draw->AddRect(low,high,IM_COL32(190,151,73,255),10*scale,ImDrawFlags_None,2*scale);
    /** @details （詳細）文字とボタンは画面の大きさに合わせ、結果の数値は戦闘側の確定値だけを読む。 */
    const auto line=[&](const char* text,float y,float size,ImU32 color) {
        const float fontSize=size*scale;
        const ImVec2 extent=ImGui::GetFont()->CalcTextSizeA(fontSize,10000,0,text);
        draw->AddText(ImGui::GetFont(),fontSize,ImVec2(center.x-extent.x*0.5f,center.y+y*scale),color,text);
    };
    line("RESULT",-205,18,IM_COL32(190,165,112,255));
    line(result.playerWon ? Text(u8"勝利") : Text(u8"敗北"),-160,54,result.playerWon ? IM_COL32(247,219,143,255) : IM_COL32(231,136,118,255));
    const char* reason=result.resourceVictory ?
        (result.playerWon ? Text(u8"資源を先に5個獲得しました") : Text(u8"敵が先に資源を5個獲得しました")) :
        (result.playerWon ? Text(u8"相手のHPを0にしました") : Text(u8"プレイヤーのHPが0になりました"));
    line(reason,-85,22,IM_COL32(219,211,186,255));
    const char* types[]={Text(u8"追撃型"),Text(u8"資源型"),Text(u8"迎撃型")};
    const std::string opponent=std::string(Text(u8"対戦相手："))+types[std::clamp(result.enemyType,0,2)];
    line(opponent.c_str(),-55,18,IM_COL32(214,185,117,255));
    line(Text(u8"プレイヤー　　　　　　　敵"),-30,21,IM_COL32(200,186,151,255));
    const std::string hp="HP  "+std::to_string(result.playerHp)+" / "+std::to_string(result.maxHp)+"          "+std::to_string(result.enemyHp)+" / "+std::to_string(result.maxHp);
    line(hp.c_str(),10,23,IM_COL32(233,230,209,255));
    const std::string resources=std::string(Text(u8"資源  "))+std::to_string(result.playerResources)+" / 5               "+std::to_string(result.enemyResources)+" / 5";
    line(resources.c_str(),50,23,IM_COL32(200,161,235,255));
    const std::string damage=std::string(Text(u8"与ダメージ  "))+std::to_string(result.playerDamage)+"               "+std::to_string(result.enemyDamage);
    line(damage.c_str(),90,20,IM_COL32(192,200,185,255));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.16f,0.19f,0.13f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.38f,0.31f,0.15f,1));
    ImGui::PushStyleColor(ImGuiCol_Border,ImVec4(0.74f,0.59f,0.29f,1));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1.0f);
    ImGui::BeginDisabled(m_time<0.35f || m_action!=0);
    ImGui::SetCursorScreenPos(ImVec2(center.x-305*scale,center.y+165*scale));
    if (ImGui::Button(Text(u8"同じ敵と再戦"),ImVec2(195*scale,48*scale))) m_action=1;
    ImGui::SameLine(0,12*scale);
    if (ImGui::Button(Text(u8"敵を選び直す"),ImVec2(195*scale,48*scale))) m_action=3;
    ImGui::SameLine(0,12*scale);
    if (ImGui::Button(Text(u8"タイトルに戻る"),ImVec2(195*scale,48*scale))) m_action=2;
    ImGui::EndDisabled();
    ImGui::PopStyleVar(); ImGui::PopStyleColor(3);
    /** @details （詳細）リザルトの最初の描画から短く暗転を解除し、遷移直前のクリックがボタンへ届かないようにする。 */
    const float fade=1.0f-std::clamp(m_time/0.35f,0.0f,1.0f);
    if (fade>0) draw->AddRectFilled(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),IM_COL32(0,0,0,static_cast<int>(255*fade)));
    ImGui::End();
}

REGISTER_CLASS(ResultScene)
