/** @file
 * @brief （概要）タイトルのページ遷移・敵選択と背景キャラクターの管理。
 */
#include "../gameplay/session/GameSession.h"
#include "../ui/UiRuntime.h"
#include "../ui/CursorController.h"
#include "TitleScene.h"
#include "../system/audio/BgmManager.h"
#include "../system/scene/SceneManager.h"
#include "../system/resources/SharedCharacterAssets.h"
#include "../system/platform/RuntimePaths.h"
#include "../settings/MenuLightSettings.h"
#include "../Application.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>

namespace { const Vector3 CharacterPosition(45,0,0); }

void TitleScene::LoadSettings()
{
    std::ifstream in(RuntimePaths::Settings("title_screen_settings.txt"));
    int version=0,camera=1,particles=1,mist=1; Settings s;
    if (in>>version>>camera>>particles>>mist>>s.brightness>>s.mistOpacity && (version>=1 && version<=6) &&
        (camera==0 || camera==1) && (particles==0 || particles==1) && (mist==0 || mist==1) &&
        std::isfinite(s.brightness) && std::isfinite(s.mistOpacity))
    {
        /** @details （詳細）旧形式ではボタン演出を既定値に保つ。新形式は全値が正常な場合だけ反映する。 */
        if (version>=2 && (!(in>>s.buttonGlow>>s.buttonLightSpeed>>s.buttonLightOpacity>>s.buttonLightPause) ||
            !std::isfinite(s.buttonGlow) || !std::isfinite(s.buttonLightSpeed) ||
            !std::isfinite(s.buttonLightOpacity) || !std::isfinite(s.buttonLightPause))) return;
        /** @details （詳細）v1/v2は追加項目を現在の初期値で補完する。v3以降は末尾の全項目が正常な場合だけ採用し、
         * 非有限値・欠損で設定の一部だけを反映しない。時間は0除算を防ぐ正値へ制限する。 */
        if (version>=3) {
            int leaves=1,floating=1,spin=1;
            if (!(in>>leaves>>floating>>spin>>s.leafCount>>s.leafSize>>s.leafOpacity>>s.leafFallSeconds
                >>s.leafDrift>>s.leafSwayAmplitude>>s.leafSwayPeriod>>s.leafRotationSpeed
                >>s.iconFloatAmplitude>>s.iconFloatPeriod>>s.iconSpinSeconds) ||
                (leaves!=0 && leaves!=1) || (floating!=0 && floating!=1) || (spin!=0 && spin!=1)) return;
            for(float value:{s.leafSize,s.leafOpacity,s.leafFallSeconds,s.leafDrift,s.leafSwayAmplitude,
                s.leafSwayPeriod,s.leafRotationSpeed,s.iconFloatAmplitude,s.iconFloatPeriod,s.iconSpinSeconds})
                if(!std::isfinite(value))return;
            s.leaves=leaves!=0;s.iconFloat=floating!=0;s.iconSpin=spin!=0;
            s.leafCount=std::clamp(s.leafCount,0,64);
            s.leafSize=std::clamp(s.leafSize,0.1f,4.0f);s.leafOpacity=std::clamp(s.leafOpacity,0.0f,1.0f);
            s.leafFallSeconds=std::clamp(s.leafFallSeconds,2.0f,60.0f);s.leafDrift=std::clamp(s.leafDrift,-0.5f,0.5f);
            s.leafSwayAmplitude=std::clamp(s.leafSwayAmplitude,0.0f,100.0f);s.leafSwayPeriod=std::clamp(s.leafSwayPeriod,0.5f,30.0f);
            s.leafRotationSpeed=std::clamp(s.leafRotationSpeed,-4.0f,4.0f);
            s.iconFloatAmplitude=std::clamp(s.iconFloatAmplitude,0.0f,30.0f);s.iconFloatPeriod=std::clamp(s.iconFloatPeriod,0.5f,20.0f);
            s.iconSpinSeconds=std::clamp(s.iconSpinSeconds,0.1f,5.0f);
        }
        /** @details （詳細）v1～v3の回転回数は従来どおり1回。v4は整数の欠損を拒否し、設定範囲内へ収める。 */
        if(version>=4){
            if(!(in>>s.iconSpinCount))return;
            s.iconSpinCount=std::clamp(s.iconSpinCount,1,10);
        }
        /** @details （詳細）v1～v4は従来の対称加減速を維持する。v5の強度は有限値だけを採用し0～1へ制限する。 */
        if(version>=5){
            if(!(in>>s.iconSpinEasing)||!std::isfinite(s.iconSpinEasing))return;
            s.iconSpinEasing=std::clamp(s.iconSpinEasing,0.0f,1.0f);
        }
        /** @details （詳細）v1～v5は開始と終了を同じ長さで補完する。v6の時間は有限値かつ0～50秒へ制限する。
         * 0秒はその側の加減速を省略する指定。全体時間との調整は描画時に行い、保存した比率は失わない。 */
        if(version>=6){
            if(!(in>>s.iconSpinAcceleration>>s.iconSpinDeceleration)||!std::isfinite(s.iconSpinAcceleration)||
                !std::isfinite(s.iconSpinDeceleration))return;
            s.iconSpinAcceleration=std::clamp(s.iconSpinAcceleration,0.0f,50.0f);
            s.iconSpinDeceleration=std::clamp(s.iconSpinDeceleration,0.0f,50.0f);
        }else s.iconSpinAcceleration=s.iconSpinDeceleration=s.iconSpinSeconds*s.iconSpinCount*0.5f;
        s.buttonGlow=(std::clamp)(s.buttonGlow,0.0f,2.0f);
        s.buttonLightSpeed=(std::clamp)(s.buttonLightSpeed,0.25f,3.0f);
        s.buttonLightOpacity=(std::clamp)(s.buttonLightOpacity,0.0f,3.0f);
        s.buttonLightPause=(std::clamp)(s.buttonLightPause,0.0f,10.0f);
        s.cameraMotion=camera!=0; s.particles=particles!=0; s.mist=mist!=0;
        /** @details （詳細）旧形式では葉と光の粒が共通ON/OFFだったため、その表示状態も引き継ぐ。 */
        if(version<3)s.leaves=s.particles;
        s.brightness=(std::clamp)(s.brightness,0.35f,1.2f); s.mistOpacity=(std::clamp)(s.mistOpacity,0.0f,1.0f);
        m_settings=s;
    }
}

void TitleScene::SaveSettings()
{
    const auto path=RuntimePaths::Settings("title_screen_settings.txt");
    std::ofstream out(RuntimePaths::TemporarySettings(path)); out.precision(9);
    out<<6<<' '<<m_settings.cameraMotion<<' '<<m_settings.particles<<' '<<m_settings.mist<<' '
        <<m_settings.brightness<<' '<<m_settings.mistOpacity<<' '
        <<m_settings.buttonGlow<<' '<<m_settings.buttonLightSpeed<<' '<<m_settings.buttonLightOpacity<<' '<<m_settings.buttonLightPause<<'\n';
    /** @details （詳細）追加演出はv3の末尾に順序を固定して保存し、既存の設定値も同じ一時ファイルで確定する。 */
    out<<m_settings.leaves<<' '<<m_settings.iconFloat<<' '<<m_settings.iconSpin<<' '<<m_settings.leafCount<<' '
        <<m_settings.leafSize<<' '<<m_settings.leafOpacity<<' '<<m_settings.leafFallSeconds<<' '<<m_settings.leafDrift<<' '
        <<m_settings.leafSwayAmplitude<<' '<<m_settings.leafSwayPeriod<<' '<<m_settings.leafRotationSpeed<<' '
        <<m_settings.iconFloatAmplitude<<' '<<m_settings.iconFloatPeriod<<' '<<m_settings.iconSpinSeconds<<' '
        <<m_settings.iconSpinCount<<' '<<m_settings.iconSpinEasing<<' '
        <<m_settings.iconSpinAcceleration<<' '<<m_settings.iconSpinDeceleration<<'\n';
    m_saveFailed=!RuntimePaths::CommitSettings(out,path);
}

/** @brief （概要）開くたびに相手の選択と抽選演出をリセットする。
 * @details （詳細）選択は永続化しない。再戦の相手はSceneManager側の試合記録に保持する。 */
void TitleScene::OpenEnemySelection()
{
    m_page=Page::EnemySelection;
    m_enemyChoice=-1; m_enemyFocus=-1; m_drawResult=-1;
    m_drawState=DrawState::None; m_drawTime=0; m_drawPresented=false;
    m_descriptionKey=-999; m_descriptionFade=0;
    m_selectionIntroTime=0; m_selectionEffectTime=0; m_selectionPresented=false; m_selectionEffectKey=-999;
}

void TitleScene::InitializeStage()
{
    m_groundTexture.Load(std::string("assets/model/PrototypeMap/arena_ground_blended.png"));
    m_groundShader.Create("shader/unlitTextureVS.hlsl","shader/unlitTexturePS.hlsl");
    m_rockShader.Create("shader/vertexLightingVS.hlsl","shader/vertexLightingPS.hlsl");
    MATERIAL material{}; material.Diffuse=Color(1,1,1,1); material.TextureEnable=TRUE;
    m_groundMaterial.Create(material);
    material.TextureEnable=FALSE; m_shadowMaterial.Create(material);
    material.Diffuse=Color(0.36f,0.39f,0.28f,1); material.Ambient=Color(0.35f,0.4f,0.3f,1);
    m_rockMaterial.Create(material);
    /** @details （詳細）縁を透過させた円盤を足元に置き、背景の地面へなじませる。床判定や歩行グリッドは作らない。 */
    const auto disc=[](float rx,float rz,float y,bool shadow)
    {
        std::vector<VERTEX_3D> vertices; const float radii[]={0,0.55f,1};
        for (int ring=0;ring<2;++ring) for (int segment=0;segment<64;++segment)
        {
            const float a=2*PI*segment/64,b=2*PI*(segment+1)/64;
            const auto vertex=[&](float radius,float angle)
            {
                VERTEX_3D v{};
                v.Position=CharacterPosition+Vector3(std::cos(angle)*radius*rx,y,std::sin(angle)*radius*rz);
                v.Normal=Vector3(0,1,0); v.TexCoord=Vector2(0.5f+std::cos(angle)*radius*0.4f,0.5f+std::sin(angle)*radius*0.4f);
                const float alpha=radius>=1 ? 0.0f : shadow ? 0.3f*(1-radius) : 0.85f;
                v.Diffuse=shadow ? Color(0.02f,0.035f,0.025f,alpha) : Color(0.7f,0.73f,0.58f,alpha);
                return v;
            };
            const auto p=vertex(radii[ring],a),q=vertex(radii[ring+1],a),r=vertex(radii[ring+1],b),s=vertex(radii[ring],b);
            vertices.insert(vertices.end(),{p,q,r,p,r,s});
        }
        return vertices;
    };
    const auto ground=disc(72,58,0,false),shadow=disc(15,8,0.08f,true);
    m_ground.Create(ground); m_groundCount=static_cast<unsigned>(ground.size());
    m_contactShadow.Create(shadow); m_shadowCount=static_cast<unsigned>(shadow.size());
    /** @details （詳細）既存の岩は元テクスチャを読まず、森に合うマテリアルで着色する。 */
    m_rockMesh.Load("assets/model/Mesh/Rock_2.fbx","assets/model/Mesh/",false); m_rockRenderer.Init(m_rockMesh);
    if (!m_rockMesh.GetVertices().empty())
    {
        Vector3 low=m_rockMesh.GetVertices().front().Position,high=low;
        for (const auto& v:m_rockMesh.GetVertices())
        {
            low=Vector3((std::min)(low.x,v.Position.x),(std::min)(low.y,v.Position.y),(std::min)(low.z,v.Position.z));
            high=Vector3((std::max)(high.x,v.Position.x),(std::max)(high.y,v.Position.y),(std::max)(high.z,v.Position.z));
        }
        m_rockOrigin=Vector3(-(low.x+high.x)*0.5f,-low.y,-(low.z+high.z)*0.5f);
        m_rockSize=Vector3((std::max)(1.0f,high.x-low.x),(std::max)(1.0f,high.y-low.y),(std::max)(1.0f,high.z-low.z));
    }
}

void TitleScene::init()
{
    /** @details （詳細）素材読み込み中は直前の画面が残るため、ゲーム画像・OSカーソルとも非表示を保つ。 */
    m_cursorRevealPending=true;
    CursorController::SetCursorsHidden(true);
    /** @details （詳細）決定先の初期番号と演出の開始条件を分離し、未操作時の金色の波を止める。 */
    m_selected=0; m_hovered=-1; m_keyboardSelection=true;
    m_menuInteracted=false; m_menuInputWasActive=false;
    m_highlights={}; m_buttonEffectTime={}; m_buttonWasSelected={};
    UiRuntime::ClearSceneCallbacks(); UiRuntime::SetTitleScreen(true); LoadSettings();
    MenuLightSettings::Get(); MenuLightSettings::debugOpen=false;
    /** @details （詳細）旧選択ファイルは読み込まず、選び直しの予約があっても未選択で開く。 */
    const bool openSelection=GameSession::Opponent().openSelection;
    GameSession::Opponent().openSelection=false;
    OpenEnemySelection();
    if (!openSelection) m_page=Page::Menu;
    m_background=std::make_unique<CSprite>(1280,720,"assets/UI/Title/title_forest_background.png");
    /** @details （詳細）分離済みの画像を同じ座標系で重ね、元の文字や装飾の配置を維持する。 */
    m_logo.Load(std::string("assets/UI/Title/logo_lore_of_last_fixed.png"));
    /** @brief （概要）通常表示幅460pxに合わせ、透明度を考慮して縮小済みの弓矢画像を使う。
     * @details （詳細）移動時に元の高解像度画像を大幅縮小して描くことによる、細い輪郭のちらつきを抑える。 */
    m_logoIcon.Load(std::string("assets/UI/Title/logo_lore_of_last_icon_small.png"));
    m_leafTexture.Load(std::string("assets/UI/Title/leaf_particles.png"));
    m_titleEffectTime=0; m_iconSpinTime=-1;
    m_iconSpinRequested=false; m_titleEffectsPresented=false;
    m_buttonFrame.Load(std::string("assets/UI/Title/button_frame_normal.png"));
    m_gameMenuUi.Load();
    /** @details （詳細）選択画面の画像は初期化時だけ読み、ホバーや抽選の途中では再読み込みしない。 */
    /** @details （詳細）外枠の金の帯だけを細くした別画像を使う。元画像は残し、表示位置とAI設定を変更しない。 */
    m_selectionPanel.Load(std::string("assets/UI/Common/forest_gold_panel_thin.png"));
    m_enemyCard.Load(std::string("assets/UI/EnemySelection/enemy_card_frame_thin.png"));
    m_enemyIcons.Load(std::string("assets/UI/EnemySelection/enemy_type_icons_atlas.png"));
    m_selectedBadge.Load(std::string("assets/UI/EnemySelection/selected_badge_thin.png"));
    /** @details （詳細）文字を含まない見出し・説明画像を読み、動的な敵名やヒントはHUDで別に重ねる。 */
    m_selectionHeading.Load(std::string("assets/UI/EnemySelection/selection_heading_plate.png"));
    m_selectionDescription.Load(std::string("assets/UI/EnemySelection/selection_description_panel.png"));
    InitializeStage();
    auto& shared=SharedCharacterAssets::Instance(); m_archer=&shared.ArcherMesh();
    m_archer->ClearBoneAttachments(); m_archer->SetArrowVisible(false);
    const aiAnimation* idle=shared.Animation("assets/motion/Archer/Unarmed Idle 01.fbx");
    if (!m_archer->GetVertices().empty() && idle)
    {
        float low=m_archer->GetVertices().front().Position.y,high=low;
        for (const auto& v:m_archer->GetVertices()) { low=(std::min)(low,v.Position.y); high=(std::max)(high,v.Position.y); }
        m_characterScale=85.0f/(std::max)(1.0f,high-low); m_groundOffset=-low*m_characterScale;
        m_animation.SetAnimationMesh(m_archer); m_animation.Init();
        m_animation.PlayAnimation(idle,true,1.0f,true); m_characterReady=true;
    }
    m_skinShader.Create("shader/vertexLightingOneSkinVS.hlsl","shader/vertexLightingPS.hlsl");
    UiRuntime::RegisterHUD([this]() { DrawMenu(); }); m_camera.Init();
}

void TitleScene::update(uint64_t delta)
{
    const float dt=(std::min)(0.05f,static_cast<float>(delta)/1000000.0f); m_time+=dt;
    /** @details （詳細）初期読み込み時間を除外し、浮遊と設定した回数の回転を秒数で更新する。
     * 回転中の追加クリックは予約せず、完了時に元の角度へ正確に戻す。 */
    if (m_titleEffectsPresented) m_titleEffectTime+=dt;
    if (m_settings.iconSpin && m_iconSpinRequested && m_iconSpinTime<0) m_iconSpinTime=0;
    m_iconSpinRequested=false;
    if (!m_settings.iconSpin) m_iconSpinTime=-1;
    if (m_iconSpinTime>=0) {
        m_iconSpinTime+=dt;
        if (m_iconSpinTime>=m_settings.iconSpinSeconds*m_settings.iconSpinCount) m_iconSpinTime=-1;
    }
    /** @details （詳細）説明のフェードは秒数で進め、描画回数やホバーによって速度を変えない。 */
    if (m_page==Page::EnemySelection) m_descriptionFade=(std::min)(1.0f,m_descriptionFade+dt/0.16f);
    /** @details （詳細）初回表示後からだけ秒数を進め、FPSによらずカードと選択演出を再生する。 */
    if(m_page==Page::EnemySelection && m_selectionPresented && m_startFade<0) {
        m_selectionIntroTime=(std::min)(2.0f,m_selectionIntroTime+dt);
        m_selectionEffectTime+=dt;
    }
    if (m_page==Page::EnemySelection && m_drawState!=DrawState::None && m_drawPresented && m_startFade<0) {
        m_drawTime+=dt;
        if (m_drawTime>=EnemyDrawDuration) m_drawState=DrawState::Result;
    }
    if (m_mouseCursor) m_mouseCursor->SetCursorType(MouseCursor::CursorType::Normal);
    /** @details （詳細）HUD中ではシーンを破棄せず操作をupdateへ渡す。暗転と案内を一度描画してから本編を読み込む。 */
    switch (m_action)
    {
    case Action::Start:
        /** @details （詳細）初回の開始だけ練習の有無を選ぶ。選択済み状態は保存し、操作説明からは何度でも再練習できる。 */
        if(!GameSession::Practice().offered)m_page=Page::PracticeChoice;
        else OpenEnemySelection();
        break;
    case Action::Practice:
        GameSession::Practice().requested=true;
        GameSession::MarkPracticeOffered();
        m_startFade=0;
        break;
    case Action::RollOpponent:
        if (m_page==Page::EnemySelection && m_startFade<0 && m_drawState!=DrawState::Spinning) {
            /** @details （詳細）ランダムカードを押した時だけ一度抽選する。点灯・スキップ・確定では結果を変更しない。 */
            static std::mt19937 random(std::random_device{}());
            m_enemyChoice=3;
            m_drawResult=std::uniform_int_distribution<int>(0,2)(random);
            m_drawTime=0; m_drawPresented=false; m_drawState=DrawState::Spinning;
        }
        break;
    case Action::SkipDraw:
        if (m_page==Page::EnemySelection && m_drawState==DrawState::Spinning && m_startFade<0) {
            m_drawTime=EnemyDrawDuration;
            m_drawState=DrawState::Result;
        }
        break;
    case Action::ConfirmOpponent:
        if (m_page==Page::EnemySelection && m_drawState!=DrawState::Spinning && m_drawResult>=0 && m_drawResult<3 && m_startFade<0) {
            /** @details （詳細）手動選択か抽選済みのタイプだけを渡す。再戦はこのタイプを引き継ぎ、倍率は変更しない。 */
            GameSession::Opponent().type=m_drawResult;
            m_startFade=0;
        }
        break;
    case Action::Help: m_page=Page::Help; break;
    case Action::Settings: m_page=Page::Settings; break;
    case Action::Exit: PostMessage(Application::GetWindow(),WM_CLOSE,0,0); break;
    default: break;
    }
    m_action=Action::None;
    /** @details （詳細）ページ移動では曲を継続し、抽選中だけ減衰する。対戦への暗転では読み込み前に消す。 */
    BgmManager::SetPhase(m_startFade>=0 ? BgmState::Phase::Silent :
        (m_page==Page::EnemySelection && m_drawState==DrawState::Spinning ? BgmState::Phase::Drawing : BgmState::Phase::Menu));
    if (m_startFade>=0)
    {
        m_startFade+=dt;
        if (m_startFade>=0.45f && m_loadingPresented)
        {
            GameSession::Campaign()=FieldCampaignState{};
            /** @brief （概要）直接対戦は勝利条件の操作待ちを挟まず、暗転解除後のカウントダウンから始める。
             * @details （詳細）実践チュートリアルの起動予約はPracticeで独立して保持し、練習の段階別案内を残す。 */
            GameSession::Campaign().directBattle=true;
            GameSession::Campaign().tutorialStep=FieldCampaignState::TutorialStep::Done;
            SceneManager::SetCurrentScene("BattleScene");
        }
    }
    if (m_characterReady) m_animation.Update(dt);
    for (size_t i=0;i<m_highlights.size();++i)
    {
        const bool selected=m_menuInteracted && m_page==Page::Menu && m_startFade<0 &&
            GetForegroundWindow()==Application::GetWindow() && !MenuLightSettings::debugOpen &&
            (m_keyboardSelection ? m_selected==static_cast<int>(i) : m_hovered==static_cast<int>(i));
        /** @details （詳細）選択を開始した時だけ波をリセットする。毎フレーム先頭へ戻さず、FPSによらず秒数で進める。 */
        if (selected && !m_buttonWasSelected[i]) m_buttonEffectTime[i]=0;
        if (selected) m_buttonEffectTime[i]+=dt;
        m_buttonWasSelected[i]=selected;
        const float target=selected ? 1.0f : 0.0f;
        m_highlights[i]+=(target-m_highlights[i])*(1-std::exp(-(selected ? 16.0f : 12.0f)*dt));
    }
    if (m_settings.cameraMotion && m_page==Page::Menu && m_startFade<0) m_cameraTime+=dt;
    /** @details （詳細）カメラの移動幅は小さくし、メニューとロゴは動かさない。 */
    m_camera.SetPosition(Vector3(1.8f*std::sin(m_cameraTime*0.16f),49+std::sin(m_cameraTime*0.21f),-177));
    m_camera.SetLookat(Vector3(0,40,0));
}

void TitleScene::draw(uint64_t)
{
    auto* context=Renderer::GetDeviceContext();
    ComPtr<ID3D11DepthStencilState> depth; ComPtr<ID3D11RasterizerState> raster; ComPtr<ID3D11BlendState> blend;
    UINT stencil=0,mask=0; float factor[4]{};
    context->OMGetDepthStencilState(depth.GetAddressOf(),&stencil); context->RSGetState(raster.GetAddressOf());
    context->OMGetBlendState(blend.GetAddressOf(),factor,&mask); const LIGHT oldLight=Renderer::GetLight();
    Renderer::SetDepthEnable(false); Renderer::SetCullMode(D3D11_CULL_NONE); Renderer::SetBlendState(BS_ALPHABLEND);
    const float width=static_cast<float>(Application::GetWidth()),height=static_cast<float>(Application::GetHeight());
    /** @details （詳細）背景の縦横比を保ち、余分な部分を画面外へ出すことで横伸びを防ぐ。 */
    const float cover=(std::max)(width/1280,height/720)*1.025f;
    m_background->Draw(Matrix4x4::CreateScale(cover)*Matrix4x4::CreateTranslation(width*0.5f,height*0.5f,0));
    m_camera.Draw();
    LIGHT light{}; light.Enable=TRUE; light.Direction=Vector4(0.4f,-0.8f,0.55f,0); light.Direction.Normalize();
    light.Diffuse=Color(1.25f,1.17f,0.98f,1); light.Ambient=Color(0.42f,0.46f,0.35f,1); Renderer::SetLight(light);
    Matrix4x4 identity=Matrix4x4::Identity; Renderer::SetWorldMatrix(&identity);
    /** @details （詳細）透過地面と簡易影は深度を書かず、岩と人物には通常の深度テストを使う。 */
    m_groundShader.SetGPU(); m_groundMaterial.SetGPU(); m_groundTexture.SetGPU(); m_ground.SetGPU();
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); context->Draw(m_groundCount,0);
    m_shadowMaterial.SetGPU(); m_contactShadow.SetGPU(); context->Draw(m_shadowCount,0);
    Renderer::SetDepthEnable(true); m_rockShader.SetGPU();
    const Vector3 rocks[]={{15,-0.8f,24},{79,-1,31},{96,-0.5f,8}};
    for (size_t i=0;i<3 && !m_rockMesh.GetVertices().empty();++i)
    {
        const Vector3 size(18+static_cast<float>(i)*5,9+static_cast<float>(i)*3,17);
        Matrix4x4 world=Matrix4x4::CreateTranslation(m_rockOrigin)*Matrix4x4::CreateScale(size.x/m_rockSize.x,size.y/m_rockSize.y,size.z/m_rockSize.z)*
            Matrix4x4::CreateRotationY(static_cast<float>(i)*0.7f)*Matrix4x4::CreateTranslation(rocks[i]);
        Renderer::SetWorldMatrix(&world); m_rockRenderer.DrawWithMaterial(m_rockMaterial);
    }
    if (m_characterReady)
    {
        SRT pose{}; pose.pos=CharacterPosition+Vector3(0,m_groundOffset,0); pose.scale=Vector3(m_characterScale); pose.rot.y=-0.35f;
        Matrix4x4 world=pose.GetMatrix(); Renderer::SetWorldMatrix(&world); Renderer::SetCullMode(D3D11_CULL_BACK);
        m_skinShader.SetGPU(); m_archer->SetArrowVisible(false); m_animation.RefreshPose(); m_animation.Draw();
    }
    Renderer::SetLight(oldLight);
    context->OMSetDepthStencilState(depth.Get(),stencil); context->RSSetState(raster.Get()); context->OMSetBlendState(blend.Get(),factor,mask);
}

void TitleScene::OnFramePresented()
{
    m_titleEffectsPresented=true;
    if(m_cursorRevealPending){m_cursorRevealPending=false;CursorController::SetCursorsHidden(false);}
}

void TitleScene::dispose()
{
    if(m_cursorRevealPending){m_cursorRevealPending=false;CursorController::SetCursorsHidden(false);}
    /** @details （詳細）HUDの参照を解除する。共有モデルは解放せず、フィールドや対戦で再利用する。 */
    UiRuntime::ClearSceneCallbacks(); UiRuntime::SetTitleScreen(false); m_camera.Dispose(); m_background.reset();
}

REGISTER_CLASS(TitleScene)
