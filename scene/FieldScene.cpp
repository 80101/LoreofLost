/** @file
 * @brief （概要）探索フィールドの状態・素材の寿命と、保持・復帰の入口。
 */
#include "../gameplay/field/FieldConstants.h"
#include "../gameplay/field/FieldMath.h"
#include "../settings/FieldSettingsDetail.h"
using namespace FieldDetail;
using FieldSettingsDetail::ReadSetting;
#include "../gameplay/session/GameSession.h"
#include "../ui/UiRuntime.h"
#include "../diagnostics/DeveloperUi.h"
#include "FieldScene.h"
#include "../system/scene/SceneManager.h"
#include "../system/input/InputManager.h"
#include "../system/rendering/BoxDrawer.h"
#include "../system/rendering/SphereDrawer.h"
#include "../system/rendering/Renderer.h"
#include "../system/rendering/CShader.h"
#include "../system/resources/MeshManager.h"
#include "../system/math/Utility.h"
#include "../system/collision/Collision.h"
#include "../system/rendering/LineDrawer.h"
#include "../system/platform/RuntimePaths.h"
#include "../system/navigation/NavigationCache.h"
#include "../gameplay/battle/MatchCombatRules.h"
#include "../Application.h"
#include "../system/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <queue>
#include <string>
#include <chrono>

namespace
{

}

void FieldScene::init()
{
    LoadAttackTiming();
    LoadFieldVisualSettings();
    LoadFieldMiniMapAssets();
    LoadFieldCombatDisplaySettings();
    DeveloperUi::SetFieldSettings(true);
    /** @details （詳細）フィールドを開くときはゲーム画面を前面にし、設定窓はF1で切り替えられる。 */
    UiRuntime::BringGameToFront();
    DeveloperUi::RegisterDraw([this]() { DrawFieldSettings(); });
    LoadFieldPlacementSettings();
    m_editMapScale = m_mapScale;
    m_editPlayerStart = m_playerStart;
    m_editGuardians = m_guardians;
    m_editStructures = m_structures;
    m_player = m_playerStart;
    /** @details （詳細）HUDのImGui呼び出しはUiRuntime::RenderのNewFrame後に行う。 */
    m_objectiveHud.Load();
    /** @details （詳細）目標矢印はフィールドの保持中も画像を共有し、毎フレーム読み直さない。 */
    m_objectiveArrowTexture.Load("assets/UI/Objective/objective_arrow_gold.png");
    UiRuntime::RegisterHUD([this]() { DrawMiniMap(); DrawObjectiveHud(); DrawTutorialHud(); DrawEncounterTransition(); });
    if (GameSession::Campaign().fadeInOnReturn)
    {
        m_returnFade=0.45f;
        GameSession::Campaign().fadeInOnReturn=false;
    }
    BoxDrawerInit();
    LineDrawerInit();
    m_camera.Init();
    /** @details （詳細）旧フィールドの見た目と床・壁に同じ変換を使う。 */
    m_mapMesh.Load("assets/model/map/source/new_map_draw2.obj", "assets/model/map/source/");
    m_mapRenderer.Init(m_mapMesh);
    /** @details （詳細）背景はtools/generate_field_minimap.pyでこの表示用OBJから生成する。
     * 床コリジョンには存在しない外壁や装飾も含め、画像と同じXZ範囲を対応付ける。 */
    m_miniMapLocalMin = Vector2(FLT_MAX, FLT_MAX);
    m_miniMapLocalMax = Vector2(-FLT_MAX, -FLT_MAX);
    for (const auto& vertex : m_mapMesh.GetVertices())
    {
        m_miniMapLocalMin.x = (std::min)(m_miniMapLocalMin.x, vertex.Position.x);
        m_miniMapLocalMin.y = (std::min)(m_miniMapLocalMin.y, vertex.Position.z);
        m_miniMapLocalMax.x = (std::max)(m_miniMapLocalMax.x, vertex.Position.x);
        m_miniMapLocalMax.y = (std::max)(m_miniMapLocalMax.y, vertex.Position.z);
    }
    m_arrowMesh.Load("assets/model/obj/Arrrow.obj", "assets/model/obj/");
    m_arrowRenderer.Init(m_arrowMesh);
    m_arrowTrail.Initialize();
    /** @details （詳細）旧フィールドで使用していた塔とネクサスのモデルを読み直す。 */
    constexpr const char* structurePaths[] = {
        "assets/model/tower/tower.obj", "assets/model/nexus/nexus.obj"};
    constexpr const char* texturePaths[] = {
        "assets/model/tower/", "assets/model/nexus/"};
    for (int i=0; i<2; ++i)
    {
        m_structureMeshes[i].Load(structurePaths[i], texturePaths[i]);
        m_structureRenderers[i].Init(m_structureMeshes[i]);
        const auto& vertices = m_structureMeshes[i].GetVertices();
        if (vertices.empty()) continue;
        float low = vertices.front().Position.y, high = low;
        for (const auto& vertex : vertices)
        {
            low = (std::min)(low, vertex.Position.y);
            high = (std::max)(high, vertex.Position.y);
        }
        m_structureScale[i] = high > low ? (i == 0 ? kTowerModelHeight : kNexusModelHeight)/(high-low) : 1.0f;
        m_structureYOffset[i] = -low*m_structureScale[i];
    }
    /** @details （詳細）地形・床・壁のすべてに同一の拡大と位置を適用する。 */
    m_mapWorld = Matrix4x4::CreateScale(m_mapScale) * Matrix4x4::CreateTranslation(0,54,0);
    /** @details （詳細）地形の最も低い位置より下に森を敷き、画像の輪郭と同じ範囲で外周の影を作る。 */
    float modelMinY = FLT_MAX, modelMaxY = -FLT_MAX;
    for (const auto& vertex : m_mapMesh.GetVertices())
    {
        modelMinY = (std::min)(modelMinY, vertex.Position.y);
        modelMaxY = (std::max)(modelMaxY, vertex.Position.y);
    }
    if (!m_mapMesh.GetVertices().empty())
        m_backdrop.Initialize(Vector3(m_miniMapLocalMin.x, modelMinY, m_miniMapLocalMin.y),
            Vector3(m_miniMapLocalMax.x, modelMaxY, m_miniMapLocalMax.y), m_mapWorld);
    CStaticMesh floorMesh;
    floorMesh.Load("assets/model/map/source/new_map_floor5_collision.obj", "assets/model/map/source/", false);
    m_floorCollision.Build(&floorMesh, m_mapWorld);
    CStaticMesh wallMesh;
    wallMesh.Load("assets/model/map/source/new_map_wall3_collision.obj", "assets/model/map/source/", false);
    m_wallCollision.Build(&wallMesh, m_mapWorld);
    /** @details （詳細）表示マップと同じ変換後の床・壁から歩行ノードを作る。 */
    Vector3 low(FLT_MAX,0,FLT_MAX), high(-FLT_MAX,0,-FLT_MAX);
    float floorMinY = FLT_MAX, floorMaxY = -FLT_MAX;
    for (const auto& vertex : floorMesh.GetVertices())
    {
        const Vector3 p = Vector3::Transform(vertex.Position, m_mapWorld);
        low.x = (std::min)(low.x,p.x); low.z = (std::min)(low.z,p.z);
        high.x = (std::max)(high.x,p.x); high.z = (std::max)(high.z,p.z);
        floorMinY = (std::min)(floorMinY, p.y);
        floorMaxY = (std::max)(floorMaxY, p.y);
    }
    if (!floorMesh.GetVertices().empty())
    {
        /** @brief （概要）拡縮・移動後の床全体から、固定基準高さと安全な最小倍率を一度だけ決める。
         * @details （詳細）注視点は床の最低・最高高度の中間へ固定する。カメラ高度は基準＋400×倍率なので、
         * 「床の最高地点＋30」を下回らない倍率を逆算する。ホイールの刻み0.05単位で安全側へ切り上げる。
         * 移動先の床を毎フレーム追わないため上下に揺れず、マップ倍率を変えた再読み込み時も再計算される。 */
        m_cameraBaseHeight = (floorMinY + floorMaxY) * 0.5f;
        constexpr float groundClearance = 30.0f;
        const float minimumZoom = (floorMaxY + groundClearance - m_cameraBaseHeight) / 400.0f;
        m_cameraMinimumZoom = (std::clamp)(std::ceil(minimumZoom / 0.05f) * 0.05f, 0.1f, 1.0f);
    }
    m_cameraMin = low; m_cameraMax = high;
    m_mapReady = true;
    m_player.y = m_floorCollision.GetGroundHeight(m_player.x, m_player.z);
    for (auto& guardian : m_guardians)
        guardian.y = m_floorCollision.GetGroundHeight(guardian.x, guardian.z);
    /** @details （詳細）配置座標を待機場所として一度保持する。追跡による現在位置の更新では変更しない。 */
    m_guardianHomes=m_guardians;
    for (auto& structure : m_structures)
        structure.y = m_floorCollision.GetGroundHeight(structure.x, structure.z);

    /** @details （詳細）対戦と同じFBXとモーションを別の再生状態で共有する。 */
    /** @details （詳細）前の対戦で行った矢の骨の付け替えを解除し、探索用の元の状態に戻す。 */
    m_archerMesh.ClearBoneAttachments();
    auto& shared = SharedCharacterAssets::Instance();
    m_idleClip = shared.Animation("assets/motion/Archer/Unarmed Idle 01.fbx");
    m_runClip = shared.Animation("assets/motion/Archer/Standing Sprint Forward.fbx");
    m_attackClip = shared.Animation("assets/motion/Archer/Standing Draw Arrow.fbx");
    m_recoilClip = shared.Animation("assets/motion/Archer/Standing Aim Recoil.fbx");
    const auto& vertices = m_archerMesh.GetVertices();
    if (!vertices.empty())
    {
        float low = vertices.front().Position.y, high = low;
        for (const auto& vertex : vertices)
        {
            low = (std::min)(low, vertex.Position.y);
            high = (std::max)(high, vertex.Position.y);
        }
        /** @details （詳細）1対1と同じ旧プレイヤーモデルの当たり球を基準に、表示モデルの高さを決める。 */
        CStaticMesh referenceMesh;
        referenceMesh.Load("assets/model/car000.x", "assets/model/");
        std::vector<Vector3> referenceVertices;
        for (const auto& vertex : referenceMesh.GetVertices()) referenceVertices.push_back(vertex.Position);
        float desiredHeight = 65.0f;
        if (!referenceVertices.empty())
            desiredHeight = GM31::GE::Collision::calcBSphere(referenceVertices,SRT{}).radius*2.0f;
        float multiplier = 1.0f;
        std::ifstream modelSettings(RuntimePaths::Settings("player_model_settings.json"),std::ios::binary);
        if (modelSettings)
        {
            const std::string json((std::istreambuf_iterator<char>(modelSettings)),std::istreambuf_iterator<char>());
            ReadSetting(json,"characterScaleMultiplier",multiplier);
        }
        m_loadedModelScaleMultiplier = (std::clamp)(multiplier,0.5f,3.0f);
        m_archerScale = high > low ? desiredHeight/(high-low)*m_loadedModelScaleMultiplier : 1.0f;
        m_archerGroundOffset = -low*m_archerScale;
        /** @details （詳細）弓を含む横幅に影響されないよう、表示身長を基準に胴体の半径を決める。 */
        m_bodyHeight = (std::max)(1.0f,(high-low)*m_archerScale);
        m_bodyRadius = m_bodyHeight*0.20f;
    }
    RebuildNavigationGrid();
    if (m_idleClip)
    {
        for (auto& animation : m_characters)
        {
            animation.SetAnimationMesh(&m_archerMesh);
            animation.Init();
            animation.PlayAnimation(m_idleClip, true, 1.0f);
        }
        m_archerReady = true;
        m_playingClips.fill(m_idleClip);
    }
    if (!ShaderManager::Get<CShader>("FieldSkin"))
    {
        auto shader = std::make_unique<CShader>();
        shader->Create("shader/vertexLightingOneSkinVS.hlsl", "shader/vertexLightingPS.hlsl");
        ShaderManager::Register<CShader>("FieldSkin", std::move(shader));
    }
    if (!ShaderManager::Get<CShader>("FieldMap"))
    {
        auto shader = std::make_unique<CShader>();
        shader->Create("shader/vertexLightingVS.hlsl", "shader/vertexLightingPS.hlsl");
        ShaderManager::Register<CShader>("FieldMap", std::move(shader));
    }
    /** @details （詳細）1対1で使う静的モデル用・スキンモデル用の赤いアウトラインシェーダーを共有する。 */
    if (!ShaderManager::Get<CShader>("OutlineShader"))
    {
        auto shader = std::make_unique<CShader>();
        shader->Create("shader/outlineVS.hlsl", "shader/outlinePS.hlsl");
        ShaderManager::Register<CShader>("OutlineShader", std::move(shader));
    }
    if (!ShaderManager::Get<CShader>("OutlineSkinShader"))
    {
        auto shader = std::make_unique<CShader>();
        shader->Create("shader/outlineSkinVS.hlsl", "shader/outlinePS.hlsl");
        ShaderManager::Register<CShader>("OutlineSkinShader", std::move(shader));
    }
    /** @details （詳細）勝利時は遭遇地点へ、敗北時は開始地点へ戻る。 */
    if (GameSession::Campaign().playerHp <= 0) GameSession::Campaign().playerHp = FieldCampaignState::kCharacterMaxHp;
    if (GameSession::Campaign().returnToEncounter)
    {
        m_player.x = GameSession::Campaign().returnX;
        m_player.z = GameSession::Campaign().returnZ;
        m_player.y = m_floorCollision.GetGroundHeight(m_player.x, m_player.z);
        GameSession::Campaign().returnToEncounter = false;
    }
    /** @details （詳細）初期配置は経路外からの不正な移動とは区別し、押し戻しなしで安全な足元を確定する。 */
    m_hasSafePlayerPosition=false;
    Vector3 initialPlacement=m_player;
    if (TryGroundPlayerPosition(initialPlacement)) { m_player=initialPlacement; RecordSafePlayerPosition(); }
    else RestoreSafePlayerPosition();
    m_clickIndicator.init();
    m_clickIndicator.SetGround(&m_floorCollision);
    m_rangeIndicator.init();
    /** @details （詳細）1対1と同じ頭上HPバーを各オブジェクト用に独立して作る。 */
    for (std::size_t i=0; i<m_healthBars.size(); ++i)
    {
        m_healthBars[i]=std::make_unique<HPBar>(this);
        m_healthBars[i]->SetSize(i>=3 ? m_structureBarWidth : m_characterBarWidth,
            i>=3 ? m_structureBarSizeY : m_characterBarSizeY);
        m_healthBars[i]->SetTexture("assets/texture/HPBar_Back.png",
            i==0 ? "assets/texture/HPBar_HP.png" : "assets/texture/HPBar_Enemy_HP.png");
        m_healthBars[i]->SetDamageTrailRed(i==0);
        /** @details （詳細）建造物は100HPごとに区切り、残り攻撃回数を読み取りやすくする。 */
        if (i>=3) m_healthBars[i]->SetDividerInterval(FieldCampaignState::kAttackDamage);
        m_healthBars[i]->init();
        const int maxHp=i<3 ? FieldCampaignState::kCharacterMaxHp :
            i==3 ? FieldCampaignState::kTowerMaxHp : FieldCampaignState::kNexusMaxHp;
        const int hp=i==0 ? GameSession::Campaign().playerHp :
            i<3 ? m_guardianPreviewHp[i-1] : GameSession::Campaign().structureHp[i-3];
        m_healthBars[i]->SetMaxHP(maxHp);
        m_healthBars[i]->SetHP(hp);
        m_healthBars[i]->ResetVisual();
    }
    m_cameraFocus = Vector3(m_player.x, m_cameraBaseHeight, m_player.z);
    m_cameraTarget = m_cameraFocus;
    m_cameraFollowingTarget = false;
    m_camera.SetPosition(m_cameraFocus+Vector3(0,400,-250));
    m_camera.SetLookat(m_cameraFocus);
    m_camera.Draw();
}

void FieldScene::dispose()
{
    /** @details （詳細）シーン破棄後にHUDのラムダが古いthisを参照しないよう解除する。 */
    UiRuntime::ClearSceneCallbacks();
}

void FieldScene::OnSuspend()
{
    /** @details （詳細）対戦中の時間をフィールドのクリック応答時間へ混ぜない。 */
    m_clickReactionPending=false;
    CancelNavigationJob();
    /** @details （詳細）描画資源は保持し、他のシーンで呼ばれるImGuiの登録だけ解除する。 */
    UiRuntime::ClearSceneCallbacks();
}

void FieldScene::OnResume()
{
    CancelNavigationJob();
    /** @details （詳細）フィールドの設定・HUDを再登録する。モデルや床、壁、グリッドは再作成しない。 */
    DeveloperUi::SetFieldSettings(true);
    /** @details （詳細）対戦からフィールドへ戻る場合も、ゲーム画面を前面に戻す。 */
    UiRuntime::BringGameToFront();
    DeveloperUi::RegisterDraw([this]() { DrawFieldSettings(); });
    m_objectiveHud.Reset();
    UiRuntime::RegisterHUD([this]() { DrawMiniMap(); DrawObjectiveHud(); DrawTutorialHud(); DrawEncounterTransition(); });
    m_miniMapDragging = false;
    LoadAttackTiming();
    RefreshFieldModelSettings();
    auto& campaign = GameSession::Campaign();
    const bool won = campaign.returnToEncounter;
    if (won)
    {
        m_player.x = campaign.returnX;
        m_player.z = campaign.returnZ;
    }
    else
    {
        m_player = m_playerStart;
    }
    /** @details （詳細）勝利・敗北後の正規の配置変更は、新しい安全位置として確認し直す。
     * 古い安全位置へ巻き戻して、敗北後の開始地点への復帰を取り消さない。 */
    m_hasSafePlayerPosition=false;
    m_standingPoint.stamp.valid=false;
    Vector3 returnPlacement=m_player;
    if (TryGroundPlayerPosition(returnPlacement)) { m_player=returnPlacement; RecordSafePlayerPosition(); }
    else RestoreSafePlayerPosition();
    campaign.returnToEncounter = false;
    m_returnFade = campaign.fadeInOnReturn ? 0.45f : 0.0f;
    campaign.fadeInOnReturn = false;
    /** @details （詳細）復帰時は追従途中の目標を破棄する。敗北時は開始位置、勝利時は保持した視点を使う。 */
    if (!won) m_cameraFocus = Vector3(m_player.x, m_cameraBaseHeight, m_player.z);
    m_cameraFocus.y = m_cameraBaseHeight;
    m_cameraTarget = m_cameraFocus;
    m_cameraFollowingTarget = false;

    /** @details （詳細）前の遭遇に残った弾・経路・命中・攻撃段階を消し、次の遭遇を可能にする。 */
    m_shots.clear(); m_arrowTrail.Clear(); m_nextShotOrder = 0;
    m_path.clear(); m_searchPath.clear(); m_pathIndex = 0; m_hasMoveGoal = false;
    m_attacks = {}; m_attackMoveArmed = false; m_attackMoveActive = false; m_orderedTarget = -1;
    /** @details （詳細）復帰した生存敵は待機場所まで帰る。敗北復帰直後に追跡を再開させず、保持したマップも再生成しない。 */
    for (size_t i=0;i<m_guardianAi.size();++i)
    {
        auto& ai=m_guardianAi[i];
        ai.machine={};
        if (!campaign.guardianDefeated[i]) ai.machine.state=FieldGuardianAi::State::Return;
        ai.phase=GuardianRuntime::Phase::Idle; ai.probe.active=false;
        ai.retryRemaining=0; ai.moving=false; ai.leashReached=false; ai.routeStamp.valid=false; m_enemyPaths[i].clear();
    }
    m_hoverTarget = -1; m_selectedTarget = -1; m_selectedOutlineRemaining = 0.0f;
    m_target = AvailableTarget(); m_healProgress = 0.0f;
    m_firstImpactTime = -1.0f; m_encounterFade = -1.0f; m_time = 0.0f;
    m_encounterHold = -1.0f; m_nexusEndHold = -1.0f;
    m_playerHit = false; m_enemyHit = false; m_encounterGuardian = -1;
    m_firstHit = FieldCampaignState::FirstHit::None;
    m_guardianPreviewHp.fill(FieldCampaignState::kCharacterMaxHp);
    /** @details （詳細）対戦から戻ったHPを演出なしで反映し、前回の破片や残像を消す。 */
    for (std::size_t i=0; i<m_healthBars.size(); ++i)
    {
        if (!m_healthBars[i]) continue;
        const int hp=i==0 ? campaign.playerHp : i<3 ? m_guardianPreviewHp[i-1] : campaign.structureHp[i-3];
        m_healthBars[i]->SetHP(hp);
        m_healthBars[i]->ResetVisual();
    }
    m_clickIndicator.Reset();
    if (auto* cursor = SceneManager::GetMouseCursor()) cursor->SetCursorType(MouseCursor::CursorType::Normal);

    /** @details （詳細）共有モデルに残る対戦用の矢の接続を外し、各キャラクターの再生状態を待機へ戻す。 */
    m_archerMesh.ClearBoneAttachments();
    m_archerMesh.SetArrowVisible(false);
    if (m_archerReady && m_idleClip)
    {
        for (auto& animation : m_characters) animation.PlayAnimation(m_idleClip,true,1.0f);
        m_playingClips.fill(m_idleClip);
    }
    UpdateFieldCamera(0.0f,true);
}
