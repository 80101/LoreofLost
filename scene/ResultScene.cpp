/** @file
 * @brief （概要）確定した対戦結果の表示、再戦・敵の選び直し・タイトルへの遷移。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../gameplay/session/GameSession.h"
#include "../ui/UiRuntime.h"
#include "../ui/CursorController.h"
#include "ResultScene.h"
#include "../system/scene/SceneClassFactory.h"
#include "../system/scene/SceneManager.h"
#include "../ui/common/ForestUi.h"
#include "../settings/MenuLightSettings.h"
#include "../system/audio/MenuAudio.h"
#include "../Application.h"
#include <algorithm>
#include <string>
#include <cmath>

namespace {
    /** @brief （概要）UTF-8文字列を描画API用の文字列へ変換する。
     * @param value （引数）表示するUTF-8文字列。
     * @return （戻り値）同じデータを参照する文字列。 */
    const char* Text(const char8_t* value) { return reinterpret_cast<const char*>(value); }
}

void ResultScene::init()
{
    /** @details （詳細）読み込み中の古い画面にOSカーソルが重ならないよう、素材準備より先に両方を隠す。 */
    CursorController::SetCursorsHidden(true);
    m_cursorReadyDrawn=false; m_cursorRevealed=false;
    m_time=0; m_drawn=false; m_action=0; m_selected=0;
    m_exitTime=-1; m_bgmStarted=m_exitBlackDrawn=m_exitPresented=false;
    m_lightTime=0; MenuLightSettings::Get(); MenuLightSettings::debugOpen=false;
    UiRuntime::ClearSceneCallbacks();
    UiRuntime::SetTitleScreen(true);
    /** @details （詳細）既存の森背景とボタン枠を再利用し、新しい画像はシーン初期化時だけ読み込む。 */
    m_forest.Load(std::string("assets/UI/Title/title_forest_background.png"));
    m_buttonFrame.Load(std::string("assets/UI/Title/button_frame_normal.png"));
    /** @details （詳細）細枠版へ差し替え、弓矢の紋章や比較表の列位置は維持する。元画像は復元用に残す。 */
    m_panel.Load(std::string("assets/UI/Common/forest_gold_panel_thin.png"));
    m_table.Load(std::string("assets/UI/Result/result_comparison_panel_thin.png"));
    m_victory.Load(std::string("assets/UI/Result/victory_ornament_thin.png"));
    m_defeat.Load(std::string("assets/UI/Result/defeat_ornament_thin.png"));
    UiRuntime::RegisterHUD([this] { DrawHud(); });
}

void ResultScene::dispose()
{
    CursorController::SetCursorsHidden(false);
    UiRuntime::ClearSceneCallbacks();
    UiRuntime::SetTitleScreen(false);
}

void ResultScene::update(uint64_t delta)
{
    if (m_drawn) {
        m_time=(std::min)(2.0f,m_time+static_cast<float>(delta)/1000000.0f);
        m_lightTime+=static_cast<double>(delta)/1000000.0;
    }
    if (!m_action) return;
    /** @details （詳細）操作を一度予約したら0.5秒のフェードを待つ。ロード中に減衰が止まることを防ぐ。 */
    if(m_exitTime<0) {m_exitTime=0; BgmManager::SetPhase(BgmState::Phase::ResultExit);}
    m_exitTime+=(std::min)(.1f,static_cast<float>(delta)/1000000.f);
    if(m_exitTime<.5f || !BgmManager::ResultSilent() || !m_exitPresented) return;
    /** @details （詳細）ボタン描画中にはシーンを破棄しない。再戦は設定を引き継ぎ、案内を繰り返さず開始カウントへ進む。 */
    if (m_action==1) {
        auto& campaign=GameSession::Campaign();
        campaign.directBattle=true;
        campaign.encounterPending=false;
        campaign.tutorialStep=FieldCampaignState::TutorialStep::Done;
        /** @details （詳細）ランダム選択でも再抽選せず、結果に記録した実際の相手を引き継ぐ。 */
        GameSession::Opponent().type=std::clamp(GameSession::Result().enemyType,0,2);
        SceneManager::SetCurrentScene("BattleScene");
    } else {
        GameSession::Campaign()=FieldCampaignState{};
        GameSession::Opponent().openSelection=m_action==3;
        SceneManager::SetCurrentScene("TitleScene");
    }
}

/** @brief （概要）表示済みのリザルトでだけOSカーソルを復帰し、画像カーソルの残像との重複を防ぐ。 */
void ResultScene::OnFramePresented()
{
    /** @details （詳細）ロードではなく実際の画面提示から余韻待ちを始める。同じ状態の通知で曲を再開しない。 */
    if(!m_bgmStarted && !m_action) {
        m_bgmStarted=true;
        BgmManager::SetPhase(GameSession::Result().playerWon ? BgmState::Phase::ResultVictory : BgmState::Phase::ResultDefeat);
    }
    if(m_exitBlackDrawn) m_exitPresented=true;
    if (m_cursorReadyDrawn && !m_cursorRevealed)
    {
        m_cursorRevealed=true;
        CursorController::SetCursorsHidden(false);
    }
}

void ResultScene::DrawHud()
{
    const auto* viewport=ImGui::GetMainViewport();
    if (!viewport || viewport->Size.x<=0 || viewport->Size.y<=0) return;
    const auto& result=GameSession::Result();
    const float scale=(std::min)(viewport->Size.x/1000.0f,viewport->Size.y/700.0f);
    const ImVec2 center(viewport->Pos.x+viewport->Size.x*0.5f,viewport->Pos.y+viewport->Size.y*0.5f);
    const auto p=[&](float x,float y) { return ImVec2(center.x+(x-500)*scale,center.y+(y-350)*scale); };
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::Begin("###BattleResult",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoBringToFrontOnFocus|
        ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    auto* draw=ImGui::GetWindowDrawList();
    /** @details （詳細）紋章、勝敗文字、表、ボタンの順で表示し、約0.68秒で操作可能にする。時間は初回描画後から計測する。 */
    const float ornamentReveal=ForestUi::Reveal(m_time,0.02f,result.playerWon ? 0.24f : 0.34f);
    const float resultReveal=ForestUi::Reveal(m_time,0.16f,0.22f);
    const float tableReveal=ForestUi::Reveal(m_time,0.28f,0.22f);
    const float buttonsReveal=ForestUi::Reveal(m_time,0.48f,0.20f);
    const float ornamentLift=10*(1-ornamentReveal),tableLift=8*(1-tableReveal);
    /** @details （詳細）森背景は縦横比を保って画面を覆う。結果の読み取りを優先し、その上へ薄い暗幕と金枠パネルを重ねる。 */
    const float cover=(std::max)(viewport->Size.x/1672.0f,viewport->Size.y/941.0f);
    ForestUi::Image(m_forest,{center.x-836*cover,center.y-470.5f*cover},{center.x+836*cover,center.y+470.5f*cover});
    draw->AddRectFilled(viewport->Pos,{viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y},IM_COL32(3,12,8,115));
    ForestUi::Panel(m_panel,p(60,25),p(940,675),78*scale);
    /** @details （詳細）勝利は金の光、敗北は弱い銅の光を一度だけ広げる。文字より後ろへ描き、結果を読みにくくしない。 */
    const float crestPulse=ForestUi::Pulse(m_time,0.10f,result.playerWon ? 0.65f : 0.80f)*ornamentReveal;
    for(int layer=5;layer>=0;--layer) {
        const int alpha=static_cast<int>(crestPulse*(result.playerWon ? 8 : 3));
        draw->AddEllipseFilled(p(500,150+ornamentLift),{(88+layer*7)*scale,(66+layer*5)*scale},
            result.playerWon ? IM_COL32(239,186,75,alpha) : IM_COL32(175,127,86,alpha),0,48);
    }
    /** @details （詳細）勝敗で装飾画像だけを切り替え、空欄へ動的な文字を重ねる。画像は2対1の縦横比を維持する。 */
    ForestUi::Image(result.playerWon ? m_victory : m_defeat,p(220,38+ornamentLift),p(780,318+ornamentLift),{0,0},{1,1},ForestUi::Opacity(IM_COL32_WHITE,ornamentReveal));
    /** @details （詳細）プレートの光だけを長い間隔で弱く繰り返す。粒と勝因の行は初回用の時刻で一度だけ再生する。 */
    const auto plateLight=MenuLightSettings::Evaluate(m_lightTime-0.18,result.playerWon ? 0.65f : 0.85f,MenuLightSettings::Get().result);
    ForestUi::PerimeterLight(p(result.playerWon ? 286.0f : 255.0f,(result.playerWon ? 207.0f : 196.0f)+ornamentLift),
        p(result.playerWon ? 714.0f : 745.0f,(result.playerWon ? 289.0f : 285.0f)+ornamentLift),14*scale,
        plateLight.progress,plateLight.opacity*ornamentReveal*(result.playerWon ? 1.0f : 0.45f),scale,
        result.playerWon ? IM_COL32(255,224,141,255) : IM_COL32(198,157,113,255));
    /** @details （詳細）勝利時だけ少数の粒を紋章の周囲へ短く飛ばす。固定個数を時刻から描き、毎フレームの生成・確保を行わない。 */
    const float particleAge=(m_time-0.18f)/0.70f;
    if(result.playerWon && particleAge>0 && particleAge<1) {
        for(int particle=0;particle<12;++particle) {
            const float angle=particle*6.2831853f/12;
            const float x=500+std::cos(angle)*(90+60*particleAge);
            const float y=135+std::sin(angle)*(60+38*particleAge)-8*particleAge;
            const int alpha=static_cast<int>(110*std::sin(particleAge*3.14159265f)*ornamentReveal);
            draw->AddCircleFilled(p(x,y),(1+(particle%3)*0.35f)*scale,IM_COL32(255,223,139,alpha),6);
        }
    }
    /** @details （詳細）高さの限られた勝敗プレートでは二段にせず、勝敗と決着種別を横へ並べる。
     * 文字幅を測って組全体を中央に置き、必要な場合だけ両方の文字を同じ倍率で縮める。 */
    const char* outcome=result.playerWon ? Text(u8"勝利") : Text(u8"敗北");
    const char* method=result.resourceVictory ?
        (result.playerWon ? Text(u8"資源勝利") : Text(u8"資源敗北")) :
        (result.playerWon ? Text(u8"撃破勝利") : Text(u8"撃破敗北"));
    auto* font=ImGui::GetFont();
    /** @details （詳細）決着種別は勝敗の約83%の文字サイズにし、同じ縮小倍率を適用して大きさの比率を維持する。 */
    const float outcomeSize=48*scale,methodSize=40*scale;
    const float mainWidth=font->CalcTextSizeA(outcomeSize,FLT_MAX,0,outcome).x;
    const float methodWidth=font->CalcTextSizeA(methodSize,FLT_MAX,0,method).x;
    const float gap=24*scale;
    const float fit=(std::min)(1.0f,(320*scale-gap)/(std::max)(1.0f,mainWidth+methodWidth));
    const float left=center.x-(mainWidth*fit+gap+methodWidth*fit)*0.5f;
    const float textY=p(500,245+ornamentLift).y;
    ForestUi::Text(outcome,{left+mainWidth*fit*0.5f,textY},outcomeSize*fit,
        ForestUi::Opacity(result.playerWon ? IM_COL32(255,228,155,255) : IM_COL32(222,182,143,255),resultReveal));
    const float dividerX=left+mainWidth*fit+gap*0.5f;
    draw->AddLine({dividerX,textY-15*scale},{dividerX,textY+15*scale},ForestUi::Opacity(IM_COL32(181,148,85,180),resultReveal),scale);
    ForestUi::Text(method,{left+mainWidth*fit+gap+methodWidth*fit*0.5f,textY},methodSize*fit,ForestUi::Opacity(IM_COL32(229,211,169,255),resultReveal));
    const char* types[]={Text(u8"追撃型"),Text(u8"資源型"),Text(u8"迎撃型")};
    const std::string enemyHeading=std::string(Text(u8"敵："))+types[std::clamp(result.enemyType,0,2)];
    ForestUi::Image(m_table,p(140,350+tableLift),p(860,549+tableLift),{64.f/2172,68.f/724},{2108.f/2172,632.f/724},ForestUi::Opacity(IM_COL32_WHITE,tableReveal));
    /** @details （詳細）撃破決着はHP、資源決着は資源の行を一度だけ強調し、勝った側のセルに細い光を添える。 */
    const float rowPulse=ForestUi::Pulse(m_time,0.50f,0.60f)*tableReveal;
    const float rowTop=result.resourceVictory ? 347.0f : 229.0f,rowBottom=result.resourceVictory ? 465.0f : 347.0f;
    const float topY=350+(rowTop-68)/564*199+tableLift,bottomY=350+(rowBottom-68)/564*199+tableLift;
    const ImU32 accent=result.resourceVictory ? IM_COL32(195,147,245,255) : IM_COL32(240,201,117,255);
    draw->AddRectFilled(p(153,topY+1),p(847,bottomY-1),ForestUi::Opacity(accent,rowPulse*0.14f));
    const float winnerLeft=result.playerWon ? 568.0f : 1314.0f,winnerRight=result.playerWon ? 1314.0f : 2068.0f;
    draw->AddRect(p(140+(winnerLeft-64)/2044*720+2,topY+2),p(140+(winnerRight-64)/2044*720-2,bottomY-2),
        ForestUi::Opacity(accent,rowPulse*0.65f),2*scale,ImDrawFlags_None,1.3f*scale);
    /** @details （詳細）表の罫線の画像座標から各セルの中央を求める。文字数や数値の桁数が変わっても列をずらさない。 */
    const float columns[]={336,941,1691},rows[]={166.5f,288,406,531};
    const auto cell=[&](const char* text,int column,int row,float fontSize,ImU32 color) {
        const float x=140+(columns[column]-64)/2044*720;
        const float y=350+(rows[row]-68)/564*199+tableLift;
        ForestUi::Text(text,p(x,y),fontSize*scale,ForestUi::Opacity(color,tableReveal),(column==0 ? 135 : 240)*scale);
    };
    cell(Text(u8"プレイヤー"),1,0,22,IM_COL32(249,225,160,255));
    /** @details （詳細）敵タイプは比較表の見出しへ統合し、装飾と表の間に独立した説明文を置かない。 */
    cell(enemyHeading.c_str(),2,0,22,IM_COL32(222,198,151,255));
    const char* labels[]={"HP",Text(u8"資源"),Text(u8"与ダメージ")};
    const std::array<std::string,3> player={std::to_string(result.playerHp)+" / "+std::to_string(result.maxHp),std::to_string(result.playerResources)+" / 5",std::to_string(result.playerDamage)};
    const std::array<std::string,3> enemy={std::to_string(result.enemyHp)+" / "+std::to_string(result.maxHp),std::to_string(result.enemyResources)+" / 5",std::to_string(result.enemyDamage)};
    for(int row=0;row<3;++row) {
        const ImU32 color=row==1 ? IM_COL32(211,174,242,255) : IM_COL32(235,227,202,255);
        cell(labels[row],0,row+1,20,color);
        cell(player[row].c_str(),1,row+1,24,color);
        cell(enemy[row].c_str(),2,row+1,24,color);
    }
    const bool enabled=m_time>=0.68f && m_action==0;
    if (enabled) m_cursorReadyDrawn=true;
    const bool foreground=GetForegroundWindow()==Application::GetWindow() && !MenuLightSettings::debugOpen;
    MenuAudio::BeginFrame(200,enabled && foreground);
    if (enabled && foreground) {
        if(ImGui::IsKeyPressed(ImGuiKey_RightArrow,false)) {m_selected=(m_selected+1)%3; MenuAudio::Request(MenuAudio::Cue::Hover);}
        if(ImGui::IsKeyPressed(ImGuiKey_LeftArrow,false)) {m_selected=(m_selected+2)%3; MenuAudio::Request(MenuAudio::Cue::Hover);}
    }
    const char* buttons[]={Text(u8"同じ敵と再戦"),Text(u8"敵を選び直す"),Text(u8"タイトルに戻る")};
    const int actions[]={1,3,2};
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*buttonsReveal);
    /** @details （詳細）操作を解禁する瞬間に明るさが跳ねないよう、無効状態の暗さは登場率へ重ねない。 */
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha,1.0f);
    ImGui::BeginDisabled(!enabled);
    for(int i=0;i<3;++i) {
        ImGui::SetCursorScreenPos(p(113+i*262.0f,592+6*(1-buttonsReveal)));
        if(ForestUi::Button(m_buttonFrame,buttons[i],{250*scale,46*scale},scale,m_selected==i)) m_action=actions[i];
        MenuAudio::HoverItem();
        const auto delta=ImGui::GetIO().MouseDelta;
        if(ImGui::IsItemHovered() && (delta.x!=0 || delta.y!=0)) m_selected=i;
    }
    ImGui::EndDisabled();
    ImGui::PopStyleVar(2);
    if(enabled && foreground && ImGui::IsKeyPressed(ImGuiKey_Enter,false)) m_action=actions[m_selected];
    if (m_action && enabled) MenuAudio::Request(m_action==2 ? MenuAudio::Cue::Back : MenuAudio::Cue::Confirm);
    MenuAudio::EndFrame();
    /** @details （詳細）下部の操作案内は表示せず、左右キーとEnterによる操作機能は維持する。 */
    /** @details （詳細）最初の描画から暗転を解除し、遷移前の入力が次のボタンへ届くのを防ぐ。 */
    const float fade=(std::max)(1.0f-std::clamp(m_time/0.35f,0.0f,1.0f),m_exitTime<0 ? 0.f : std::clamp(m_exitTime/.5f,0.f,1.f));
    if(m_exitTime>=.5f) m_exitBlackDrawn=true;
    if (fade>0) draw->AddRectFilled(viewport->Pos,{viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y},IM_COL32(0,0,0,static_cast<int>(255*fade)));
    ImGui::End();
    if(m_action==0) MenuLightSettings::DrawDebugWindow(true);
}
REGISTER_CLASS(ResultScene)
