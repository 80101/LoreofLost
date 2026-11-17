#include "TitleScene.h"
#include "../system/ControlMode.h"
#include "../system/imgui/imgui.h"
#include "../Application.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>
#include <string>

namespace
{
    const char* Text(const char8_t* text) { return reinterpret_cast<const char*>(text); }
    /** @brief （概要）金枠画像と同じ、四隅を斜めに落とした八角形を作る。 */
    std::array<ImVec2,8> ButtonShape(ImVec2 low,ImVec2 high,float cut)
    {
        return {{{low.x+cut,low.y},{high.x-cut,low.y},{high.x,low.y+cut},{high.x,high.y-cut},
            {high.x-cut,high.y},{low.x+cut,high.y},{low.x,high.y-cut},{low.x,low.y+cut}}};
    }
    /** @brief （概要）光の帯をボタン内側の凸八角形で切り抜く。
     * @param polygon （引数）波の小区画の頂点。
     * @param shape （引数）描いてよいボタン内側の境界。
     * @return （戻り値）境界内の頂点だけを残した凸多角形。
     * @details （詳細）四角いクリップ領域だけでは斜めの角から光がはみ出すため、全8辺で切り抜く。 */
    std::vector<ImVec2> ClipButtonLight(std::vector<ImVec2> polygon,const std::array<ImVec2,8>& shape)
    {
        for (size_t edge=0;edge<shape.size() && !polygon.empty();++edge)
        {
            const ImVec2 a=shape[edge],b=shape[(edge+1)%shape.size()];
            const auto side=[&](const ImVec2& p) { return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x); };
            std::vector<ImVec2> clipped;
            ImVec2 previous=polygon.back(); float previousSide=side(previous);
            for (const auto& point:polygon)
            {
                const float currentSide=side(point);
                if ((currentSide>=0)!=(previousSide>=0))
                {
                    const float t=previousSide/(previousSide-currentSide);
                    clipped.push_back(ImVec2(previous.x+(point.x-previous.x)*t,previous.y+(point.y-previous.y)*t));
                }
                if (currentSide>=0) clipped.push_back(point);
                previous=point; previousSide=currentSide;
            }
            polygon=std::move(clipped);
        }
        return polygon;
    }
    /** @brief （概要）指定速度で金色の帯を流し、指定秒数だけ待って繰り返す。
     * @details （詳細）帯を曲がった小区画へ分け、ぼかした幅方向の明暗を付ける。文字と枠より先に描く。 */
    void DrawButtonLight(ImDrawList* draw,ImVec2 low,ImVec2 high,const std::array<ImVec2,8>& shape,float elapsed,float highlight,float scale,
        float speed,float opacity,float pause)
    {
        /** @details （詳細）待ち時間を通過時間とは別に持ち、速度を下げても帯が途中で巻き戻らないようにする。 */
        const float duration=1.15f/speed;
        const float phase=std::fmod(elapsed,duration+pause)/duration;
        if (phase>=1 || highlight<0.01f || opacity<=0) return;
        const float width=75*scale;
        const float center=low.x-width+(high.x-low.x+2*width)*phase;
        const auto point=[&](float x,float y)
        { return ImVec2(center+(x-0.5f)*width+std::sin(y*PI*1.3f+phase)*7*scale,low.y+(high.y-low.y)*y); };
        for (int row=0;row<4;++row) for (int column=0;column<8;++column)
        {
            const float x=column/8.0f,y=row/4.0f;
            auto polygon=ClipButtonLight({point(x,y),point(x+0.125f,y),point(x+0.125f,y+0.25f),point(x,y+0.25f)},shape);
            if (polygon.size()<3) continue;
            const float soft=std::sin((x+0.0625f)*PI);
            draw->AddConvexPolyFilled(polygon.data(),static_cast<int>(polygon.size()),IM_COL32(255,216,122,static_cast<int>(40*soft*soft*highlight*opacity)));
        }
    }
}

/** @brief （概要）四隅を落とした金枠と暗緑の塗りで、敵選択画面の操作ボタンを統一する。
 * @param label （引数）表示する文字と操作の識別子。
 * @param size （引数）ボタンの表示寸法。
 * @param scale （引数）枠と文字の表示倍率。
 * @return （戻り値）有効なボタンが押されたか。 */
static bool GoldSelectionButton(const char* label,ImVec2 size,float scale)
{
    const ImVec2 low=ImGui::GetCursorScreenPos(),high(low.x+size.x,low.y+size.y);
    const bool clicked=ImGui::InvisibleButton(label,size);
    const bool hovered=ImGui::IsItemHovered(),pressed=ImGui::IsItemActive();
    auto* draw=ImGui::GetWindowDrawList();
    const auto shape=ButtonShape(low,high,8*scale);
    draw->AddConvexPolyFilled(shape.data(),8,pressed ? IM_COL32(43,53,30,255) : hovered ? IM_COL32(35,49,31,255) : IM_COL32(15,29,21,255));
    if (hovered) draw->AddPolyline(shape.data(),8,IM_COL32(255,212,115,35),ImDrawFlags_Closed,7*scale);
    draw->AddPolyline(shape.data(),8,hovered ? IM_COL32(255,222,145,255) : IM_COL32(184,145,69,255),ImDrawFlags_Closed,1.5f*scale);
    const auto inside=ButtonShape(ImVec2(low.x+3*scale,low.y+3*scale),ImVec2(high.x-3*scale,high.y-3*scale),6*scale);
    draw->AddPolyline(inside.data(),8,IM_COL32(142,112,54,140),ImDrawFlags_Closed,scale);
    const float fontSize=20*scale;
    const ImVec2 textSize=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,label);
    draw->AddText(ImGui::GetFont(),fontSize,ImVec2((low.x+high.x-textSize.x)*0.5f,(low.y+high.y-textSize.y)*0.5f),IM_COL32(240,222,177,255),label);
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return clicked;
}

void TitleScene::DrawOpponentSelection(float scale,bool foreground)
{
    const char* names[]={Text(u8"追撃型"),Text(u8"資源型"),Text(u8"迎撃型"),Text(u8"ランダム")};
    const char* roles[]={Text(u8"追い詰める"),Text(u8"資源を奪う"),Text(u8"隙に反撃する"),Text(u8"3タイプから抽選")};
    const char* descriptions[]={Text(u8"距離を詰め、逃げる相手を追います。"),Text(u8"資源の獲得を重視します。"),Text(u8"間合いを保ち、攻撃の隙に反撃します。")};
    const char* hints[]={Text(u8"攻略のヒント：追わせて攻撃の空振りを狙う。"),Text(u8"攻略のヒント：資源を取る隙を攻める。"),Text(u8"攻略のヒント：反撃を誘い、待ち時間に攻める。")};
    const ImVec2 origin=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x,gap=16*scale,cardWidth=(width-3*gap)/4;
    auto* draw=ImGui::GetWindowDrawList();
    const bool spinning=m_drawState==DrawState::Spinning;
    /** @details （詳細）左右キーでカードを選び、ランダムはEnterで抽選する。抽選中は再選択を禁止してスキップだけを受け付ける。 */
    if (foreground && m_startFade<0 && !spinning) {
        int next=m_enemyChoice;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) next=(next+1)%4;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) next=(next+3)%4;
        if (next!=m_enemyChoice) {
            m_enemyChoice=next; m_drawState=DrawState::None;
            m_drawResult=next<3 ? next : -1;
        }
    }
    std::array<bool,4> hovered{};
    ImGui::BeginDisabled(spinning);
    for (int i=0;i<4;++i) {
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(ImVec2(origin.x+i*(cardWidth+gap),origin.y+46*scale));
        if (ImGui::InvisibleButton("opponent-card",ImVec2(cardWidth,172*scale))) {
            if (i==3) m_action=Action::RollOpponent;
            else { m_enemyChoice=i; m_drawResult=i; m_drawState=DrawState::None; }
        }
        hovered[i]=ImGui::IsItemHovered();
        if (hovered[i]) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    const bool result=m_drawState==DrawState::Result;
    const float progress=(std::clamp)(m_drawTime/EnemyDrawDuration,0.0f,1.0f);
    /** @details （詳細）点灯は確定済みの3タイプだけを巡り、二次曲線で減速する。4枚目のランダム自体が結果になることはない。 */
    const int steps=15+(std::max)(0,m_drawResult);
    const int lit=spinning ? static_cast<int>(steps*(1-(1-progress)*(1-progress)))%3 : m_drawResult;
    const float reveal=result ? (std::clamp)((m_drawTime-EnemyDrawDuration)/0.35f,0.0f,1.0f) : 0.0f;
    const float pulse=result ? std::sin(reveal*PI) : 0.0f;
    const auto centered=[&](const char* text,float x,float y,float size,ImU32 color) {
        const float fontSize=size*scale;
        const ImVec2 extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,text);
        draw->AddText(ImGui::GetFont(),fontSize,ImVec2(x-extent.x*0.5f,y),color,text);
    };
    centered(spinning ? Text(u8"対戦相手を抽選しています…") : result ? Text(u8"対戦相手が決まりました") : Text(u8"カードを選び、対戦へ進みましょう"),origin.x+width*0.5f,origin.y,20,IM_COL32(236,211,151,255));
    for (int i=0;i<4;++i) {
        const bool selected=i==lit;
        const bool confirmed=selected && !spinning;
        const float grow=selected && result ? 1+0.035f*reveal+0.02f*pulse : 1.0f;
        const float x=origin.x+i*(cardWidth+gap)+cardWidth*0.5f,y=origin.y+132*scale;
        const ImVec2 low(x-cardWidth*0.5f*grow,y-86*scale*grow),high(x+cardWidth*0.5f*grow,y+86*scale*grow);
        const auto outline=ButtonShape(low,high,12*scale);
        /** @details （詳細）選択・抽選の点灯だけが背景と発光を変える。ホバーは細い枠の色だけを変え、ランダムの選択履歴では強調しない。 */
        draw->AddConvexPolyFilled(outline.data(),8,selected ? IM_COL32(36,43,25,255) : IM_COL32(13,23,19,255));
        const int alpha=result && !selected ? 135 : 230;
        if (selected) {
            for (int layer=3;layer>0;--layer)
                draw->AddPolyline(outline.data(),8,IM_COL32(255,212,115,static_cast<int>(18+24*pulse)),ImDrawFlags_Closed,(2+layer*2)*scale);
        }
        const ImU32 border=selected ? IM_COL32(235,192,96,alpha) : hovered[i] ? IM_COL32(204,178,117,230) : IM_COL32(150,126,76,alpha);
        draw->AddPolyline(outline.data(),8,border,ImDrawFlags_Closed,(selected ? 2.3f : 1.2f)*scale);
        const auto inner=ButtonShape(ImVec2(low.x+6*scale,low.y+6*scale),ImVec2(high.x-6*scale,high.y-6*scale),9*scale);
        draw->AddPolyline(inner.data(),8,IM_COL32(183,144,67,alpha/2),ImDrawFlags_Closed,scale);
        if (confirmed) {
            /** @details （詳細）選択中は色だけに頼らず文字とチェックで示す。チェックは線で描き、フォントの記号収録に依存させない。 */
            const ImVec2 badgeLow(x-40*scale,low.y+6*scale),badgeHigh(x+40*scale,low.y+24*scale);
            draw->AddRectFilled(badgeLow,badgeHigh,IM_COL32(231,193,110,255),3*scale);
            const ImU32 ink=IM_COL32(20,33,22,255);
            draw->AddLine(ImVec2(badgeLow.x+6*scale,badgeLow.y+9*scale),ImVec2(badgeLow.x+10*scale,badgeLow.y+13*scale),ink,2*scale);
            draw->AddLine(ImVec2(badgeLow.x+10*scale,badgeLow.y+13*scale),ImVec2(badgeLow.x+17*scale,badgeLow.y+5*scale),ink,2*scale);
            draw->AddText(ImGui::GetFont(),14*scale,ImVec2(badgeLow.x+24*scale,badgeLow.y+2*scale),ink,Text(u8"選択中"));
        }
        if (i==3) centered("?",x,y-64*scale,38,IM_COL32(235,192,96,alpha));
        else {
            const ImVec2 diamond[]={{x,y-57*scale},{x+10*scale,y-43*scale},{x,y-29*scale},{x-10*scale,y-43*scale}};
            draw->AddConvexPolyFilled(diamond,4,IM_COL32(235,192,96,alpha));
        }
        centered(names[i],x,y-9*scale,23*grow,IM_COL32(247,221,158,alpha));
        centered(i==3 && result ? Text(u8"クリックで再抽選") : roles[i],x,y+37*scale,14,IM_COL32(211,200,168,alpha));
    }
    const bool hasOpponent=!spinning && m_drawResult>=0 && m_drawResult<3;
    if (hasOpponent) {
        const std::string selected=std::string(Text(u8"対戦相手："))+names[m_drawResult];
        centered(selected.c_str(),origin.x+width*0.5f,origin.y+242*scale,27,IM_COL32(247,221,158,255));
        centered(descriptions[m_drawResult],origin.x+width*0.5f,origin.y+282*scale,18,IM_COL32(224,216,192,255));
        centered(hints[m_drawResult],origin.x+width*0.5f,origin.y+313*scale,16,IM_COL32(205,179,121,255));
    } else {
        centered(spinning ? Text(u8"クリック / Enterで結果までスキップ") : Text(u8"ランダムを押すと3タイプから抽選します"),origin.x+width*0.5f,origin.y+270*scale,18,IM_COL32(205,194,163,255));
    }
    ImGui::SetCursorScreenPos(ImVec2(origin.x+(width-260*scale)*0.5f,origin.y+344*scale));
    const bool enter=foreground && m_startFade<0 && ImGui::IsKeyPressed(ImGuiKey_Enter,false);
    if (spinning) {
        const bool skip=GoldSelectionButton(Text(u8"演出をスキップ"),ImVec2(260*scale,38*scale),scale);
        if (m_drawPresented && foreground && (skip || ImGui::IsMouseClicked(ImGuiMouseButton_Left) || enter)) m_action=Action::SkipDraw;
    } else if (hasOpponent) {
        /** @details （詳細）ボタンに確定した相手名を入れ、ホバー先ではなく実際に対戦するタイプを伝える。 */
        const std::string startLabel=std::string(names[m_drawResult])+Text(u8"と対戦する");
        if (GoldSelectionButton(startLabel.c_str(),ImVec2(260*scale,38*scale),scale) || enter) m_action=Action::ConfirmOpponent;
    } else {
        if (GoldSelectionButton(Text(u8"ランダムで選ぶ"),ImVec2(260*scale,38*scale),scale) || enter) m_action=Action::RollOpponent;
    }
    ImGui::SetCursorScreenPos(ImVec2(origin.x,origin.y+392*scale));
    centered(m_saveFailed ? Text(u8"前回の選択を保存できませんでした") : Text(u8"左右キー：選択 / Enter：決定　ランダムを再度押すと再抽選"),origin.x+width*0.5f,origin.y+392*scale,13,IM_COL32(190,179,148,255));
    ImGui::Dummy(ImVec2(width,14*scale));
    m_drawPresented=true;
}
void TitleScene::DrawMenu()
{
    const ImGuiViewport* viewport=ImGui::GetMainViewport();
    if (!viewport) return;
    const ImVec2 origin=viewport->Pos; const float width=viewport->Size.x,height=viewport->Size.y;
    const float scale=(std::max)(0.25f,(std::min)(width/1280,height/720));
    const auto p=[&](float x,float y) { return ImVec2(origin.x+x,origin.y+y); };
    ImGui::SetNextWindowPos(origin); ImGui::SetNextWindowSize(viewport->Size); ImGui::SetNextWindowViewport(viewport->ID);
    if (m_firstHud) { ImGui::SetNextWindowFocus(); m_firstHud=false; }
    /** @details （詳細）メニューはゲーム画面内の専用ウィンドウに描き、別の調整窓を出さない。文字は画像に焼き込まずフォントで描く。 */
    ImGui::Begin("###LoreOfLastTitle",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoBringToFrontOnFocus);
    auto* draw=ImGui::GetWindowDrawList();
    const int darkness=static_cast<int>((1-(std::min)(1.0f,m_settings.brightness))*255);
    if (darkness>0) draw->AddRectFilled(origin,p(width,height),IM_COL32(4,10,6,darkness));
    if (m_settings.brightness>1)
        draw->AddRectFilled(origin,p(width,height),IM_COL32(218,230,195,static_cast<int>((m_settings.brightness-1)*100)));
    draw->AddRectFilledMultiColor(origin,p(width*0.57f,height),IM_COL32(4,9,6,215),IM_COL32(4,9,6,0),IM_COL32(4,9,6,0),IM_COL32(4,9,6,215));
    /** @details （詳細）少数の重なる楕円と粒で演出する。時間はupdateの秒数を使い、描画FPSでは進めない。 */
    if (m_settings.mist)
    {
        for (int i=0;i<4;++i)
        {
            const float x=width*(0.25f+i*0.24f)+std::sin(m_time*0.06f+i)*28*scale;
            for (int layer=0;layer<6;++layer)
                draw->AddEllipseFilled(p(x,height*(0.78f+i*0.025f)),ImVec2(width*(0.23f-layer*0.015f),height*(0.065f-layer*0.006f)),
                    IM_COL32(150,169,137,static_cast<int>(m_settings.mistOpacity*5)),0,48);
        }
    }
    if (m_settings.particles)
    {
        for (int i=0;i<24;++i)
        {
            const float phase=std::fmod(i*0.137f+m_time*(0.006f+(i%3)*0.002f),1.0f);
            const float x=width*(0.43f+std::fmod(i*0.2137f,0.54f))+std::sin(m_time*0.15f+i)*12*scale;
            const float y=height*(1-phase);
            const int alpha=static_cast<int>(45*std::sin(phase*PI));
            draw->AddCircleFilled(p(x,y),((i%3)*0.35f+0.8f)*scale,IM_COL32(233,215,147,alpha),8);
        }
    }
    const bool foreground=GetForegroundWindow()==Application::GetWindow();
    if (m_page==Page::Menu)
    {
        const float center=width*0.22f,logoWidth=460*scale;
        const ImVec2 a=p(center-logoWidth*0.5f,height*0.09f),b=p(center+logoWidth*0.5f,height*0.09f+logoWidth*0.5f);
        if (auto* texture=m_logo.GetShaderResourceView()) draw->AddImage(reinterpret_cast<ImTextureID>(texture),a,b);
        else draw->AddText(ImGui::GetFont(),38*scale,a,IM_COL32(235,207,136,255),"Lore-of-Last");
        const char* names[]={Text(u8"ゲーム開始"),Text(u8"操作説明"),Text(u8"設定"),Text(u8"終了")};
        const ImVec2 mouseDelta=ImGui::GetIO().MouseDelta;
        if (foreground && (mouseDelta.x!=0 || mouseDelta.y!=0)) m_keyboardSelection=false;
        if (foreground && m_startFade<0)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) { m_selected=(m_selected+1)%4; m_keyboardSelection=true; }
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) { m_selected=(m_selected+3)%4; m_keyboardSelection=true; }
        }
        m_hovered=-1;
        ImGui::BeginDisabled(m_startFade>=0);
        for (int i=0;i<4;++i)
        {
            const ImVec2 low=p(center-165*scale,height*0.49f+i*70*scale),high=ImVec2(low.x+330*scale,low.y+55*scale);
            ImGui::SetCursorScreenPos(low); ImGui::PushID(i);
            if (ImGui::InvisibleButton("menu",ImVec2(330*scale,55*scale))) m_action=static_cast<Action>(i+1);
            const bool pressed=ImGui::IsItemActive();
            if (ImGui::IsItemHovered())
            {
                m_hovered=i;
                const auto delta=ImGui::GetIO().MouseDelta;
                if (!m_keyboardSelection && (delta.x!=0 || delta.y!=0)) m_selected=i;
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            ImGui::PopID();
            const float highlight=m_highlights[i];
            const ImVec2 innerLow(low.x+6*scale,low.y+5*scale),innerHigh(high.x-6*scale,high.y-5*scale);
            const auto inside=ButtonShape(innerLow,innerHigh,7*scale);
            /** @details （詳細）塗りも輪郭も八角形に統一し、元の四角い強調線は使わない。 */
            draw->AddConvexPolyFilled(inside.data(),8,IM_COL32(static_cast<int>(15+highlight*15),static_cast<int>(21+highlight*13),17,pressed ? 250 : 235));
            DrawButtonLight(draw,innerLow,innerHigh,inside,m_buttonEffectTime[i],highlight*(pressed ? 0.5f : 1),scale,
                m_settings.buttonLightSpeed,m_settings.buttonLightOpacity,m_settings.buttonLightPause);
            const float frameGlow=highlight*m_settings.buttonGlow;
            if (frameGlow>0.01f)
            {
                const auto outline=ButtonShape(ImVec2(low.x+2*scale,low.y+2*scale),ImVec2(high.x-2*scale,high.y-2*scale),10*scale);
                for (int layer=3;layer>=0;--layer)
                    draw->AddPolyline(outline.data(),8,IM_COL32(255,212,115,static_cast<int>(frameGlow*(layer==0 ? 115 : 13))),
                        ImDrawFlags_Closed,(layer==0 ? 1.2f : 2+layer*2.0f)*scale);
            }
            /** @details （詳細）透明余白をUVで除き、文字なし枠の見える部分とクリック範囲をそろえる。
             * 通常画像を共通にして色で強調するため、ホバー時も形や位置が変わらない。 */
            if (auto* frame=m_buttonFrame.GetShaderResourceView())
            {
                const float tint=(std::min)(1.0f,frameGlow);
                draw->AddImage(reinterpret_cast<ImTextureID>(frame),low,high,ImVec2(80.f/2172,190.f/724),ImVec2(2092.f/2172,530.f/724),
                    IM_COL32(static_cast<int>(215+40*tint),static_cast<int>(209+43*tint),static_cast<int>(185+50*tint),255));
            }
            const float fontSize=24*scale;
            const ImVec2 textSize=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,names[i]);
            const ImVec2 textPosition((low.x+high.x-textSize.x)*0.5f,(low.y+high.y-textSize.y)*0.5f-1*scale);
            draw->AddText(ImGui::GetFont(),fontSize,ImVec2(textPosition.x+scale,textPosition.y+scale),IM_COL32(3,7,4,220),names[i]);
            draw->AddText(ImGui::GetFont(),fontSize,textPosition,
                IM_COL32(static_cast<int>(220+highlight*35),static_cast<int>(213+highlight*36),static_cast<int>(184+highlight*43),255),names[i]);
        }
        ImGui::EndDisabled();
        if (foreground && m_startFade<0 && ImGui::IsKeyPressed(ImGuiKey_Enter,false)) m_action=static_cast<Action>(m_selected+1);
        draw->AddText(ImGui::GetFont(),12*scale,p(30*scale,height-28*scale),IM_COL32(187,181,158,200),Text(u8"マウスで選択 / ↑↓・Enterで決定"));
    }
    else
    {
        draw->AddRectFilled(origin,p(width,height),IM_COL32(3,8,5,120));
        /** @details （詳細）敵選択だけ横幅と高さを広げ、4枚のカードと下部ボタンをスクロールせず確認できる余白を確保する。 */
        const float panelWidth=m_page==Page::EnemySelection ? 840.0f : 720.0f;
        const float panelHeight=m_page==Page::EnemySelection ? 580.0f : 540.0f;
        const ImVec2 low=p(width*0.5f-panelWidth*0.5f*scale,height*0.5f-panelHeight*0.5f*scale),size(panelWidth*scale,panelHeight*scale);
        draw->AddRectFilled(low,ImVec2(low.x+size.x,low.y+size.y),IM_COL32(15,23,17,245),8*scale);
        draw->AddRect(low,ImVec2(low.x+size.x,low.y+size.y),IM_COL32(177,143,72,255),8*scale,0,2*scale);
        ImGui::SetCursorScreenPos(ImVec2(low.x+28*scale,low.y+24*scale));
        ImGui::BeginChild("TitleCard",ImVec2(size.x-56*scale,size.y-48*scale),false);
        ImGui::TextColored(ImVec4(0.9f,0.77f,0.45f,1),"%s",m_page==Page::EnemySelection ? Text(u8"対戦相手を選択") :
            m_page==Page::Help ? Text(u8"操作説明") : Text(u8"タイトル画面の設定"));
        ImGui::Separator();
        ImGui::BeginDisabled(m_startFade>=0);
        if (m_page==Page::EnemySelection) DrawOpponentSelection(scale,foreground);
        else if (m_page==Page::Help)
        {
            ImGui::TextWrapped(Text(u8"1対1で相手のHPを0にするか、資源を先に5個集めると勝利です。"));
            ImGui::Spacing();
            ImGui::TextUnformatted(ControlMode::Get()==ControlMode::Mode::Easy ?
                Text(u8"右クリック：移動 / 敵・資源を指定して攻撃\n左クリック：アタックムーブ / 対象を指定して攻撃\nS：停止　ホイール：ズーム\nカメラはプレイヤーを追従し、射程を常に表示します。") :
                Text(u8"右クリック：移動 / 敵・資源を指定して攻撃\nA → 左クリック：アタックムーブ\nS：停止　画面端：カメラ移動\nホイール：ズーム　Space：カメラを戻す"));
            ImGui::Spacing();
            ImGui::TextWrapped(Text(u8"Qを押して照準し、離すと牽制攻撃を放ちます。相手の攻撃を避けた後や、資源を狙う隙に攻めましょう。"));
            ImGui::TextWrapped(Text(u8"敵陣に長く留まるとダメージを受けます。相手との距離に気をつけましょう。"));
        }
        else
        {
            /** @details （詳細）操作方式は本編と共通の設定へ即時保存し、タイトル演出の設定とは独立させる。 */
            ImGui::TextUnformatted(Text(u8"1対1の操作"));
            int mode=static_cast<int>(ControlMode::Get());
            const char* modes[]={Text(u8"簡単操作"),Text(u8"通常操作")};
            if (ImGui::Combo(Text(u8"操作方式"),&mode,modes,IM_ARRAYSIZE(modes))) ControlMode::Set(static_cast<ControlMode::Mode>(mode));
            if (ControlMode::saveFailed) ImGui::TextUnformatted(Text(u8"操作方式を保存できませんでした。"));
            ImGui::TextWrapped(Text(u8"選択するとすぐに保存され、次回起動時にも適用されます。"));
            ImGui::Separator();
            ImGui::Checkbox(Text(u8"ゆっくりしたカメラ移動"),&m_settings.cameraMotion);
            ImGui::Checkbox(Text(u8"森を漂う光の粒"),&m_settings.particles);
            ImGui::Checkbox(Text(u8"薄い霧"),&m_settings.mist);
            ImGui::SliderFloat(Text(u8"背景の明るさ"),&m_settings.brightness,0.35f,1.2f,"%.2f");
            ImGui::SliderFloat(Text(u8"霧の濃さ"),&m_settings.mistOpacity,0,1,"%.2f");
            ImGui::Separator();
            ImGui::TextUnformatted(Text(u8"ボタンの選択演出"));
            ImGui::SliderFloat(Text(u8"枠の発光の強さ"),&m_settings.buttonGlow,0,2,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"内側を流れる光の速さ"),&m_settings.buttonLightSpeed,0.25f,3,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"内側を流れる光の濃さ"),&m_settings.buttonLightOpacity,0,3,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"光が流れ終わってからの間隔"),&m_settings.buttonLightPause,0,10,"%.2f 秒");
            ImGui::Text(Text(u8"通過時間 %.2f 秒 / 流れ始めから次まで %.2f 秒"),
                1.15f/m_settings.buttonLightSpeed,1.15f/m_settings.buttonLightSpeed+m_settings.buttonLightPause);
            if (ImGui::Button(Text(u8"設定を保存"))) SaveSettings();
            ImGui::SameLine(); if (ImGui::Button(Text(u8"初期値に戻す"))) m_settings={};
            if (m_saveFailed) ImGui::TextUnformatted(Text(u8"設定を保存できませんでした。"));
            ImGui::TextWrapped(Text(u8"ボタンなどの演出設定はタイトル画面だけに適用されます。操作方式は1対1でも共通です。"));
        }
        ImGui::Spacing(); ImGui::Separator();
        const bool back=m_page==Page::EnemySelection ?
            GoldSelectionButton(Text(u8"タイトルに戻る"),ImVec2(180*scale,36*scale),scale) :
            ImGui::Button(Text(u8"タイトルに戻る"),ImVec2(180*scale,36*scale));
        if (m_startFade<0 && (back || (foreground && ImGui::IsKeyPressed(ImGuiKey_Escape,false)))) m_page=Page::Menu;
        ImGui::EndDisabled();
        ImGui::EndChild();
    }
    ImGui::End();
    if (m_startFade>=0)
    {
        /** @details （詳細）完全な暗転と案内を描いた次の更新でロードを開始し、タイトルの連打や半端な画面を持ち越さない。 */
        auto* foregroundDraw=ImGui::GetForegroundDrawList();
        const float alpha=(std::clamp)(m_startFade/0.45f,0.0f,1.0f);
        foregroundDraw->AddRectFilled(origin,p(width,height),IM_COL32(3,8,5,static_cast<int>(255*alpha)));
        if (alpha>=1)
        {
            const char* loading=Text(u8"対戦を準備しています…");
            const ImVec2 textSize=ImGui::CalcTextSize(loading);
            foregroundDraw->AddText(p((width-textSize.x)*0.5f,height*0.8f),IM_COL32(235,216,166,255),loading);
            m_loadingPresented=true;
        }
    }
}
