/** @file
 * @brief （概要）タイトル・敵選択の本番表示とタイトル用の調整画面。
 */
#include "../gameplay/session/GameSession.h"
#include "TitleScene.h"
#include "../settings/ControlMode.h"
#include "../system/imgui/imgui.h"
#include "../Application.h"
#include "../ui/common/ForestUi.h"
#include "../settings/MenuLightSettings.h"
#include "../system/audio/MenuAudio.h"
#include "../settings/GlobalAudioSettings.h"
#include "../system/scene/SceneManager.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>
#include <string>

namespace
{
    /** @brief （概要）全回転の時間内へ収めた加速・減速区間。単位は秒。 */
    struct IconSpinTiming { float duration,acceleration,deceleration; };

    /** @brief （概要）加速と減速の合計が全体時間を超える場合だけ、両者の比率を保って縮める。
     * @param duration （引数）一回転時間×回数。正の秒数。
     * @param acceleration （引数）開始の加速秒数。0なら省略。
     * @param deceleration （引数）終了の減速秒数。0なら省略。 */
    IconSpinTiming MakeIconSpinTiming(float duration,float acceleration,float deceleration)
    {
        const float sum=acceleration+deceleration;
        const float scale=sum>duration ? duration/sum : 1.0f;
        return {duration,acceleration*scale,deceleration*scale};
    }

    /** @brief （概要）速度の積分から回転進捗を求め、指定した加速・等速・減速を連続につなぐ。
     * @param time （引数）クリック開始からの秒数。
     * @param timing （引数）全体時間に収めた加速・減速区間。
     * @param strength （引数）等速との補間強度。0は等速、1は区間指定を完全適用。
     * @return （戻り値）0～1の回転進捗。加減速を非対称にしても始点0と終点1は変わらない。
     * @details （詳細）各ランプの速度をsmoothstepで変化させ、積分値u^3-u^4/2を使う。
     * 全速度面積で正規化し、回転数と全体時間を維持する。0秒の区間では除算しない。 */
    float IconSpinProgress(float time,const IconSpinTiming& timing,float strength)
    {
        const float t=std::clamp(time,0.0f,timing.duration);
        const float area=timing.duration-(timing.acceleration+timing.deceleration)*0.5f;
        const auto integral=[](float u){return u*u*u*(1.0f-u*0.5f);};
        float curved;
        if(timing.acceleration>0 && t<timing.acceleration)
            curved=timing.acceleration*integral(t/timing.acceleration)/area;
        else if(timing.deceleration>0 && t>timing.duration-timing.deceleration)
            curved=1.0f-timing.deceleration*integral((timing.duration-t)/timing.deceleration)/area;
        else curved=(t-timing.acceleration*0.5f)/area;
        const float linear=t/timing.duration;
        return std::clamp(linear+(curved-linear)*strength,0.0f,1.0f);
    }

    /** @brief （概要）画像の一部分を中心基準で回転させ、縦横比を保って描画する。
     * @param texture （引数）描画する透過画像。
     * @param center （引数）画面上の回転中心。
     * @param halfSize （引数）表示する幅と高さの半分。
     * @param angle （引数）時計回りの回転角度。単位はラジアン。
     * @param uvLow （引数）切り出す画像範囲の左上UV。
     * @param uvHigh （引数）切り出す画像範囲の右下UV。
     * @param tint （引数）画像に掛ける色と不透明度。 */
    void DrawRotatedImage(CTexture& texture,ImVec2 center,ImVec2 halfSize,float angle,
        ImVec2 uvLow,ImVec2 uvHigh,ImU32 tint=IM_COL32_WHITE)
    {
        auto* resource=texture.GetShaderResourceView();
        if (!resource) return;
        const float c=std::cos(angle),s=std::sin(angle);
        const auto point=[&](float x,float y) { return ImVec2(center.x+x*c-y*s,center.y+x*s+y*c); };
        ImGui::GetWindowDrawList()->AddImageQuad(reinterpret_cast<ImTextureID>(resource),
            point(-halfSize.x,-halfSize.y),point(halfSize.x,-halfSize.y),
            point(halfSize.x,halfSize.y),point(-halfSize.x,halfSize.y),
            uvLow,ImVec2(uvHigh.x,uvLow.y),uvHigh,ImVec2(uvLow.x,uvHigh.y),tint);
    }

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

void TitleScene::DrawOpponentSelection(float scale,bool foreground)
{
    const char* names[]={Text(u8"追撃型"),Text(u8"資源型"),Text(u8"迎撃型"),Text(u8"ランダム")};
    const char* roles[]={Text(u8"追い詰める"),Text(u8"資源を奪う"),Text(u8"隙に反撃する"),Text(u8"3タイプから抽選")};
    const char* descriptions[]={Text(u8"距離を詰め、逃げる相手を追います。"),Text(u8"資源の獲得を重視します。"),Text(u8"間合いを保ち、攻撃の隙に反撃します。")};
    const char* hints[]={Text(u8"追わせて攻撃の空振りを狙う。"),Text(u8"資源を取る隙を攻める。"),Text(u8"反撃を誘い、待ち時間に攻める。")};
    const ImVec2 origin=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x,gap=16*scale,cardWidth=(width-3*gap)/4;
    /** @details （詳細）画像内の金枠の縦横比に合わせてカード高さを求め、クリック範囲も同じ矩形を使う。 */
    const float cardHeight=cardWidth*1372.0f/920.0f,cardTop=14*scale,cardBottom=cardTop+cardHeight;
    auto* draw=ImGui::GetWindowDrawList();
    const bool spinning=m_drawState==DrawState::Spinning;
    const bool enter=foreground && m_startFade<0 && ImGui::IsKeyPressed(ImGuiKey_Enter,false);
    bool cardEnterHandled=false;
    /** @details （詳細）登場演出中でも新しい操作を優先する。クリックや決定キーで残りの登場を完了し、選択を待たせない。 */
    if(m_selectionPresented && foreground && m_startFade<0 &&
        (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsKeyPressed(ImGuiKey_Enter,false) ||
         ImGui::IsKeyPressed(ImGuiKey_LeftArrow,false) || ImGui::IsKeyPressed(ImGuiKey_RightArrow,false)))
        m_selectionIntroTime=(std::max)(m_selectionIntroTime,0.50f);
    /** @details （詳細）左右キーは移動先だけを変え、Enterでカードを確定する。移動先も未指定のEnterでは何も開始しない。 */
    if (foreground && m_startFade<0 && !spinning) {
        const int previousFocus=m_enemyFocus;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) m_enemyFocus=m_enemyFocus<0 ? 0 : (m_enemyFocus+1)%4;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) m_enemyFocus=m_enemyFocus<0 ? 3 : (m_enemyFocus+3)%4;
        if (previousFocus!=m_enemyFocus) MenuAudio::Request(MenuAudio::Cue::Hover);
        if (enter && m_enemyFocus>=0 && m_enemyFocus!=m_enemyChoice) {
            cardEnterHandled=true;
            if (m_enemyFocus==3) m_action=Action::RollOpponent;
            else {
                MenuAudio::Request(MenuAudio::Cue::CardSelect);
                m_enemyChoice=m_enemyFocus; m_drawResult=m_enemyFocus;
                m_drawState=DrawState::None; m_selectionEffectKey=-999;
            }
        }
    }
    std::array<bool,4> hovered{};
    ImGui::BeginDisabled(spinning);
    for (int i=0;i<4;++i) {
        ImGui::PushID(i);
        const float entrance=ForestUi::Reveal(m_selectionIntroTime,i*0.07f,0.28f);
        const float lift=14*scale*(1-entrance);
        ImGui::SetCursorScreenPos(ImVec2(origin.x+i*(cardWidth+gap),origin.y+cardTop+lift));
        ImGui::BeginDisabled(entrance<0.05f);
        if (ImGui::InvisibleButton("opponent-card",ImVec2(cardWidth,cardHeight))) {
            m_enemyFocus=i;
            if (i==3) m_action=Action::RollOpponent;
            else {
                if (m_enemyChoice!=i || m_drawState!=DrawState::None) MenuAudio::Request(MenuAudio::Cue::CardSelect);
                m_enemyChoice=i; m_drawResult=i; m_drawState=DrawState::None; m_selectionEffectKey=-999;
            }
        }
        MenuAudio::HoverItem();
        hovered[i]=ImGui::IsItemHovered();
        if (hovered[i]) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    const bool result=m_drawState==DrawState::Result;
    /** @details （詳細）確定したカードが変わった時だけ光とチェックを再生する。抽選中の一時的な点灯やホバーでは再生しない。 */
    const int effectKey=spinning ? -1 : m_drawResult;
    if(m_selectionEffectKey!=effectKey) { m_selectionEffectKey=effectKey; m_selectionEffectTime=0; }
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

    for (int i=0;i<4;++i) {
        /** @details （詳細）左から0.07秒ずつずらして浮き上がり、最後のカードも約0.49秒で表示を完了する。 */
        const float entrance=ForestUi::Reveal(m_selectionIntroTime,i*0.07f,0.28f);
        const float lift=14*scale*(1-entrance);
        const bool selected=i==lit;
        const bool confirmed=selected && !spinning;
        const float grow=selected && result ? 1+0.035f*reveal+0.02f*pulse : 1.0f;
        const float x=origin.x+i*(cardWidth+gap)+cardWidth*0.5f,y=origin.y+cardTop+cardHeight*0.5f+lift;
        const ImVec2 low(x-cardWidth*0.5f*grow,y-cardHeight*0.5f*grow),high(x+cardWidth*0.5f*grow,y+cardHeight*0.5f*grow);
        /** @details （詳細）画像の約95画素の斜め角を切り出し幅904画素から換算し、光の軌道を可視の金枠へ合わせる。 */
        const float cardCut=cardWidth*grow*(95.0f/904.0f);
        const auto outline=ButtonShape(low,high,cardCut);
        /** @details （詳細）金枠と葉飾りはカード画像を使用する。ホバーは弱い色補正だけ、選択・抽選の点灯だけに発光を加える。 */
        const int alpha=static_cast<int>((result && !selected ? 175 : 255)*entrance);
        const int brightness=selected ? 255 : hovered[i] ? 240 : 215;
        /** @details （詳細）細枠画像で生じた余白の差だけをUVで補正し、カードの配置とクリック範囲は維持する。 */
        ForestUi::Image(m_enemyCard,low,high,{60.f/1024,92.f/1536},{964.f/1024,1444.f/1536},IM_COL32(brightness,brightness,brightness,alpha));
        /** @details （詳細）キー操作の移動先は細い明色の線だけで示し、確定済みの金色発光やチェックと区別する。 */
        if (!spinning && m_enemyFocus==i && !selected)
            draw->AddPolyline(outline.data(),8,IM_COL32(222,232,212,static_cast<int>(190*entrance)),ImDrawFlags_Closed,1.5f*scale);
        if (selected) {
            for (int layer=3;layer>0;--layer)
                draw->AddPolyline(outline.data(),8,IM_COL32(255,212,115,static_cast<int>((18+24*pulse)*entrance)),ImDrawFlags_Closed,(2+layer*2)*scale);
        }
        if(confirmed) {
            /** @details （詳細）選択直後の一周の後は休止を入れ、弱い光だけを繰り返す。抽選中と未選択カードは再生しない。 */
            const auto light=MenuLightSettings::Evaluate(m_selectionEffectTime,0.65f,MenuLightSettings::Get().card);
            ForestUi::PerimeterLight(low,high,cardCut,light.progress,entrance*light.opacity,scale);
        }
        /** @details （詳細）2×2の画像から役割アイコンだけを取り出す。カード枠と独立させ、絵柄を変形させない。 */
        const float iconSize=cardWidth*0.70f;
        const float u=(i%2)*0.5f,v=(i/2)*0.5f;
        ForestUi::Image(m_enemyIcons,{x-iconSize*0.5f,low.y+60*scale},{x+iconSize*0.5f,low.y+60*scale+iconSize},{u,v},{u+0.5f,v+0.5f},IM_COL32(255,255,255,alpha));
        centered(names[i],x,low.y+23*scale,23*grow,IM_COL32(247,221,158,alpha));
        centered(i==3 && result ? Text(u8"クリックで再抽選") : roles[i],x,high.y-77*scale,14,IM_COL32(211,200,168,alpha));
        if (confirmed) {
            /** @details （詳細）チェック入りのバッジ画像と選択中文字を重ね、ホバーだけではこの印を出さない。 */
            /** @details （詳細）バッジの弾みは選択直後だけに保ち、定期的な光の周期では再開しない。 */
            const float badgeTime=static_cast<float>((std::min)(m_selectionEffectTime,2.0));
            const float badgeScale=0.85f+0.15f*ForestUi::Reveal(badgeTime,0,0.10f)+0.12f*ForestUi::Pulse(badgeTime,0,0.32f);
            const float badgeAlpha=entrance*ForestUi::Reveal(badgeTime,0,0.10f);
            const float badgeY=high.y-35*scale;
            const ImVec2 badgeLow(x-65*scale*badgeScale,badgeY-14*scale*badgeScale),badgeHigh(x+65*scale*badgeScale,badgeY+14*scale*badgeScale);
            ForestUi::Image(m_selectedBadge,badgeLow,badgeHigh,{80.f/2172,168.f/724},{2092.f/2172,556.f/724},ForestUi::Opacity(IM_COL32_WHITE,badgeAlpha));
            ForestUi::Text(Text(u8"選択中"),{x+17*scale*badgeScale,badgeY},15*scale*badgeScale,ForestUi::Opacity(IM_COL32(246,222,159,255),badgeAlpha),75*scale*badgeScale);
        }
    }
    const bool hasOpponent=!spinning && m_drawResult>=0 && m_drawResult<3;
    const int descriptionKey=spinning ? -2 : hasOpponent ? m_drawResult : -1;
    /** @details （詳細）説明内容が変わった時だけフェードを先頭へ戻す。ホバーでは説明も不透明度も変更しない。 */
    if(m_descriptionKey!=descriptionKey) { m_descriptionKey=descriptionKey; m_descriptionFade=0; }
    const int textAlpha=static_cast<int>(255*m_descriptionFade);
    const float descriptionWidth=(std::min)(600*scale,width-16*scale);
    const float descriptionHeight=descriptionWidth*334.0f/1984.0f;
    const ImVec2 descriptionLow(origin.x+(width-descriptionWidth)*0.5f,origin.y+cardBottom+18*scale);
    const ImVec2 descriptionHigh(descriptionLow.x+descriptionWidth,descriptionLow.y+descriptionHeight);
    /** @details （詳細）暗い背景の一枚のパネルへ説明をまとめ、画像内の区切り線の上下へ本文とヒントを分ける。 */
    ForestUi::Image(m_selectionDescription,descriptionLow,descriptionHigh,{94.f/2172,190.f/724},{2078.f/2172,524.f/724});
    const float centerX=origin.x+width*0.5f;
    const float textLift=4*scale*(1-m_descriptionFade);
    const float nameY=descriptionLow.y+descriptionHeight*0.22f+textLift;
    const float bodyY=descriptionLow.y+descriptionHeight*0.45f+textLift;
    const float hintY=descriptionLow.y+descriptionHeight*0.82f+textLift;
    if (hasOpponent) {
        const std::string selected=std::string(Text(u8"対戦相手："))+names[m_drawResult];
        ForestUi::Text(selected.c_str(),{centerX,nameY},25*scale,IM_COL32(247,221,158,textAlpha),descriptionWidth-56*scale);
        ForestUi::Text(descriptions[m_drawResult],{centerX,bodyY},18*scale,IM_COL32(232,226,207,textAlpha),descriptionWidth-56*scale);
        /** @details （詳細）ヒントの見出しだけを金色にし、本文をアイボリーで表示する。組全体を中央へ置き、長い場合だけ縮小する。 */
        const char* label=Text(u8"攻略のヒント：");
        auto* font=ImGui::GetFont();
        float hintSize=16*scale;
        ImVec2 labelSize=font->CalcTextSizeA(hintSize,FLT_MAX,0,label);
        ImVec2 bodySize=font->CalcTextSizeA(hintSize,FLT_MAX,0,hints[m_drawResult]);
        const float available=descriptionWidth-56*scale;
        if(labelSize.x+bodySize.x>available) {
            hintSize*=available/(labelSize.x+bodySize.x);
            labelSize=font->CalcTextSizeA(hintSize,FLT_MAX,0,label);
            bodySize=font->CalcTextSizeA(hintSize,FLT_MAX,0,hints[m_drawResult]);
        }
        const float left=centerX-(labelSize.x+bodySize.x)*0.5f;
        draw->AddText(font,hintSize,{left,hintY-labelSize.y*0.5f},IM_COL32(225,194,121,textAlpha),label);
        draw->AddText(font,hintSize,{left+labelSize.x,hintY-bodySize.y*0.5f},IM_COL32(232,226,207,textAlpha),hints[m_drawResult]);
    } else if (spinning || m_enemyChoice==3) {
        ForestUi::Text(spinning ? Text(u8"対戦相手を抽選しています") : Text(u8"ランダムで対戦相手を選ぶ"),{centerX,nameY},23*scale,IM_COL32(247,221,158,textAlpha),descriptionWidth-56*scale);
        ForestUi::Text(spinning ? Text(u8"光が止まったカードが対戦相手です。") : Text(u8"ランダムを押すと3タイプから抽選します。"),{centerX,bodyY},18*scale,IM_COL32(232,226,207,textAlpha),descriptionWidth-56*scale);
        ForestUi::Text(spinning ? Text(u8"クリック / Enterで結果までスキップ") : Text(u8"抽選結果を確認してから対戦へ進めます。"),{centerX,hintY},16*scale,IM_COL32(225,194,121,textAlpha),descriptionWidth-56*scale);
    } else {
        ForestUi::Text(Text(u8"対戦相手を選んでください"),{centerX,nameY},23*scale,IM_COL32(247,221,158,textAlpha),descriptionWidth-56*scale);
        ForestUi::Text(Text(u8"カードをクリック、または左右キーで移動してEnterで選択。"),{centerX,bodyY},18*scale,IM_COL32(232,226,207,textAlpha),descriptionWidth-56*scale);
        ForestUi::Text(Text(u8"ランダムのカードでは3タイプから抽選します。"),{centerX,hintY},16*scale,IM_COL32(225,194,121,textAlpha),descriptionWidth-56*scale);
    }
    const float buttonY=descriptionHigh.y+14*scale;
    ImGui::SetCursorScreenPos({origin.x+(width-260*scale)*0.5f,buttonY});
    if (spinning) {
        const bool skip=ForestUi::Button(m_buttonFrame,Text(u8"演出をスキップ"),ImVec2(260*scale,38*scale),scale);
        MenuAudio::HoverItem();
        if (m_drawPresented && foreground && (skip || ImGui::IsMouseClicked(ImGuiMouseButton_Left) || enter)) m_action=Action::SkipDraw;
    } else if (hasOpponent) {
        /** @details （詳細）ボタンに確定した相手名を入れ、ホバー先ではなく実際に対戦するタイプを伝える。 */
        const std::string startLabel=std::string(names[m_drawResult])+Text(u8"と対戦する");
        const bool proceed=ForestUi::Button(m_buttonFrame,startLabel.c_str(),ImVec2(260*scale,38*scale),scale);
        MenuAudio::HoverItem();
        if (!cardEnterHandled && (proceed || enter)) m_action=Action::ConfirmOpponent;
    } else if (m_enemyChoice==3) {
        const bool roll=ForestUi::Button(m_buttonFrame,Text(u8"ランダムで選ぶ"),ImVec2(260*scale,38*scale),scale);
        MenuAudio::HoverItem();
        if (!cardEnterHandled && (roll || enter)) m_action=Action::RollOpponent;
    } else {
        /** @details （詳細）未選択のままEnterを押しても、以前の相手や自動抽選で開始しない。 */
        ImGui::BeginDisabled();
        ForestUi::Button(m_buttonFrame,Text(u8"対戦相手を選択してください"),ImVec2(260*scale,38*scale),scale);
        ImGui::EndDisabled();
    }
    /** @details （詳細）敵選択は保存しないため、旧保存処理に対する失敗通知も表示しない。 */
    ImGui::SetCursorScreenPos({origin.x,buttonY+50*scale});
    ImGui::Dummy({0,0});
    m_drawPresented=true;
    m_selectionPresented=true;
}
/** @brief （概要）6種類の葉を16枚に分散し、揺れ・回転・薄い遠近差を付けて落とす。
 * @param scale （引数）画面サイズに合わせた表示倍率。
 * @details （詳細）画像は3列2行のUVで切り出す。出現と消滅を透過でなじませ、
 * 木の上部から地面付近まで落ちたら再出現する。既存の粒表示設定でまとめて切り替える。 */
void TitleScene::DrawTitleLeaves(float scale)
{
    if (!m_settings.leaves) return;
    const auto* viewport=ImGui::GetMainViewport();
    for (int i=0;i<m_settings.leafCount;++i)
    {
        const double duration=m_settings.leafFallSeconds+i%6;
        const double progress=m_titleEffectTime/duration+i*0.173;
        const float phase=static_cast<float>(progress-std::floor(progress));
        const float seed=static_cast<float>(i)+static_cast<float>(std::fmod(std::floor(progress),97.0))*7.0f;
        const float startX=0.08f+0.84f*(0.5f+0.5f*std::sin(seed*2.39996f));
        const float startY=0.02f+0.15f*(0.5f+0.5f*std::cos(seed*1.71f));
        const float sway=std::sin(phase*PI*24/m_settings.leafSwayPeriod+i)*m_settings.leafSwayAmplitude*scale;
        const ImVec2 center(viewport->Pos.x+viewport->Size.x*(startX+phase*m_settings.leafDrift)+sway,
            viewport->Pos.y+viewport->Size.y*(startY+phase*0.77f));
        const float opacity=(std::min)(1.0f,(std::min)(phase/0.12f,(1-phase)/0.2f));
        const float size=(14+i%4*3.0f)*scale*m_settings.leafSize;
        const float flutter=0.35f+0.65f*std::abs(std::cos(phase*PI*3+i));
        const int variant=i%6,col=variant%3,row=variant/3;
        DrawRotatedImage(m_leafTexture,center,{size*flutter*0.5f,size*1.5f*0.5f},
            i*0.7f+phase*PI*(i%2==0 ? 1.5f : -1.5f)*m_settings.leafRotationSpeed,
            {col/3.0f,row/2.0f},{(col+1)/3.0f,(row+1)/2.0f},
            IM_COL32(220,226,199,static_cast<int>(opacity*(120+i%4*20)*m_settings.leafOpacity)));
    }
}

/** @brief （概要）分離画像を元のロゴと同じ配置で描き、弓矢だけを浮遊・クリック回転させる。
 * @param scale （引数）画面サイズに合わせた表示倍率。
 * @param interactive （引数）クリックを受け付ける前面メニューの状態。
 * @details （詳細）浮遊振幅・周期と縦軸回転の時間は設定に従う。初期値は上下4px・約3.5秒周期、一回転0.8秒。
 * 透明な余白を除いた楕円でクリックを判定し、回転中は追加の回転を積み重ねない。 */
void TitleScene::DrawTitleLogo(float scale,bool interactive)
{
    const auto* viewport=ImGui::GetMainViewport();
    const float logoWidth=460*scale,ratio=logoWidth/1774.0f;
    const ImVec2 low(viewport->Pos.x+viewport->Size.x*0.22f-logoWidth*0.5f,
        viewport->Pos.y+viewport->Size.y*0.09f);
    auto* draw=ImGui::GetWindowDrawList();
    if (auto* texture=m_logo.GetShaderResourceView())
        draw->AddImage(reinterpret_cast<ImTextureID>(texture),low,{low.x+logoWidth,low.y+logoWidth*0.5f});
    else draw->AddText(ImGui::GetFont(),38*scale,low,IM_COL32(235,207,136,255),"Lore-of-Last");
    const ImVec2 center(low.x+887.0f*ratio,
        low.y+313.0f*ratio+static_cast<float>(std::sin(m_titleEffectTime*2*PI/m_settings.iconFloatPeriod))*(m_settings.iconFloat ? m_settings.iconFloatAmplitude : 0.0f)*scale);
    const ImVec2 halfSize(347.0f*ratio,303.0f*ratio);
    /** @details （詳細）全回転を一つの加減速曲線で進め、途中の一周ごとには停止しない。
     * 全体時間は一回転時間×回数。整数回転の終端と待機時は同じ正面になる。 */
    const float spinDuration=m_settings.iconSpinSeconds*m_settings.iconSpinCount;
    const auto timing=MakeIconSpinTiming(spinDuration,m_settings.iconSpinAcceleration,m_settings.iconSpinDeceleration);
    const float easedProgress=IconSpinProgress((std::max)(0.0f,m_iconSpinTime),timing,m_settings.iconSpinEasing);
    const float angle=2*PI*m_settings.iconSpinCount*easedProgress;
    /** @details （詳細）縮小版も元画像と同じ縦横比・余白配置なので、元の座標から求めた正規化UVを共用する。
     * 表示寸法と回転中心を保ち、画像の解像度変更でクリック範囲や固定ロゴとの位置関係を変えない。 */
    /** @details （詳細）縦軸回転を横幅×|cos(角度)|で表現し、高さと中心は変えない。
     * 裏向きはUVの左右だけを交換する。幅を正に保つことで頂点の並びが反転せず、裏面も安定して描画できる。
     * 真横のごく薄い状態は描かず、ほぼゼロ幅の矩形を送らない。クリック範囲は元の楕円を維持する。 */
    const float facing=std::cos(angle);
    const float halfWidth=halfSize.x*std::abs(facing);
    if (auto* resource=m_logoIcon.GetShaderResourceView(); resource && halfWidth>0.01f)
    {
        ImVec2 uvLow(540.f/1774,10.f/887),uvHigh(1234.f/1774,616.f/887);
        if (facing<0) std::swap(uvLow.x,uvHigh.x);
        draw->AddImage(reinterpret_cast<ImTextureID>(resource),
            {center.x-halfWidth,center.y-halfSize.y},{center.x+halfWidth,center.y+halfSize.y},uvLow,uvHigh);
    }
    if (!interactive || !m_logoIcon.GetShaderResourceView()) return;
    const ImVec2 mouse=ImGui::GetIO().MousePos;
    const float x=(mouse.x-center.x)/halfSize.x,y=(mouse.y-center.y)/halfSize.y;
    if (ImGui::IsWindowHovered() && x*x+y*y<=1)
    {
        if(m_settings.iconSpin) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (m_settings.iconSpin && m_iconSpinTime<0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) m_iconSpinRequested=true;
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
    DrawTitleLeaves(scale);
    const bool foreground=GetForegroundWindow()==Application::GetWindow() && !MenuLightSettings::debugOpen;
    /** @details （詳細）ページごとに初期ホバーを除外し、描画中に集めた操作から最後に1音だけ選ぶ。 */
    MenuAudio::BeginFrame(100+static_cast<int>(m_page),foreground && m_startFade<0);
    /** @details （詳細）初回表示と前面へ戻った直後は、OSが通知する位置差分を操作とみなさない。 */
    const bool menuInputActive=foreground && m_page==Page::Menu && m_startFade<0;
    const bool acceptMouseMotion=menuInputActive && m_menuInputWasActive;
    m_menuInputWasActive=menuInputActive;
    if (m_page==Page::Menu)
    {
        const float center=width*0.22f;
        DrawTitleLogo(scale,menuInputActive);
        const char* names[]={Text(u8"ゲーム開始"),Text(u8"操作説明／チュートリアル"),Text(u8"設定"),Text(u8"終了")};
        const ImVec2 mouseDelta=ImGui::GetIO().MouseDelta;
        if (acceptMouseMotion && (mouseDelta.x!=0 || mouseDelta.y!=0))
        {
            m_keyboardSelection=false;
            m_menuInteracted=true;
        }
        if (foreground && m_startFade<0)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) { m_selected=(m_selected+1)%4; m_keyboardSelection=true; m_menuInteracted=true; MenuAudio::Request(MenuAudio::Cue::Hover); }
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) { m_selected=(m_selected+3)%4; m_keyboardSelection=true; m_menuInteracted=true; MenuAudio::Request(MenuAudio::Cue::Hover); }
        }
        m_hovered=-1;
        ImGui::BeginDisabled(m_startFade>=0);
        for (int i=0;i<4;++i)
        {
            const ImVec2 low=p(center-165*scale,height*0.49f+i*70*scale),high=ImVec2(low.x+330*scale,low.y+55*scale);
            ImGui::SetCursorScreenPos(low); ImGui::PushID(i);
            if (ImGui::InvisibleButton("menu",ImVec2(330*scale,55*scale))) m_action=static_cast<Action>(i+1);
            MenuAudio::HoverItem();
            const bool pressed=ImGui::IsItemActive();
            /** @details （詳細）静止したカーソルでのクリックも明示操作とする。初期ホバーだけでは演出を開始しない。 */
            if (menuInputActive && pressed && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                m_selected=i; m_keyboardSelection=false; m_menuInteracted=true;
            }
            if (ImGui::IsItemHovered())
            {
                m_hovered=i;
                if (menuInputActive && m_menuInteracted && !m_keyboardSelection) m_selected=i;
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
            /** @brief （概要）長い操作説明・チュートリアルの名称も、左右の余白を保って中央に収める。
             * @details （詳細）通常の24pxを維持し、実測幅がボタン内幅を超える場合だけ縮小する。 */
            float fontSize=24*scale;
            const float labelWidth=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,names[i]).x;
            const float availableWidth=high.x-low.x-32*scale;
            if(labelWidth>availableWidth && labelWidth>0)fontSize*=availableWidth/labelWidth;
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
    else if(m_page==Page::PracticeChoice)
    {
        draw->AddRectFilled(origin,p(width,height),IM_COL32(3,8,5,120));
        const ImVec2 panel(origin.x+(width-1000*scale)*.5f,origin.y+(height-562*scale)*.5f);
        const int choice=m_gameMenuUi.DrawPracticeChoice(panel,scale);
        if(choice==1)m_action=Action::Practice;
        if(choice==2){GameSession::MarkPracticeOffered();GameSession::Practice().requested=false;OpenEnemySelection();}
        if(choice==3 || (foreground&&ImGui::IsKeyPressed(ImGuiKey_Escape,false))){m_page=Page::Menu;MenuAudio::Request(MenuAudio::Cue::Back);}
    }
    else if(m_page==Page::Help || m_page==Page::Settings)
    {
        draw->AddRectFilled(origin,p(width,height),IM_COL32(3,8,5,120));
        const ImVec2 panel(origin.x+(width-1000*scale)*.5f,origin.y+(height-562*scale)*.5f);
        if(m_gameMenuUi.DrawTitle(m_page==Page::Help,panel,scale) || (foreground && ImGui::IsKeyPressed(ImGuiKey_Escape,false))) {
            GlobalAudio::Save();m_page=Page::Menu;MenuAudio::Request(MenuAudio::Cue::Back);
        }
        if(m_gameMenuUi.TakePracticeRequest())m_action=Action::Practice;
    }
    else
    {
        draw->AddRectFilled(origin,p(width,height),IM_COL32(3,8,5,120));
        /** @details （詳細）敵選択だけ横幅と高さを広げ、4枚のカードと下部ボタンをスクロールせず確認できる余白を確保する。 */
        const float panelWidth=m_page==Page::EnemySelection ? 840.0f : 720.0f;
        const float panelHeight=m_page==Page::EnemySelection ? 660.0f : 540.0f;
        const ImVec2 low=p(width*0.5f-panelWidth*0.5f*scale,height*0.5f-panelHeight*0.5f*scale),size(panelWidth*scale,panelHeight*scale);
        if (m_page==Page::EnemySelection) {
            /** @details （詳細）四隅の葉は9分割画像で形を維持し、タイトルと同じ金属色のパネルへ統一する。 */
            ForestUi::Panel(m_selectionPanel,low,{low.x+size.x,low.y+size.y},75*scale);
        } else {
            draw->AddRectFilled(low,ImVec2(low.x+size.x,low.y+size.y),IM_COL32(15,23,17,245),8*scale);
            draw->AddRect(low,ImVec2(low.x+size.x,low.y+size.y),IM_COL32(177,143,72,255),8*scale,0,2*scale);
        }
        ImGui::SetCursorScreenPos(ImVec2(low.x+28*scale,low.y+24*scale));
        ImGui::BeginChild("TitleCard",ImVec2(size.x-56*scale,size.y-48*scale),false,
            m_page==Page::EnemySelection ? ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse : ImGuiWindowFlags_None);
        if(m_page==Page::EnemySelection) {
            /** @details （詳細）補助文を重ねず、見出しプレートの中へ選択・抽選の状態を一行で表示する。 */
            const ImVec2 cursor=ImGui::GetCursorScreenPos();
            const float headingWidth=400*scale,headingHeight=headingWidth*326.0f/1996.0f;
            const ImVec2 headingLow(low.x+(size.x-headingWidth)*0.5f,cursor.y-8*scale);
            ForestUi::Image(m_selectionHeading,headingLow,{headingLow.x+headingWidth,headingLow.y+headingHeight},{88.f/2172,196.f/724},{2084.f/2172,522.f/724});
            const char* heading=m_drawState==DrawState::Spinning ? Text(u8"対戦相手を抽選中…") : m_drawState==DrawState::Result ? Text(u8"対戦相手が決まりました") : Text(u8"対戦相手を選択");
            ForestUi::Text(heading,{low.x+size.x*0.5f,headingLow.y+headingHeight*0.5f},25*scale,IM_COL32(242,217,153,255),headingWidth-48*scale);
            ImGui::Dummy({0,65*scale});
        } else {
            ImGui::TextColored(ImVec4(0.9f,0.77f,0.45f,1),"%s",m_page==Page::Help ? Text(u8"操作説明／チュートリアル") : Text(u8"タイトル画面の設定"));
            ImGui::Separator();
        }
        ImGui::BeginDisabled(m_startFade>=0);
        if (m_page==Page::EnemySelection) DrawOpponentSelection(scale,foreground);
        ImGui::Spacing();
        if(m_page!=Page::EnemySelection) ImGui::Separator();
        const bool back=m_page==Page::EnemySelection ?
            ForestUi::Button(m_buttonFrame,Text(u8"タイトルに戻る"),ImVec2(180*scale,36*scale),scale) :
            ImGui::Button(Text(u8"タイトルに戻る"),ImVec2(180*scale,36*scale));
        MenuAudio::HoverItem();
        if (m_startFade<0 && (back || (foreground && ImGui::IsKeyPressed(ImGuiKey_Escape,false)))) {
            m_page=Page::Menu;
            MenuAudio::Request(MenuAudio::Cue::Back);
        }
        ImGui::EndDisabled();
        ImGui::EndChild();
    }
    /** @details （詳細）カード選択・決定・戻るを優先し、同じクリックでホバー音まで鳴らさない。 */
    if (m_action!=Action::None)
        MenuAudio::Request(m_action==Action::RollOpponent ? MenuAudio::Cue::CardSelect : MenuAudio::Cue::Confirm);
    MenuAudio::EndFrame();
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
    if(m_startFade<0 && m_action==Action::None) MenuLightSettings::DrawDebugWindow(false,[this]{DrawDeveloperSettings();});
}

/** @brief （概要）タイトル演出の既存調整をF2の開発用画面に保持し、プレイヤー用設定から分離する。 */
void TitleScene::DrawDeveloperSettings()
{
            ImGui::Checkbox(Text(u8"ゆっくりしたカメラ移動"),&m_settings.cameraMotion);
            ImGui::Checkbox(Text(u8"光の粒を表示"),&m_settings.particles);
            ImGui::Checkbox(Text(u8"薄い霧"),&m_settings.mist);
            ImGui::SliderFloat(Text(u8"背景の明るさ"),&m_settings.brightness,0.35f,1.2f,"%.2f");
            ImGui::SliderFloat(Text(u8"霧の濃さ"),&m_settings.mistOpacity,0,1,"%.2f");
            ImGui::Separator();
            /** @details （詳細）葉は光の粒から独立させる。初期値は既存の個体差・落下経路を保つ倍率1を使う。 */
            ImGui::TextUnformatted(Text(u8"森を舞う葉"));
            ImGui::Checkbox(Text(u8"葉を表示"),&m_settings.leaves);
            ImGui::SliderInt(Text(u8"葉の枚数"),&m_settings.leafCount,0,64);
            ImGui::SliderFloat(Text(u8"葉の大きさ"),&m_settings.leafSize,0.1f,4,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"葉の不透明度"),&m_settings.leafOpacity,0,1,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"葉の基準落下時間"),&m_settings.leafFallSeconds,2,60,"%.2f 秒");
            ImGui::SliderFloat(Text(u8"葉の横流れ（画面幅比）"),&m_settings.leafDrift,-0.5f,0.5f,"%.3f");
            ImGui::SliderFloat(Text(u8"葉の左右の揺れ幅"),&m_settings.leafSwayAmplitude,0,100,"%.1f px");
            ImGui::SliderFloat(Text(u8"葉の左右の揺れ周期（基準）"),&m_settings.leafSwayPeriod,0.5f,30,"%.2f 秒");
            ImGui::SliderFloat(Text(u8"葉の回転速度"),&m_settings.leafRotationSpeed,-4,4,"%.2f 倍");
            ImGui::TextWrapped(Text(u8"落下時間には葉ごとに0～5秒の差があります。揺れ周期は落下12秒の葉の基準値で、各葉の落下時間に比例します。横流れと回転速度は負値で方向が反転します。"));
            ImGui::Separator();
            ImGui::TextUnformatted(Text(u8"弓矢アイコン"));
            ImGui::Checkbox(Text(u8"弓矢アイコンの浮遊"),&m_settings.iconFloat);
            ImGui::SliderFloat(Text(u8"弓矢の浮遊振幅"),&m_settings.iconFloatAmplitude,0,30,"%.1f px");
            ImGui::SliderFloat(Text(u8"弓矢の浮遊周期"),&m_settings.iconFloatPeriod,0.5f,20,"%.2f 秒");
            if(ImGui::Checkbox(Text(u8"弓矢のクリック回転"),&m_settings.iconSpin) && !m_settings.iconSpin) {
                m_iconSpinTime=-1;m_iconSpinRequested=false;
            }
            ImGui::SliderFloat(Text(u8"弓矢の一回転時間"),&m_settings.iconSpinSeconds,0.1f,5,"%.2f 秒");
            if(ImGui::SliderInt(Text(u8"弓矢の回転回数（1クリック）"),&m_settings.iconSpinCount,1,10)) {
                m_iconSpinTime=-1;m_iconSpinRequested=false;
            }
            ImGui::Text(Text(u8"1クリックの回転時間：%.2f 秒"),m_settings.iconSpinSeconds*m_settings.iconSpinCount);
            bool timingChanged=ImGui::SliderFloat(Text(u8"弓矢の開始の加速時間"),&m_settings.iconSpinAcceleration,0,50,"%.2f 秒");
            timingChanged|=ImGui::SliderFloat(Text(u8"弓矢の終了の減速時間"),&m_settings.iconSpinDeceleration,0,50,"%.2f 秒");
            if(timingChanged){m_iconSpinTime=-1;m_iconSpinRequested=false;}
            const auto timing=MakeIconSpinTiming(m_settings.iconSpinSeconds*m_settings.iconSpinCount,
                m_settings.iconSpinAcceleration,m_settings.iconSpinDeceleration);
            ImGui::Text(Text(u8"適用時間：加速 %.2f 秒 / 等速 %.2f 秒 / 減速 %.2f 秒"),timing.acceleration,
                (std::max)(0.0f,timing.duration-timing.acceleration-timing.deceleration),timing.deceleration);
            if(ImGui::SliderFloat(Text(u8"弓矢の加速・減速の強さ（共通）"),&m_settings.iconSpinEasing,0,1,"%.2f")) {
                m_iconSpinTime=-1;m_iconSpinRequested=false;
            }
            ImGui::TextWrapped(Text(u8"加速・減速は個別の秒数です。合計が全体時間を超える場合は比率を保って縮めます。強さ0は等速で時間指定は効かず、1で完全に適用します。時間・強さ変更時は正面へ戻します。"));
            if(ImGui::Button(Text(u8"葉・弓矢の演出を初期値に戻す"))) {
                const Settings defaults;
                m_settings.leaves=defaults.leaves;m_settings.leafCount=defaults.leafCount;
                m_settings.leafSize=defaults.leafSize;m_settings.leafOpacity=defaults.leafOpacity;
                m_settings.leafFallSeconds=defaults.leafFallSeconds;m_settings.leafDrift=defaults.leafDrift;
                m_settings.leafSwayAmplitude=defaults.leafSwayAmplitude;m_settings.leafSwayPeriod=defaults.leafSwayPeriod;
                m_settings.leafRotationSpeed=defaults.leafRotationSpeed;
                m_settings.iconFloat=defaults.iconFloat;m_settings.iconFloatAmplitude=defaults.iconFloatAmplitude;
                m_settings.iconFloatPeriod=defaults.iconFloatPeriod;m_settings.iconSpin=defaults.iconSpin;
                m_settings.iconSpinSeconds=defaults.iconSpinSeconds;m_settings.iconSpinCount=defaults.iconSpinCount;
                m_settings.iconSpinEasing=defaults.iconSpinEasing;
                m_settings.iconSpinAcceleration=defaults.iconSpinAcceleration;m_settings.iconSpinDeceleration=defaults.iconSpinDeceleration;
                m_iconSpinTime=-1;m_iconSpinRequested=false;
                MenuAudio::Request(MenuAudio::Cue::Confirm);
            }
            MenuAudio::HoverItem();
            ImGui::Separator();
            ImGui::TextUnformatted(Text(u8"ボタンの選択演出"));
            ImGui::SliderFloat(Text(u8"枠の発光の強さ"),&m_settings.buttonGlow,0,2,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"内側を流れる光の速さ"),&m_settings.buttonLightSpeed,0.25f,3,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"内側を流れる光の濃さ"),&m_settings.buttonLightOpacity,0,3,"%.2f 倍");
            ImGui::SliderFloat(Text(u8"光が流れ終わってからの間隔"),&m_settings.buttonLightPause,0,10,"%.2f 秒");
            ImGui::Text(Text(u8"通過時間 %.2f 秒 / 流れ始めから次まで %.2f 秒"),
                1.15f/m_settings.buttonLightSpeed,1.15f/m_settings.buttonLightSpeed+m_settings.buttonLightPause);
            if (ImGui::Button(Text(u8"設定を保存"))) { SaveSettings(); MenuAudio::Request(MenuAudio::Cue::Confirm); }
            MenuAudio::HoverItem();
            ImGui::SameLine(); if (ImGui::Button(Text(u8"初期値に戻す"))) { m_settings={}; m_iconSpinTime=-1;m_iconSpinRequested=false; MenuAudio::Request(MenuAudio::Cue::Confirm); }
            MenuAudio::HoverItem();
            if (m_saveFailed) ImGui::TextUnformatted(Text(u8"設定を保存できませんでした。"));
            ImGui::TextWrapped(Text(u8"ボタンなどの演出設定はタイトル画面だけに適用されます。操作方式は1対1でも共通です。"));
            ImGui::Separator();
}
