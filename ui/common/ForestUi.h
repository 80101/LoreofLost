/** @file
 * @brief （概要）暗緑と金枠の本番UIで、画像・文字・枠を配置する共通描画部品。
 */
#pragma once
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../../system/rendering/CTexture.h"
#include "../../system/imgui/imgui.h"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

/** @brief （概要）森と金枠のゲーム用画像UIを描画する共通部品。 */
namespace ForestUi {
/** @brief （概要）秒数から滑らかな登場率を求める。
 * @param elapsed （引数）初回表示後の経過秒数。
 * @param delay （引数）登場を始める秒数。
 * @param duration （引数）登場にかける秒数。
 * @return （戻り値）開始前は0、完了後は1の補間率。 */
inline float Reveal(float elapsed,float delay,float duration)
{
    const float t=(std::clamp)((elapsed-delay)/(std::max)(0.001f,duration),0.0f,1.0f);
    return t*t*(3-2*t);
}

/** @brief （概要）一度だけ明るくなって消える強調率を求める。
 * @param elapsed （引数）経過秒数。
 * @param delay （引数）開始時刻。
 * @param duration （引数）発光の継続秒数。
 * @return （戻り値）期間外は0、期間中央で1になる強調率。 */
inline float Pulse(float elapsed,float delay,float duration)
{
    if(elapsed<=delay || elapsed>=delay+duration || duration<=0) return 0;
    return std::sin((elapsed-delay)/duration*3.14159265f);
}

/** @brief （概要）元の文字色や画像色へフェード率を掛ける。
 * @param color （引数）元のRGBA色。
 * @param opacity （引数）0から1の不透明度倍率。
 * @return （戻り値）RGBを維持し、アルファだけを補間した色。 */
inline ImU32 Opacity(ImU32 color,float opacity)
{
    const auto alpha=static_cast<ImU32>(((color>>IM_COL32_A_SHIFT)&255)*(std::clamp)(opacity,0.0f,1.0f));
    return (color&~IM_COL32_A_MASK)|(alpha<<IM_COL32_A_SHIFT);
}

/** @brief （概要）角を落とした枠に沿って、短い光を一周だけ走らせる。
 * @param low （引数）枠の左上。
 * @param high （引数）枠の右下。
 * @param cut （引数）斜めに落とした角の寸法。
 * @param progress （引数）一周の進行率。0未満と1以上では描画しない。
 * @param opacity （引数）登場率などに合わせる光の不透明度。
 * @param scale （引数）線幅の表示倍率。
 * @param color （引数）光の色。
 * @param targetDraw （引数）描画先。省略時は現在のウィンドウ、決着演出では最前面リストを指定する。 */
inline void PerimeterLight(ImVec2 low,ImVec2 high,float cut,float progress,float opacity,float scale,ImU32 color=IM_COL32(255,224,141,255),ImDrawList* targetDraw=nullptr)
{
    if(progress<0 || progress>=1 || opacity<=0) return;
    cut=(std::min)(cut,(std::min)((high.x-low.x)*0.5f,(high.y-low.y)*0.5f));
    const ImVec2 points[]={{low.x+cut,low.y},{high.x-cut,low.y},{high.x,low.y+cut},{high.x,high.y-cut},
        {high.x-cut,high.y},{low.x+cut,high.y},{low.x,high.y-cut},{low.x,low.y+cut}};
    float lengths[8],starts[9]={};
    for(int edge=0;edge<8;++edge) {
        const auto a=points[edge],b=points[(edge+1)%8];
        lengths[edge]=std::sqrt((b.x-a.x)*(b.x-a.x)+(b.y-a.y)*(b.y-a.y));
        starts[edge+1]=starts[edge]+lengths[edge];
    }
    const float total=starts[8],head=progress*total,trail=total*0.16f;
    auto* draw=targetDraw ? targetDraw : ImGui::GetWindowDrawList();
    /** @details （詳細）光を24区画に分け、各辺との重なりを描く。角をまたいでも内側へ斜めに飛ばず、枠に沿わせる。 */
    for(int piece=0;piece<24;++piece) for(int wrap=-1;wrap<=0;++wrap) {
        const float begin=head-trail*(piece+1)/24-wrap*total,end=head-trail*piece/24-wrap*total;
        for(int edge=0;edge<8;++edge) {
            const float a=(std::max)(begin,starts[edge]),b=(std::min)(end,starts[edge+1]);
            if(b<=a || lengths[edge]<=0) continue;
            const auto p=points[edge],q=points[(edge+1)%8];
            const auto at=[&](float distance) { const float t=(distance-starts[edge])/lengths[edge]; return ImVec2(p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t); };
            const float fade=opacity*(1-piece/24.0f);
            draw->AddLine(at(a),at(b),Opacity(color,fade*0.18f),7*scale);
            draw->AddLine(at(a),at(b),Opacity(color,fade),1.8f*scale);
        }
    }
}
/** @brief （概要）透明余白を除くUV範囲で画像を描く。
 * @param texture （引数）読み込み済みの画像。
 * @param low （引数）描画先の左上。
 * @param high （引数）描画先の右下。
 * @param uvLow （引数）画像内の切り出し左上。
 * @param uvHigh （引数）画像内の切り出し右下。
 * @param tint （引数）画像へ乗算する色と不透明度。
 * @param targetDraw （引数）描画先。省略時は現在のウィンドウ。 */
inline void Image(const CTexture& texture,ImVec2 low,ImVec2 high,ImVec2 uvLow={0,0},ImVec2 uvHigh={1,1},ImU32 tint=IM_COL32_WHITE,ImDrawList* targetDraw=nullptr)
{
    if (auto* srv=texture.GetShaderResourceView())
        (targetDraw ? targetDraw : ImGui::GetWindowDrawList())->AddImage(reinterpret_cast<ImTextureID>(srv),low,high,uvLow,uvHigh,tint);
}

/** @brief （概要）文字を指定座標の中央に置き、指定幅を超える場合だけ縮小する。
 * @param text （引数）UTF-8の表示文字。
 * @param center （引数）文字全体の中心。
 * @param size （引数）文字の高さ。
 * @param color （引数）文字色。
 * @param maxWidth （引数）文字の最大横幅。
 * @param targetDraw （引数）描画先。省略時は現在のウィンドウ。 */
inline void Text(const char* text,ImVec2 center,float size,ImU32 color,float maxWidth=FLT_MAX,ImDrawList* targetDraw=nullptr)
{
    auto* font=ImGui::GetFont();
    ImVec2 extent=font->CalcTextSizeA(size,FLT_MAX,0,text);
    if (extent.x>maxWidth && extent.x>0) { size*=maxWidth/extent.x; extent=font->CalcTextSizeA(size,FLT_MAX,0,text); }
    (targetDraw ? targetDraw : ImGui::GetWindowDrawList())->AddText(font,size,ImVec2(center.x-extent.x*0.5f,center.y-extent.y*0.5f),color,text);
}

/** @brief （概要）四隅の葉と金枠を引き伸ばさず、9分割して共通パネルを描く。
 * @param texture （引数）細枠版のforest_gold_panel_thin.png。元版と同じ画像寸法を使用する。
 * @param low （引数）金枠の左上。
 * @param high （引数）金枠の右下。
 * @param corner （引数）画面上で維持する四隅の寸法。 */
inline void Panel(const CTexture& texture,ImVec2 low,ImVec2 high,float corner)
{
    corner=(std::min)(corner,(std::min)((high.x-low.x)*0.5f,(high.y-low.y)*0.5f));
    const float x[]={low.x,low.x+corner,high.x-corner,high.x};
    const float y[]={low.y,low.y+corner,high.y-corner,high.y};
    const float u[]={64.f/1536,264.f/1536,1272.f/1536,1472.f/1536};
    const float v[]={104.f/1024,304.f/1024,720.f/1024,920.f/1024};
    for(int row=0;row<3;++row) for(int col=0;col<3;++col)
        Image(texture,{x[col],y[row]},{x[col+1],y[row+1]},{u[col],v[row]},{u[col+1],v[row+1]});
}

/** @brief （概要）既存タイトルの金枠画像を用いた、角の欠けた暗緑のボタン。
 * @param frame （引数）タイトルと共有する通常時のボタン枠。
 * @param label （引数）表示文字とボタンの識別子。
 * @param size （引数）表示寸法とクリック範囲。
 * @param scale （引数）表示倍率。
 * @param selected （引数）キーボードで選択中か。
 * @return （戻り値）有効なボタンが押されたか。 */
inline bool Button(const CTexture& frame,const char* label,ImVec2 size,float scale,bool selected=false)
{
    const ImVec2 low=ImGui::GetCursorScreenPos(),high(low.x+size.x,low.y+size.y);
    const bool clicked=ImGui::InvisibleButton(label,size);
    const bool hover=ImGui::IsItemHovered(),active=ImGui::IsItemActive();
    const float cut=8*scale;
    const ImVec2 polygon[]={{low.x+cut,low.y},{high.x-cut,low.y},{high.x,low.y+cut},{high.x,high.y-cut},
        {high.x-cut,high.y},{low.x+cut,high.y},{low.x,high.y-cut},{low.x,low.y+cut}};
    auto* draw=ImGui::GetWindowDrawList();
    const int alpha=static_cast<int>(255*ImGui::GetStyle().Alpha);
    draw->AddConvexPolyFilled(polygon,8,IM_COL32(active ? 37 : 13,active ? 49 : 27,19,alpha));
    Image(frame,low,high,{80.f/2172,190.f/724},{2092.f/2172,530.f/724},
        (hover || selected) ? IM_COL32(255,249,229,alpha) : IM_COL32(211,205,183,alpha));
    if (hover || selected) draw->AddPolyline(polygon,8,IM_COL32(255,219,133,alpha/5),ImDrawFlags_Closed,4*scale);
    Text(label,{(low.x+high.x)*0.5f,(low.y+high.y)*0.5f},20*scale,IM_COL32(244,225,182,alpha),size.x-24*scale);
    if(hover) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return clicked;
}
}
