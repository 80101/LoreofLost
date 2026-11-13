#include "TitleScene.h"
#include "../system/imgui/imgui.h"
#include "../Application.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>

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
        const ImVec2 low=p(width*0.5f-360*scale,height*0.5f-270*scale),size(720*scale,540*scale);
        draw->AddRectFilled(low,ImVec2(low.x+size.x,low.y+size.y),IM_COL32(15,23,17,245),8*scale);
        draw->AddRect(low,ImVec2(low.x+size.x,low.y+size.y),IM_COL32(177,143,72,255),8*scale,0,2*scale);
        ImGui::SetCursorScreenPos(ImVec2(low.x+28*scale,low.y+24*scale));
        ImGui::BeginChild("TitleCard",ImVec2(size.x-56*scale,size.y-48*scale),false);
        ImGui::TextColored(ImVec4(0.9f,0.77f,0.45f,1),"%s",m_page==Page::Help ? Text(u8"操作説明") : m_page==Page::TutorialChoice ? Text(u8"チュートリアル") : Text(u8"タイトル画面の設定"));
        ImGui::Separator();
        if (m_page==Page::Help)
        {
            ImGui::TextWrapped(Text(u8"探索して守備敵と戦い、タワーとネクサスを破壊しよう。守備敵への攻撃が命中するか攻撃を受けると、1対1へ移ります。"));
            ImGui::Spacing();
            ImGui::TextUnformatted(Text(u8"右クリック：移動 / 敵・建造物を指定して通常攻撃\nA → 左クリック：アタックムーブ\nS：停止\n画面端：カメラ移動 / ホイール：ズーム\nSpace：プレイヤーへカメラを戻す\nミニマップ：左クリック・ドラッグでカメラ移動 / 右クリックで移動"));
            ImGui::Spacing();
            ImGui::TextWrapped(Text(u8"1対1ではQを押して照準、離して牽制攻撃。探索中はQを使いません。相手の攻撃を避けた後や、資源を狙う隙に攻めるのが有効です。"));
            ImGui::TextWrapped(Text(u8"1対1は相手のHPを0にするか、資源を規定数集めると勝利。敵陣への長居はダメージを受けます。勝利後は残りHPを引き継ぎ、探索の開始地点で回復できます。"));
        }
        else if (m_page==Page::TutorialChoice)
        {
            /** @details （詳細）案内の有無は今回の開始時に選び、操作説明は独立して残す。 */
            ImGui::TextWrapped(Text(u8"探索の移動・攻撃と、最初の対戦の勝利条件を案内します。途中でもスキップできます。"));
            ImGui::Spacing();
            if (foreground && m_startFade<0 && (ImGui::IsKeyPressed(ImGuiKey_UpArrow,false) || ImGui::IsKeyPressed(ImGuiKey_DownArrow,false))) m_tutorialChoice=1-m_tutorialChoice;
            const bool enter=foreground && m_startFade<0 && ImGui::IsKeyPressed(ImGuiKey_Enter,false);
            ImGui::BeginDisabled(m_startFade>=0);
            for (int i=0;i<2;++i)
            {
                ImGui::PushID(i);
                const bool chosen=ImGui::Button(i==0 ? Text(u8"案内ありで始める") : Text(u8"案内なしで始める"),ImVec2(260*scale,40*scale));
                if (chosen || (enter && m_tutorialChoice==i)) { m_tutorialEnabled=(i==0); m_startFade=0; }
                const ImVec2 delta=ImGui::GetIO().MouseDelta;
                if (ImGui::IsItemHovered() && (delta.x!=0 || delta.y!=0)) m_tutorialChoice=i;
                /** @details （詳細）選択されていない行にも同じ高さを確保し、ボタンの位置を固定する。
                 * 選択中の矢印だけを小さく動かして、現在の選択を示す。 */
                if (m_tutorialChoice==i)
                {
                    ImGui::SameLine();
                    const ImVec2 marker=ImGui::GetCursorScreenPos();
                    ImGui::GetWindowDrawList()->AddText(ImVec2(marker.x+std::sin(m_time*3.0f)*3.0f*scale,marker.y),IM_COL32(243,210,134,255),Text(u8"◀ 選択中"));
                    ImGui::Dummy(ImGui::CalcTextSize(Text(u8"◀ 選択中")));
                }
                ImGui::PopID();
            }
            ImGui::EndDisabled();
        }
        else
        {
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
            ImGui::TextWrapped(Text(u8"ここではタイトル画面の演出だけを調整します。ゲーム本編の対戦・フィールド設定は変更しません。"));
        }
        ImGui::Spacing(); ImGui::Separator();
        if (ImGui::Button(Text(u8"タイトルに戻る"),ImVec2(180*scale,36*scale)) || (foreground && ImGui::IsKeyPressed(ImGuiKey_Escape,false))) m_page=Page::Menu;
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
            const char* loading=Text(u8"フィールドを準備しています…");
            const ImVec2 textSize=ImGui::CalcTextSize(loading);
            foregroundDraw->AddText(p((width-textSize.x)*0.5f,height*0.8f),IM_COL32(235,216,166,255),loading);
            m_loadingPresented=true;
        }
    }
}
