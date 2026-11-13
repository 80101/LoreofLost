#include "FieldObjectiveHud.h"
#include "RuntimePaths.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <fstream>
#include <limits>

namespace
{
    constexpr float Pi=3.14159265359f;
    const char* Text(const char8_t* text) { return reinterpret_cast<const char*>(text); }
    /** @brief （概要）矩形との重なりを避けるため、最も近い外側へ矢印の中心をずらす。 */
    Vector2 AvoidRect(Vector2 point,const Vector2& low,const Vector2& high,float radius,const Vector2& screen)
    {
        if (high.x<=low.x || high.y<=low.y) return point;
        const Vector2 a=low-Vector2(radius),b=high+Vector2(radius);
        if (point.x<a.x || point.x>b.x || point.y<a.y || point.y>b.y) return point;
        const Vector2 options[]={{a.x,point.y},{b.x,point.y},{point.x,a.y},{point.x,b.y}};
        const Vector2 original=point;
        float best=FLT_MAX;
        for (const auto& candidate:options)
        {
            if (candidate.x<radius || candidate.y<radius || candidate.x>screen.x-radius || candidate.y>screen.y-radius) continue;
            const float distance=(candidate-original).LengthSquared();
            if (distance<best) { best=distance; point=candidate; }
        }
        return point;
    }
}

FieldObjectiveHud::Goal FieldObjectiveHud::SelectGoal(const FieldCampaignState& c)
{
    if (c.structureHp[1]<=0) return Goal::Complete;
    if (!c.guardianDefeated[0]) return Goal::TowerGuardian;
    if (c.structureHp[0]>0) return Goal::Tower;
    if (!c.guardianDefeated[1]) return Goal::NexusGuardian;
    return Goal::Nexus;
}

const char* FieldObjectiveHud::GoalText(Goal goal)
{
    switch (goal)
    {
    case Goal::TowerGuardian: return Text(u8"タワーを守る敵を倒す");
    case Goal::Tower: return Text(u8"タワーを破壊する");
    case Goal::NexusGuardian: return Text(u8"ネクサスを守る敵を倒す");
    case Goal::Nexus: return Text(u8"ネクサスを破壊する");
    default: return Text(u8"攻略完了");
    }
}

void FieldObjectiveHud::Sanitize()
{
    const Settings defaults;
    const auto clamp=[](float v,float fallback,float low,float high) { return std::isfinite(v) ? (std::clamp)(v,low,high) : fallback; };
    settings.x=clamp(settings.x,defaults.x,0,10000); settings.y=clamp(settings.y,defaults.y,0,10000);
    settings.panelScale=clamp(settings.panelScale,defaults.panelScale,0.5f,2);
    settings.textX=clamp(settings.textX,defaults.textX,0,380);
    settings.textY=clamp(settings.textY,defaults.textY,0,76);
    settings.textSize=clamp(settings.textSize,defaults.textSize,10,48);
    settings.arrowSize=clamp(settings.arrowSize,defaults.arrowSize,12,64);
    settings.holdSeconds=clamp(settings.holdSeconds,defaults.holdSeconds,0,15);
    settings.fadeSeconds=clamp(settings.fadeSeconds,defaults.fadeSeconds,0.1f,5);
}

void FieldObjectiveHud::Load()
{
    std::ifstream in(RuntimePaths::Settings("field_objective_ui.txt"));
    Settings loaded; int version=0,panel=1,arrow=1;
    if (in>>version>>panel>>arrow>>loaded.x>>loaded.y>>loaded.panelScale>>loaded.arrowSize>>loaded.holdSeconds>>loaded.fadeSeconds &&
        (version==1 || version==2 || version==3) && (panel==0 || panel==1) && (arrow==0 || arrow==1))
    {
        /** @details （詳細）旧形式では文章の位置・サイズを従来値に保つ。新形式は全項目を読めた時だけ反映する。 */
        int autoFit=1;
        const bool valid=version==1 || ((in>>loaded.textX>>loaded.textY>>loaded.textSize>>autoFit) && (autoFit==0 || autoFit==1));
        if (valid)
        {
            /** @details （詳細）二段表示の旧設定だけ文章を拡大し、縦位置を枠の中央へ移す。
             * UI全体の配置・倍率、文章の横位置、矢印の設定はそのまま引き継ぐ。新形式では再度拡大しない。 */
            if (version==2)
            {
                loaded.textSize=(std::clamp)(loaded.textSize*(28.0f/22.0f),10.0f,48.0f);
                loaded.textY=42;
            }
            loaded.panel=panel!=0; loaded.arrow=arrow!=0; loaded.autoFitText=autoFit!=0;
            settings=loaded;
        }
    }
    Sanitize(); Reset();
}

void FieldObjectiveHud::Reset()
{
    m_visible=false; m_inside=false; m_insideSeconds=0; m_alpha=1; m_positionReady=false;
}

void FieldObjectiveHud::PanelRect(Vector2& low,Vector2& high) const
{
    const Vector2 size((std::min)(400*settings.panelScale,m_screen.x-8),(std::min)(84*settings.panelScale,m_screen.y-8));
    low=Vector2((std::clamp)(settings.x,4.0f,m_screen.x-size.x-4),(std::clamp)(settings.y,4.0f,m_screen.y-size.y-4));
    high=low+size;
}

void FieldObjectiveHud::Update(float dt,Goal goal,const Vector3& anchor,const Matrix4x4& vp,const Vector2& size,bool visible)
{
    Sanitize();
    m_screen=Vector2((std::max)(32.0f,size.x),(std::max)(32.0f,size.y));
    const bool changed=goal!=m_goal;
    if (changed) { m_goal=goal; Reset(); m_changeSeconds=0.8f; }
    m_visible=visible && goal!=Goal::Complete;
    if (!m_visible) { Reset(); return; }
    dt=std::isfinite(dt) ? (std::max)(0.0f,dt) : 0;
    m_changeSeconds=(std::max)(0.0f,m_changeSeconds-dt);
    const Vector4 clip=Vector4::Transform(Vector4(anchor.x,anchor.y,anchor.z,1),vp);
    if (!std::isfinite(clip.x) || !std::isfinite(clip.y) || !std::isfinite(clip.w)) { Reset(); return; }
    const float divisor=(std::max)(0.0001f,std::abs(clip.w));
    const Vector2 projected(m_screen.x*(0.5f+clip.x/divisor*0.5f),m_screen.y*(0.5f-clip.y/divisor*0.5f));
    m_projectedTarget=projected;
    const float margin=(std::min)((std::max)(48.0f,settings.arrowSize+20),(std::min)(m_screen.x,m_screen.y)*0.25f);
    /** @details （詳細）表示開始は内側、表示終了は少し外側を使い、境界付近の小さな動きで点滅しないようにする。 */
    const float threshold=m_inside ? margin*0.65f : margin;
    m_inside=clip.w>0.0001f && clip.z>=0 && clip.z<=clip.w && projected.x>=threshold && projected.x<=m_screen.x-threshold &&
        projected.y>=threshold && projected.y<=m_screen.y-threshold;
    Vector2 desired;
    float angle=Pi*0.5f;
    if (m_inside)
    {
        m_insideSeconds+=dt;
        desired=projected-Vector2(0,settings.arrowSize+18);
        m_alpha=1-(std::clamp)((m_insideSeconds-settings.holdSeconds)/settings.fadeSeconds,0.0f,1.0f);
        /** @details （詳細）画面内は目標の投影位置へ直接配置し、下向きに固定する。
         * 補間や画面端へのクランプはカメラ移動に対する遅れ・ずれを生むため、ここでは適用しない。 */
        m_arrowPosition=desired; m_angle=angle; m_positionReady=true;
        return;
    }
    else
    {
        m_insideSeconds=0; m_alpha=1;
        /** @details （詳細）縦横比を反映したピクセル方向を使い、横長画面でも斜めの案内がずれないようにする。 */
        Vector2 direction(clip.x*m_screen.x,-clip.y*m_screen.y);
        /** @details （詳細）背面の目標も画面中心からの方向として扱い、透視除算による左右の反転を避ける。 */
        if (direction.LengthSquared()<0.000001f) direction=Vector2(0,1);
        direction.Normalize();
        const Vector2 half=m_screen*0.5f-Vector2(margin);
        const float x=std::abs(direction.x)>0.0001f ? half.x/std::abs(direction.x) : FLT_MAX;
        const float y=std::abs(direction.y)>0.0001f ? half.y/std::abs(direction.y) : FLT_MAX;
        desired=m_screen*0.5f+direction*(std::min)(x,y);
        angle=std::atan2(direction.y,direction.x);
    }
    desired.x=(std::clamp)(desired.x,margin,m_screen.x-margin);
    desired.y=(std::clamp)(desired.y,margin,m_screen.y-margin);
    const float blend=1-std::exp(-14*dt);
    if (!m_positionReady) { m_arrowPosition=desired; m_angle=angle; m_positionReady=true; }
    else
    {
        m_arrowPosition+=(desired-m_arrowPosition)*blend;
        m_angle+=std::remainder(angle-m_angle,2*Pi)*blend;
    }
}

bool FieldObjectiveHud::HideInsideArrow(const Vector2& miniMin,const Vector2& miniMax) const
{
    if (!m_inside) return false;
    /** @details （詳細）暗い輪郭まで含めた大きさで重なりを確認する。非表示中もフェード用の時間は通常どおり進める。 */
    const float radius=settings.arrowSize*1.13f+2;
    const auto overlaps=[&](const Vector2& low,const Vector2& high)
    {
        return high.x>low.x && high.y>low.y && m_arrowPosition.x+radius>=low.x && m_arrowPosition.x-radius<=high.x &&
            m_arrowPosition.y+radius>=low.y && m_arrowPosition.y-radius<=high.y;
    };
    Vector2 low,high; PanelRect(low,high);
    return (settings.panel && overlaps(low,high)) || overlaps(miniMin,miniMax);
}

void FieldObjectiveHud::Draw(ID3D11ShaderResourceView* frame,const Vector2& miniMin,const Vector2& miniMax) const
{
    if (!m_visible) return;
    const ImGuiViewport* viewport=ImGui::GetMainViewport();
    if (!viewport) return;
    ImDrawList* draw=ImGui::GetForegroundDrawList();
    const Vector2 origin(viewport->Pos.x,viewport->Pos.y);
    Vector2 low,high; PanelRect(low,high);
    const auto point=[&](Vector2 p) { p+=origin; return ImVec2(p.x,p.y); };
    const float scale=(std::min)((high.x-low.x)/400,(high.y-low.y)/84);
    if (settings.panel)
    {
        const ImVec2 a=point(low),b=point(high);
        draw->AddRectFilled(ImVec2(a.x+2,a.y+3),ImVec2(b.x+2,b.y+3),IM_COL32(0,0,0,95),7*scale);
        draw->AddRectFilled(ImVec2(a.x+4*scale,a.y+4*scale),ImVec2(b.x-4*scale,b.y-4*scale),IM_COL32(17,22,17,225),6*scale);
        if (frame)
        {
            /** @details （詳細）既存の金枠を9分割して描き、横長にしても四隅の角度と金属の質感を保つ。画像内に文字を焼き込まない。 */
            const float border=14*scale;
            const float x[]={a.x,a.x+border,b.x-border,b.x},y[]={a.y,a.y+border,b.y-border,b.y};
            const float uv[]={0,0.12f,0.88f,1};
            for (int row=0;row<3;++row) for (int column=0;column<3;++column)
            {
                if (row==1 && column==1) continue;
                draw->AddImage(reinterpret_cast<ImTextureID>(frame),ImVec2(x[column],y[row]),ImVec2(x[column+1],y[row+1]),
                    ImVec2(uv[column],uv[row]),ImVec2(uv[column+1],uv[row+1]));
            }
        }
        const Vector2 center=low+Vector2(35,42)*scale;
        const ImVec2 diamond[]={point(center+Vector2(0,-13)*scale),point(center+Vector2(13,0)*scale),
            point(center+Vector2(0,13)*scale),point(center+Vector2(-13,0)*scale)};
        draw->AddPolyline(diamond,4,IM_COL32(221,180,91,255),ImDrawFlags_Closed,2.5f*scale);
        draw->AddLine(point(low+Vector2(64,17)*scale),point(low+Vector2(64,67)*scale),IM_COL32(137,112,59,180),scale);
        const char* text=GoalText(m_goal);
        const float textWidth=ImGui::GetFont()->CalcTextSizeA(settings.textSize*scale,FLT_MAX,0,text).x;
        const float available=(std::max)(1.0f,high.x-low.x-(settings.textX+17)*scale);
        const float fit=settings.autoFitText ? (std::min)(1.0f,available/(std::max)(1.0f,textWidth)) : 1.0f;
        /** @details （詳細）見出しを描かず、文章の中央を指定したY位置へ合わせる。
         * 長い文章を自動縮小した場合も中央を維持し、金枠・装飾の位置は変更しない。 */
        draw->PushClipRect(ImVec2(a.x+8*scale,a.y+8*scale),ImVec2(b.x-8*scale,b.y-8*scale),true);
        const float fontSize=settings.textSize*scale*fit;
        draw->AddText(ImGui::GetFont(),fontSize,point(low+Vector2(settings.textX*scale,settings.textY*scale-fontSize*0.5f)),IM_COL32(245,237,204,255),text);
        draw->PopClipRect();
        if (m_changeSeconds>0)
            draw->AddRect(a,b,IM_COL32(255,224,143,static_cast<int>(120*m_changeSeconds/0.8f)),6*scale,0,2*scale);
    }
    if (!settings.arrow || !m_positionReady || m_alpha<=0) return;
    if (HideInsideArrow(miniMin,miniMax)) return;
    Vector2 position=m_arrowPosition;
    /** @details （詳細）画面内は真上の位置を動かさない。画面外だけパネル・ミニマップを避けて配置する。 */
    if (!m_inside)
    {
        if (settings.panel) position=AvoidRect(position,low,high,settings.arrowSize+8,m_screen);
        position=AvoidRect(position,miniMin,miniMax,settings.arrowSize+8,m_screen);
    }
    float angle=m_angle;
    /** @details （詳細）HUDを避けて画面端の位置をずらした場合は、その位置から対象を指す角度へ補正する。 */
    if (!m_inside && (position-m_arrowPosition).LengthSquared()>0.01f)
        angle=std::atan2(m_projectedTarget.y-position.y,m_projectedTarget.x-position.x);
    const Vector2 forward(std::cos(angle),std::sin(angle)),side(-forward.y,forward.x);
    const auto arrowPoint=[&](float x,float y,float size)
    { return point(position+(forward*x+side*y)*size); };
    const int alpha=static_cast<int>(255*m_alpha);
    /** @brief （概要）C案の単一の金色矢印。暗い輪郭と上下の明暗で、金枠パネルと質感をそろえる。 */
    for (int layer=0;layer<2;++layer)
    {
        const float size=settings.arrowSize*(layer==0 ? 1.13f : 1);
        const ImVec2 tip=arrowPoint(1,0,size),upper=arrowPoint(-0.75f,-0.55f,size),notch=arrowPoint(-0.38f,0,size),lower=arrowPoint(-0.75f,0.55f,size);
        draw->AddTriangleFilled(tip,upper,notch,layer==0 ? IM_COL32(32,25,12,alpha) : IM_COL32(255,225,147,alpha));
        draw->AddTriangleFilled(tip,notch,lower,layer==0 ? IM_COL32(32,25,12,alpha) : IM_COL32(192,139,49,alpha));
    }
}

void FieldObjectiveHud::DrawSettings()
{
    ImGui::Separator(); ImGui::TextUnformatted(Text(u8"現在の目標・目的地の矢印"));
    ImGui::Checkbox(Text(u8"目標の金枠パネルを表示"),&settings.panel);
    if (ImGui::Checkbox(Text(u8"目的地の金色矢印を表示"),&settings.arrow) && settings.arrow) Reset();
    ImGui::SliderFloat(Text(u8"目標UI全体の横位置（画面左から）"),&settings.x,0,m_screen.x,"%.0f px");
    ImGui::SliderFloat(Text(u8"目標UI全体の縦位置（画面上から）"),&settings.y,0,m_screen.y,"%.0f px");
    ImGui::SliderFloat(Text(u8"目標UI全体の大きさ"),&settings.panelScale,0.5f,2,"%.2f 倍");
    /** @details （詳細）パネル全体の配置と文章だけの配置を分け、原点と倍率の関係も画面内で説明する。 */
    ImGui::SliderFloat(Text(u8"目標文章の横位置（枠内）"),&settings.textX,0,380,"%.0f px");
    ImGui::SliderFloat(Text(u8"目標文章の中央の縦位置（枠内）"),&settings.textY,0,76,"%.0f px");
    ImGui::SliderFloat(Text(u8"目標文章の文字サイズ"),&settings.textSize,10,48,"%.0f px");
    ImGui::Checkbox(Text(u8"目標文章をパネル幅に自動縮小"),&settings.autoFitText);
    ImGui::TextWrapped(Text(u8"UI全体の位置は画面左上が基準です。枠内の文章はXが左端、Yが上下中央の位置です。文字にもUI全体の倍率が掛かります。自動縮小をOFFにすると指定サイズをそのまま使用します。"));
    ImGui::SliderFloat(Text(u8"目的地矢印の大きさ"),&settings.arrowSize,12,64,"%.0f px");
    ImGui::SliderFloat(Text(u8"画面内で矢印を表示する時間"),&settings.holdSeconds,0,15,"%.1f 秒");
    ImGui::SliderFloat(Text(u8"矢印が消えるまでの時間"),&settings.fadeSeconds,0.1f,5,"%.1f 秒");
    Sanitize();
    ImGui::Text(Text(u8"現在の目標：%s"),GoalText(m_goal));
    ImGui::Text(Text(u8"対象は%s / 画面内 %.1f 秒 / 矢印の不透明度 %.2f"),m_inside ? Text(u8"画面内") : Text(u8"画面外"),m_insideSeconds,m_alpha);
    if (ImGui::Button(Text(u8"目標UI設定を保存")))
    {
        const auto path=RuntimePaths::Settings("field_objective_ui.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path)); out.precision(9);
        out<<3<<' '<<settings.panel<<' '<<settings.arrow<<' '<<settings.x<<' '<<settings.y<<' '<<settings.panelScale<<' '
            <<settings.arrowSize<<' '<<settings.holdSeconds<<' '<<settings.fadeSeconds<<' '
            <<settings.textX<<' '<<settings.textY<<' '<<settings.textSize<<' '<<settings.autoFitText<<'\n';
        m_saveFailed=!RuntimePaths::CommitSettings(out,path);
    }
    ImGui::SameLine();
    if (ImGui::Button(Text(u8"目標UIを初期値に戻す"))) { settings={}; Reset(); }
    if (ImGui::Button(Text(u8"目的地の矢印をもう一度表示"))) Reset();
    if (m_saveFailed) ImGui::TextUnformatted(Text(u8"目標UI設定を保存できませんでした。"));
    ImGui::TextWrapped(Text(u8"画面外は方向を指し、画面内は対象の上から下向きに示します。画面内に連続して映ると徐々に消え、画面外への移動・目標変更・フィールド復帰で再表示します。"));
}
