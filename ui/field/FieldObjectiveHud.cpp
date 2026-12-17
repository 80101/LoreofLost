/** @file
 * @brief （概要）現在の目標パネルと目的地方向の矢印、登場・退場・フェードの状態と描画。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "FieldObjectiveHud.h"
#include "../../system/platform/RuntimePaths.h"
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
    /** @brief （概要）角を落とした枠の外周を距離に応じて等速で進む、2個の光と短い尾を描く。
     * @details （詳細）それぞれの開始位置を外周の半分だけずらし、画面上の横と縦で速度が変わらないようにする。 */
    void DrawFrameLights(ImDrawList* draw,const ImVec2& a,const ImVec2& b,float scale,float phase,float brightness)
    {
        const float inset=6*scale,cut=8*scale;
        const ImVec2 p[]={ {a.x+inset+cut,a.y+inset},{b.x-inset-cut,a.y+inset},{b.x-inset,a.y+inset+cut},
            {b.x-inset,b.y-inset-cut},{b.x-inset-cut,b.y-inset},{a.x+inset+cut,b.y-inset},
            {a.x+inset,b.y-inset-cut},{a.x+inset,a.y+inset+cut} };
        float lengths[8]{},perimeter=0;
        for (int i=0;i<8;++i) { const float x=p[(i+1)%8].x-p[i].x,y=p[(i+1)%8].y-p[i].y; lengths[i]=std::sqrt(x*x+y*y); perimeter+=lengths[i]; }
        if (perimeter<=0 || brightness<=0) return;
        for (int light=0;light<2;++light) for (int tail=5;tail>=0;--tail)
        {
            float distance=std::fmod((phase+light*0.5f-tail*0.008f+2)*perimeter,perimeter);
            int edge=0; while (edge<7 && distance>lengths[edge]) { distance-=lengths[edge]; ++edge; }
            const float t=lengths[edge]>0 ? distance/lengths[edge] : 0;
            const ImVec2 position(p[edge].x+(p[(edge+1)%8].x-p[edge].x)*t,p[edge].y+(p[(edge+1)%8].y-p[edge].y)*t);
            const float strength=brightness*(1-tail/6.0f);
            draw->AddCircleFilled(position,(tail==0 ? 3.0f : 2.0f)*scale,IM_COL32(255,221,142,static_cast<int>((std::min)(255.0f,180*strength))),10);
        }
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
    settings.outsidePulseScale=clamp(settings.outsidePulseScale,defaults.outsidePulseScale,1,2.5f);
    settings.outsidePulseSeconds=clamp(settings.outsidePulseSeconds,defaults.outsidePulseSeconds,0.1f,3);
    settings.outsideGlow=clamp(settings.outsideGlow,defaults.outsideGlow,0,2);
    settings.holdSeconds=clamp(settings.holdSeconds,defaults.holdSeconds,0,15);
    settings.fadeSeconds=clamp(settings.fadeSeconds,defaults.fadeSeconds,0.1f,5);
    settings.orbitSeconds=clamp(settings.orbitSeconds,defaults.orbitSeconds,1,30);
    settings.orbitBrightness=clamp(settings.orbitBrightness,defaults.orbitBrightness,0,2);
    settings.enterSeconds=clamp(settings.enterSeconds,defaults.enterSeconds,0.1f,2);
    settings.leaveSeconds=clamp(settings.leaveSeconds,defaults.leaveSeconds,0.1f,2);
}

void FieldObjectiveHud::Load()
{
    std::ifstream in(RuntimePaths::Settings("field_objective_ui.txt"));
    Settings loaded; int version=0,panel=1,arrow=1;
    if (in>>version>>panel>>arrow>>loaded.x>>loaded.y>>loaded.panelScale>>loaded.arrowSize>>loaded.holdSeconds>>loaded.fadeSeconds &&
        (version>=1 && version<=5) && (panel==0 || panel==1) && (arrow==0 || arrow==1))
    {
        /** @details （詳細）旧形式では文章の位置・サイズを従来値に保つ。新形式は全項目を読めた時だけ反映する。 */
        int autoFit=1;
        const bool textValid=version==1 || ((in>>loaded.textX>>loaded.textY>>loaded.textSize>>autoFit) && (autoFit==0 || autoFit==1));
        const bool frameValid=textValid && (version<4 || static_cast<bool>(in>>loaded.orbitSeconds>>loaded.orbitBrightness>>loaded.enterSeconds>>loaded.leaveSeconds));
        /** @details （詳細）旧設定では新しい演出値だけ初期値にして、従来の表示設定は維持する。 */
        const bool valid=frameValid && (version<5 || static_cast<bool>(in>>loaded.outsidePulseScale>>loaded.outsidePulseSeconds>>loaded.outsideGlow));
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
    m_outsidePulse=0;
    m_phase=Phase::Hidden; m_phaseTime=0; m_goal=Goal::Complete; m_pendingGoal=Goal::Complete;
}

void FieldObjectiveHud::AdvancePresentation(float dt,Goal goal)
{
    /** @details （詳細）演出中は常に最新の進行状態を保存する。前の目標が消えた時点で最新だけを登場させる。 */
    m_pendingGoal=goal;
    if (m_phase==Phase::Hidden)
    {
        if (goal==Goal::Complete) return;
        m_goal=goal; m_phase=Phase::Enter; m_phaseTime=0; m_changeSeconds=0.8f;
        m_insideSeconds=0; m_inside=false; m_positionReady=false;
    }
    else if (goal!=m_goal && (m_phase==Phase::Enter || m_phase==Phase::Visible))
    { m_phase=Phase::Achieved; m_phaseTime=0; m_positionReady=false; }
    m_orbitTime=std::fmod(m_orbitTime+dt,settings.orbitSeconds);
    /** @details （詳細）余った時間も次の段階へ渡し、FPSの違いで演出時間が伸びないようにする。 */
    for (int i=0;i<4;++i)
    {
        float duration=0;
        if (m_phase==Phase::Enter) duration=settings.enterSeconds;
        else if (m_phase==Phase::Achieved) duration=0.30f;
        else if (m_phase==Phase::Leave) duration=settings.leaveSeconds;
        else break;
        const float consumed=(std::min)(dt,(std::max)(0.0f,duration-m_phaseTime));
        m_phaseTime+=consumed; dt-=consumed;
        if (m_phaseTime<duration) break;
        m_phaseTime=0;
        if (m_phase==Phase::Enter) m_phase=Phase::Visible;
        else if (m_phase==Phase::Achieved) m_phase=Phase::Leave;
        else
        {
            m_goal=m_pendingGoal;
            m_insideSeconds=0; m_inside=false; m_positionReady=false;
            if (m_goal==Goal::Complete) { m_phase=Phase::Hidden; break; }
            m_phase=Phase::Enter; m_changeSeconds=0.8f;
        }
        if (dt<=0) break;
    }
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
    if (!visible) { Reset(); return; }
    dt=std::isfinite(dt) ? (std::max)(0.0f,dt) : 0;
    AdvancePresentation(dt,goal);
    m_visible=m_phase!=Phase::Hidden;
    if (!m_visible) return;
    m_changeSeconds=(std::max)(0.0f,m_changeSeconds-dt);
    /** @details （詳細）退場中は新しい対象の座標を古い目標に対応させない。次の登場時に矢印を初期化する。 */
    if (m_goal!=goal || m_phase==Phase::Achieved || m_phase==Phase::Leave) { m_positionReady=false; return; }
    const Vector4 clip=Vector4::Transform(Vector4(anchor.x,anchor.y,anchor.z,1),vp);
    if (!std::isfinite(clip.x) || !std::isfinite(clip.y) || !std::isfinite(clip.w)) { Reset(); return; }
    const float divisor=(std::max)(0.0001f,std::abs(clip.w));
    const Vector2 projected(m_screen.x*(0.5f+clip.x/divisor*0.5f),m_screen.y*(0.5f-clip.y/divisor*0.5f));
    m_projectedTarget=projected;
    const float margin=(std::min)((std::max)(48.0f,settings.arrowSize*settings.outsidePulseScale*1.42f+8),(std::min)(m_screen.x,m_screen.y)*0.25f);
    /** @details （詳細）表示開始は内側、表示終了は少し外側を使い、境界付近の小さな動きで点滅しないようにする。 */
    const float threshold=m_inside ? margin*0.65f : margin;
    const bool wasInside=m_inside,hadPosition=m_positionReady;
    m_inside=clip.w>0.0001f && clip.z>=0 && clip.z<=clip.w && projected.x>=threshold && projected.x<=m_screen.x-threshold &&
        projected.y>=threshold && projected.y<=m_screen.y-threshold;
    Vector2 desired;
    float angle=Pi*0.5f;
    if (m_inside)
    {
        m_outsidePulse=0;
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
        /** @details （詳細）初めて画面外に現れた時と画面内から出た時だけ強調し、常時拡縮はしない。 */
        if (!hadPosition || wasInside) m_outsidePulse=settings.outsidePulseSeconds;
        else m_outsidePulse=(std::max)(0.0f,m_outsidePulse-dt);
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

void FieldObjectiveHud::Draw(ID3D11ShaderResourceView* frame,ID3D11ShaderResourceView* arrow,const Vector2& miniMin,const Vector2& miniMax) const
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
        /** @details （詳細）登場と退場でパネル全体を画面左へ動かす。文字の切り抜き範囲も同じだけ移動する。 */
        float opacity=1;
        if (m_phase==Phase::Enter) opacity=(std::clamp)(m_phaseTime/settings.enterSeconds,0.0f,1.0f);
        else if (m_phase==Phase::Leave) opacity=1-(std::clamp)(m_phaseTime/settings.leaveSeconds,0.0f,1.0f);
        const float smooth=opacity*opacity*(3-2*opacity);
        const float shift=(low.x+(high.x-low.x)+16)*(1-smooth);
        low.x-=shift; high.x-=shift;
        const int firstVertex=draw->VtxBuffer.Size;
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
        if (m_phase==Phase::Achieved || m_phase==Phase::Leave)
        {
            /** @details （詳細）達成のチェックは既存のひし形内に描き、文章や金枠の位置を変えない。 */
            draw->AddLine(point(center+Vector2(-5,0)*scale),point(center+Vector2(-1,4)*scale),IM_COL32(255,237,180,255),2*scale);
            draw->AddLine(point(center+Vector2(-1,4)*scale),point(center+Vector2(7,-5)*scale),IM_COL32(255,237,180,255),2*scale);
        }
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
        DrawFrameLights(draw,a,b,scale,m_orbitTime/settings.orbitSeconds,settings.orbitBrightness);
        if (m_phase==Phase::Achieved)
            draw->AddRect(a,b,IM_COL32(255,230,165,static_cast<int>(140*(1-m_phaseTime/0.30f))),6*scale,0,2*scale);
        /** @details （詳細）枠・文字・チェック・光の頂点をまとめてフェードし、テクスチャの透明部分も保つ。 */
        for (int i=firstVertex;i<draw->VtxBuffer.Size;++i)
        {
            ImU32& color=draw->VtxBuffer[i].col;
            const ImU32 alpha=(color>>IM_COL32_A_SHIFT)&255;
            color=(color&~IM_COL32_A_MASK)|(static_cast<ImU32>(alpha*smooth)<<IM_COL32_A_SHIFT);
        }
    }
    if (!settings.arrow || !m_positionReady || m_alpha<=0) return;
    if (HideInsideArrow(miniMin,miniMax)) return;
    Vector2 position=m_arrowPosition;
    /** @details （詳細）画面内は真上の位置を動かさない。画面外だけパネル・ミニマップを避けて配置する。 */
    if (!m_inside)
    {
        const float radius=settings.arrowSize*settings.outsidePulseScale*1.42f+8;
        if (settings.panel) position=AvoidRect(position,low,high,radius,m_screen);
        position=AvoidRect(position,miniMin,miniMax,radius,m_screen);
    }
    float angle=m_angle;
    /** @details （詳細）HUDを避けて画面端の位置をずらした場合は、その位置から対象を指す角度へ補正する。 */
    if (!m_inside && (position-m_arrowPosition).LengthSquared()>0.01f)
        angle=std::atan2(m_projectedTarget.y-position.y,m_projectedTarget.x-position.x);
    const Vector2 forward(std::cos(angle),std::sin(angle)),side(forward.y,-forward.x);
    const int alpha=static_cast<int>(255*m_alpha);
    /** @details （詳細）下向き画像を中心で回転し、画面外へ出た時だけ滑らかに拡大して元へ戻す。 */
    if (arrow)
    {
        const float progress=(std::clamp)(1-m_outsidePulse/settings.outsidePulseSeconds,0.0f,1.0f);
        const float strength=!m_inside && m_outsidePulse>0 ? std::sin(Pi*progress) : 0;
        const float size=settings.arrowSize*(1+strength*(settings.outsidePulseScale-1));
        /** @details （詳細）画像自体の色は変えず、画面外への切り替え時だけ半透明の金色の光を背面に重ねる。
         * 光の強さ0では追加の光を消す。画像に含まれる金色の質感はそのまま残る。 */
        if (settings.outsideGlow>0 && strength>0)
        {
            for (int layer=3;layer>=1;--layer)
            {
                const float opacity=(std::min)(1.0f,settings.outsideGlow*strength*m_alpha);
                draw->AddCircleFilled(point(position),size*(0.52f+0.17f*layer),IM_COL32(255,202,92,static_cast<int>(opacity*(layer==1 ? 34 : 13))),32);
            }
        }
        draw->AddImageQuad(reinterpret_cast<ImTextureID>(arrow),point(position-side*size-forward*size),
            point(position+side*size-forward*size),point(position+side*size+forward*size),
            point(position-side*size+forward*size),ImVec2(0,0),ImVec2(1,0),ImVec2(1,1),ImVec2(0,1),IM_COL32(255,255,255,alpha));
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
    ImGui::SliderFloat(Text(u8"画面外に出た時の矢印の最大倍率"),&settings.outsidePulseScale,1,2.5f,"%.2f 倍");
    ImGui::SliderFloat(Text(u8"画面外に出た時の拡縮時間"),&settings.outsidePulseSeconds,0.1f,3,"%.2f 秒");
    ImGui::SliderFloat(Text(u8"画面外に出た時の追加の光の強さ"),&settings.outsideGlow,0,2,"%.2f 倍");
    ImGui::TextWrapped(Text(u8"最大倍率1.00で拡縮なし。光の強さ0で追加の光を消します。画像に元からある光は残ります。"));
    ImGui::SliderFloat(Text(u8"画面内で矢印を表示する時間"),&settings.holdSeconds,0,15,"%.1f 秒");
    ImGui::SliderFloat(Text(u8"矢印が消えるまでの時間"),&settings.fadeSeconds,0.1f,5,"%.1f 秒");
    ImGui::SliderFloat(Text(u8"枠の光が一周する時間"),&settings.orbitSeconds,1,30,"%.1f 秒");
    ImGui::SliderFloat(Text(u8"枠の光の明るさ"),&settings.orbitBrightness,0,2,"%.2f 倍");
    ImGui::SliderFloat(Text(u8"目標が左から登場する時間"),&settings.enterSeconds,0.1f,2,"%.2f 秒");
    ImGui::SliderFloat(Text(u8"達成した目標が左へ消える時間"),&settings.leaveSeconds,0.1f,2,"%.2f 秒");
    Sanitize();
    ImGui::Text(Text(u8"現在の目標：%s"),GoalText(m_goal));
    ImGui::Text(Text(u8"対象は%s / 画面内 %.1f 秒 / 矢印の不透明度 %.2f"),m_inside ? Text(u8"画面内") : Text(u8"画面外"),m_insideSeconds,m_alpha);
    if (ImGui::Button(Text(u8"目標UI設定を保存")))
    {
        const auto path=RuntimePaths::Settings("field_objective_ui.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path)); out.precision(9);
        out<<5<<' '<<settings.panel<<' '<<settings.arrow<<' '<<settings.x<<' '<<settings.y<<' '<<settings.panelScale<<' '
            <<settings.arrowSize<<' '<<settings.holdSeconds<<' '<<settings.fadeSeconds<<' '
            <<settings.textX<<' '<<settings.textY<<' '<<settings.textSize<<' '<<settings.autoFitText<<' '
            <<settings.orbitSeconds<<' '<<settings.orbitBrightness<<' '<<settings.enterSeconds<<' '<<settings.leaveSeconds<<' '
            <<settings.outsidePulseScale<<' '<<settings.outsidePulseSeconds<<' '<<settings.outsideGlow<<'\n';
        m_saveFailed=!RuntimePaths::CommitSettings(out,path);
    }
    ImGui::SameLine();
    if (ImGui::Button(Text(u8"目標UIを初期値に戻す"))) { settings={}; Reset(); }
    if (ImGui::Button(Text(u8"目的地の矢印をもう一度表示"))) Reset();
    if (m_saveFailed) ImGui::TextUnformatted(Text(u8"目標UI設定を保存できませんでした。"));
    ImGui::TextWrapped(Text(u8"画面外は方向を指し、画面内は対象の上から下向きに示します。画面内に連続して映ると徐々に消え、画面外への移動・目標変更・フィールド復帰で再表示します。"));
}
