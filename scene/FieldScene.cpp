#include "../gameplay/session/GameSession.h"
#include "../ui/UiRuntime.h"
#include "../diagnostics/DeveloperUi.h"
#include "FieldScene.h"
#include "../system/scenemanager.h"
#include "../system/Inputmanager.h"
#include "../system/BoxDrawer.h"
#include "../system/SphereDrawer.h"
#include "../system/renderer.h"
#include "../system/CShader.h"
#include "../system/MeshManager.h"
#include "../system/utility.h"
#include "../system/collision.h"
#include "../system/LineDrawer.h"
#include "../system/RuntimePaths.h"
#include "../system/NavigationCache.h"
#include "../system/MatchCombatRules.h"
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
    /** @brief （概要）途中でreturnしても計測を終える、スコープ単位の処理時間計測。
     * @details （詳細）steady_clockで経過時間を測る。通常歩行中は時計を読まず、移動指示の処理だけを集計する。 */
    struct NavigationTimer
    {
        using Clock=std::chrono::steady_clock;
        double* output;
        Clock::time_point start;
        NavigationTimer(bool enabled,double& milliseconds) : output(enabled ? &milliseconds : nullptr)
        { if (output) start=Clock::now(); }
        void Stop()
        {
            if (!output) return;
            *output+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            output=nullptr;
        }
        ~NavigationTimer() { Stop(); }
    };
    constexpr float kMoveSpeed = 145.0f;
    constexpr float kGuardianPickRadiusScale = 1.5f; ///< @brief （概要）敵の選択をしやすくするクリック判定の半径倍率。
    constexpr float kTurnSpeed = 14.0f; ///< @brief （概要）向きを滑らかに変える速度。
    constexpr float kSimultaneousWindow = 0.05f;
    constexpr float kSelectedOutlineSeconds = 0.45f;
    constexpr float kHoverOutlineWidth = 0.8f;
    constexpr float kSelectedOutlineWidth = 3.5f;
    float FlatDistance(const Vector3& a, const Vector3& b)
    {
        const float x = a.x-b.x, z = a.z-b.z;
        return std::sqrt(x*x+z*z);
    }
    /** @brief （概要）固定地形の計算結果とは別に、建造物などによる現在の通行禁止と斜めの角抜けを確認する。 */
    bool DynamicNeighborOpen(NavigationGrid& grid,Node* a,Node* b)
    {
        if (!a || !b || !a->walkable || !b->walkable) return false;
        const int dx=b->x-a->x,dz=b->z-a->z;
        if (std::abs(dx)>1 || std::abs(dz)>1) return false;
        if (dx && dz)
        {
            Node* horizontal=grid.GetNode(a->x+dx,a->z);
            Node* vertical=grid.GetNode(a->x,a->z+dz);
            if (!horizontal || !vertical || !horizontal->walkable || !vertical->walkable) return false;
        }
        return true;
    }
    /** @brief （概要）1対1と同じ基準で水平移動方向をモデルの角度に変換する。 */
    float FacingYaw(const Vector3& direction)
    {
        return std::atan2(-direction.x,-direction.z);
    }
    /** @brief （概要）角度の境界をまたいでも近い方向へ滑らかに回す。 */
    float SmoothYaw(float current, float target, float dt)
    {
        const float difference = std::remainder(target-current,2.0f*PI);
        return std::remainder(current+difference*(1.0f-std::exp(-kTurnSpeed*dt)),2.0f*PI);
    }
    float ClipSpeed(const aiAnimation* clip, float seconds)
    {
        if (!clip || seconds <= 0.0f) return 1.0f;
        const double ticks = clip->mTicksPerSecond > 0 ? clip->mTicksPerSecond : 25.0;
        return static_cast<float>(clip->mDuration / ticks / seconds);
    }
    /** @brief （概要）対戦設定のJSONから指定された数値を読む。 */
    bool ReadSetting(const std::string& json, const char* key, float& value)
    {
        const std::size_t at = json.find(std::string("\"") + key + "\"");
        if (at == std::string::npos) return false;
        const std::size_t colon = json.find(':', at);
        if (colon == std::string::npos) return false;
        const char* start = json.c_str() + colon + 1;
        char* end = nullptr;
        const float parsed = std::strtof(start, &end);
        if (end == start || !std::isfinite(parsed)) return false;
        value = parsed;
        return true;
    }
}

void FieldScene::LoadAttackTiming()
{
    /** @details （詳細）1対1で保存した攻撃周期・割合・補間を探索でも使う。未保存なら対戦の初期値を使う。 */
    std::ifstream file(RuntimePaths::Settings("spacing_match_settings.json"), std::ios::binary);
    if (!file) return;
    const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    ReadSetting(json,"attackCycle",m_attackTimings[0].cycle);
    ReadSetting(json,"enemyAttackCycle",m_attackTimings[1].cycle);
    ReadSetting(json,"playerAttackPrepareRatio",m_attackTimings[0].prepare);
    ReadSetting(json,"playerAttackCommitRatio",m_attackTimings[0].commit);
    ReadSetting(json,"playerAttackRecoveryRatio",m_attackTimings[0].recovery);
    ReadSetting(json,"enemyAttackPrepareRatio",m_attackTimings[1].prepare);
    ReadSetting(json,"enemyAttackCommitRatio",m_attackTimings[1].commit);
    ReadSetting(json,"enemyAttackRecoveryRatio",m_attackTimings[1].recovery);
    ReadSetting(json,"attackEntryTransitionSeconds",m_attackEntryBlend);
    ReadSetting(json,"attackTransitionSeconds",m_attackExitBlend);
    ReadSetting(json,"locomotionTransitionSeconds",m_locomotionBlend);
    for (auto& timing : m_attackTimings)
    {
        timing.cycle = (std::clamp)(timing.cycle,0.2f,3.0f);
        timing.prepare = (std::clamp)(timing.prepare,0.05f,0.90f);
        timing.commit = (std::clamp)(timing.commit,0.05f,0.90f);
        timing.recovery = (std::clamp)(timing.recovery,0.05f,0.90f);
        const float total = timing.prepare + timing.commit + timing.recovery;
        timing.prepare /= total; timing.commit /= total; timing.recovery /= total;
    }
    m_attackEntryBlend = (std::clamp)(m_attackEntryBlend,0.0f,1.0f);
    m_attackExitBlend = (std::clamp)(m_attackExitBlend,0.0f,1.0f);
    m_locomotionBlend = (std::clamp)(m_locomotionBlend,0.0f,1.0f);
}

void FieldScene::init()
{
    LoadAttackTiming();
    /** @details （詳細）未保存の項目は従来の見た目を保ち、保存値だけを安全な範囲へ収めて復元する。 */
    std::ifstream backdropSettings(RuntimePaths::Settings("field_backdrop_settings.json"), std::ios::binary);
    if (backdropSettings)
    {
        const std::string json((std::istreambuf_iterator<char>(backdropSettings)), std::istreambuf_iterator<char>());
        float value = 0.0f;
        if (ReadSetting(json, "showForest", value)) m_backdropSettings.showForest = value >= 0.5f;
        if (ReadSetting(json, "showShadow", value)) m_backdropSettings.showShadow = value >= 0.5f;
        if (ReadSetting(json, "showMist", value)) m_backdropSettings.showMist = value >= 0.5f;
        ReadSetting(json, "brightness", m_backdropSettings.brightness);
        ReadSetting(json, "forestScale", m_backdropSettings.forestScale);
        ReadSetting(json, "shadowOpacity", m_backdropSettings.shadowOpacity);
        ReadSetting(json, "mistDensity", m_backdropSettings.mistDensity);
        m_backdropSettings.brightness = (std::clamp)(m_backdropSettings.brightness, 0.0f, 2.0f);
        m_backdropSettings.forestScale = (std::clamp)(m_backdropSettings.forestScale, 0.25f, 4.0f);
        m_backdropSettings.shadowOpacity = (std::clamp)(m_backdropSettings.shadowOpacity, 0.0f, 1.0f);
        m_backdropSettings.mistDensity = (std::clamp)(m_backdropSettings.mistDensity, 0.0f, 2.0f);
    }
    /** @details （詳細）ミニマップの表示設定だけを復元し、配置や対戦設定のファイルは変更しない。 */
    std::ifstream miniSettings(RuntimePaths::Settings("field_minimap.txt"));
    int visible = 1;
    float size = 240.0f, right = 16.0f, bottom = 16.0f;
    if (miniSettings >> visible >> size >> right >> bottom &&
        std::isfinite(size) && std::isfinite(right) && std::isfinite(bottom))
    {
        m_showMiniMap = visible != 0;
        m_miniMapSize = (std::clamp)(size, 120.0f, 500.0f);
        m_miniMapRight = (std::max)(0.0f, right);
        m_miniMapBottom = (std::max)(0.0f, bottom);
        /** @details （詳細）旧設定には倍率がないため1倍を維持し、追加値がある時だけ復元する。 */
        float widthScale = 1.0f, heightScale = 1.0f;
        if (miniSettings >> widthScale >> heightScale && std::isfinite(widthScale) && std::isfinite(heightScale))
        {
            m_miniMapCameraWidthScale = (std::clamp)(widthScale, 0.1f, 3.0f);
            m_miniMapCameraHeightScale = (std::clamp)(heightScale, 0.1f, 3.0f);
        }
    }
    /** @details （詳細）カメラ枠は縮小表示でも線が途切れにくい太線版を使い、形と金属の質感を引き継ぐ。 */
    const char* miniImages[] = {"map.png", "frame.png", "player.png", "enemy.png", "tower.png", "nexus.png", "camera_thick.png"};
    for (std::size_t i = 0; i < m_miniMapTextures.size(); ++i)
    {
        m_miniMapTextures[i].Load(std::string("assets/UI/MiniMap/") + miniImages[i]);
        m_miniMapSpriteUV[i] = Vector4(0, 0, 1, 1);
    }
    /** @details （詳細）元画像を切り直さずUVで透明余白を除き、小さい表示でも絵柄の大きさを揃える。 */
    std::ifstream miniRegions("assets/UI/MiniMap/sprite_regions.txt");
    for (auto& uv : m_miniMapSpriteUV)
    {
        Vector4 region;
        if (!(miniRegions >> region.x >> region.y >> region.z >> region.w)) break;
        if (std::isfinite(region.x) && std::isfinite(region.y) && std::isfinite(region.z) && std::isfinite(region.w) &&
            region.x >= 0 && region.y >= 0 && region.z <= 1 && region.w <= 1 && region.x < region.z && region.y < region.w)
            uv = region;
    }
    /** @details （詳細）未保存時は1対1の保存済み射程を両者の初期値とする。 */
    std::ifstream battleRange(RuntimePaths::Settings("spacing_match_settings.json"), std::ios::binary);
    if (battleRange)
    {
        const std::string json((std::istreambuf_iterator<char>(battleRange)), std::istreambuf_iterator<char>());
        float range = 185.0f;
        if (ReadSetting(json, "attackRange", range))
            m_playerAttackRange = m_enemyAttackRange = (std::clamp)(range, 50.0f, 500.0f);
    }
    /** @details （詳細）フィールド専用の保存値があれば初期値より優先する。 */
    std::ifstream fieldRange(RuntimePaths::Settings("field_attack_range.txt"));
    float playerRange = 0.0f, enemyRange = 0.0f;
    if (fieldRange >> playerRange >> enemyRange && std::isfinite(playerRange) && std::isfinite(enemyRange))
    {
        m_playerAttackRange = (std::clamp)(playerRange, 50.0f, 500.0f);
        m_enemyAttackRange = (std::clamp)(enemyRange, 50.0f, 500.0f);
    }
    LoadGuardianSettings();
    /** @details （詳細）ゲージ位置のみ独立して読み込む。旧保存データで未設定なら従来の値を保つ。
     * 全対象の値が正常な場合だけ反映し、不完全なファイルで一部だけ変わることを防ぐ。 */
    std::ifstream gaugeSettings(RuntimePaths::Settings("field_hp_gauge_offsets.txt"));
    auto loadedGaugeOffsets = m_gaugeOffsets;
    bool validGaugeOffsets = true;
    for (auto& offset : loadedGaugeOffsets)
    {
        if (!(gaugeSettings >> offset.x >> offset.y) || !std::isfinite(offset.x) || !std::isfinite(offset.y))
        {
            validGaugeOffsets = false;
            break;
        }
        offset.x = (std::clamp)(offset.x, -50.0f, 50.0f);
        offset.y = (std::clamp)(offset.y, -50.0f, 50.0f);
    }
    if (validGaugeOffsets) m_gaugeOffsets = loadedGaugeOffsets;
    /** @details （詳細）旧ファイルの位置データに続けてサイズを読む。サイズが未保存でも位置は維持する。 */
    auto loadedGaugeScales = m_gaugeScales;
    bool validGaugeScales = validGaugeOffsets;
    for (auto& scale : loadedGaugeScales)
    {
        if (!(gaugeSettings >> scale.x >> scale.y) || !std::isfinite(scale.x) || !std::isfinite(scale.y))
        {
            validGaugeScales = false;
            break;
        }
        scale.x = (std::clamp)(scale.x, 0.05f, 1.5f);
        scale.y = (std::clamp)(scale.y, 0.05f, 1.5f);
    }
    if (validGaugeScales) m_gaugeScales = loadedGaugeScales;
    DeveloperUi::SetFieldSettings(true);
    /** @details （詳細）フィールドを開くときはゲーム画面を前面にし、設定窓はF1で切り替えられる。 */
    UiRuntime::BringGameToFront();
    DeveloperUi::RegisterDraw([this]() { DrawFieldSettings(); });
    /** @details （詳細）保存した配置を読み、未保存なら既定の位置を使う。 */
    std::ifstream placement(RuntimePaths::Settings("field_positions.txt"));
    if (placement)
    {
        Vector3 start = m_playerStart;
        auto guardians = m_guardians;
        auto structures = m_structures;
        if (placement >> start.x >> start.z >> guardians[0].x >> guardians[0].z >>
            guardians[1].x >> guardians[1].z >> structures[0].x >> structures[0].z >>
            structures[1].x >> structures[1].z)
        {
            m_playerStart = start; m_guardians = guardians; m_structures = structures;
            /** @details （詳細）旧形式の配置ファイルには倍率がないため、既定値1.0を使う。 */
            float savedScale = 1.0f;
            if (placement >> savedScale && std::isfinite(savedScale))
                m_mapScale = (std::clamp)(savedScale,0.25f,1.5f);
            /** @details （詳細）HPバー設定が未保存の旧形式では既定のサイズと高さを使う。 */
            float ch=0, sh=0, cw=0, cy=0, sw=0, sy=0;
            if (placement >> ch >> sh >> cw >> cy >> sw >> sy &&
                std::isfinite(ch) && std::isfinite(sh) && std::isfinite(cw) &&
                std::isfinite(cy) && std::isfinite(sw) && std::isfinite(sy))
            {
                m_characterBarHeight=(std::clamp)(ch,0.0f,100.0f);
                m_structureBarHeight=(std::clamp)(sh,0.0f,100.0f);
                m_characterBarWidth=(std::clamp)(cw,30.0f,200.0f);
                m_characterBarSizeY=(std::clamp)(cy,8.0f,50.0f);
                m_structureBarWidth=(std::clamp)(sw,30.0f,250.0f);
                m_structureBarSizeY=(std::clamp)(sy,8.0f,50.0f);
            }
        }
    }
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

bool FieldScene::GetMouseGroundPosition(Vector3& hit) const
{
    const auto& input = CInputManager::GetInstance();
    const Matrix4x4 world = Matrix4x4::Identity;
    const auto unproject = [&](float depth)
    {
        return utility::UnprojectSimpleMath(
            Vector3(static_cast<float>(input.GetMouseX()), static_cast<float>(input.GetMouseY()), depth),
            0, 0, Application::GetWidth(), Application::GetHeight(), 0.0f, 1.0f,
            m_camera.GetProjMatrix(), m_camera.GetViewMatrix(), world);
    };
    const Vector3 nearPoint = unproject(0.0f);
    Vector3 direction = unproject(1.0f)-nearPoint;
    direction.Normalize();
    /** @details （詳細）壁の高い表面を拾うと、そのXZ座標を地面に置き直す時に画面上の位置がずれる。
     * クリック座標は床を優先し、歩けるかどうかだけを歩行グリッドで判定する。 */
    if (m_floorCollision.RayCastGround(nearPoint,direction,hit)) return true;
    /** @details （詳細）コリジョン自体のない場所でもクリック方向を得るため、固定の基準高さへ投影する。
     * ここで床を追加するわけではなく、実際の移動は到達可能ノードか障害物の手前までに制限する。 */
    if (std::abs(direction.y)<0.00001f) return false;
    const float distance=(m_cameraBaseHeight-nearPoint.y)/direction.y;
    if (distance<0 || !std::isfinite(distance)) return false;
    hit=nearPoint+direction*distance;
    return true;
}

void FieldScene::UpdateFieldCamera(float dt, bool uiCapturingInput)
{
    auto& input = CInputManager::GetInstance();
    if (!uiCapturingInput)
    {
        const LONG wheel = CDirectInput::GetInstance().GetMouseWheel();
        if (wheel > 0) m_camera.SetZoomRate(-0.05f);
        else if (wheel < 0) m_camera.SetZoomRate(0.05f);
        if (input.IsKeyPressed(DIK_SPACE))
        {
            m_cameraTarget = Vector3(m_player.x, m_cameraBaseHeight, m_player.z);
            m_cameraFollowingTarget = false;
        }
        else
        {
            /** @details （詳細）1対1の画面端40ピクセルを使い、移動量は経過時間に合わせる。 */
            const int width=Application::GetWidth(), height=Application::GetHeight();
            const float step=600.0f*dt;
            if (width > 0 && height > 0)
            {
                /** @details （詳細）1対1と同様に画面外の座標を画面端へ収めてから移動方向を判定する。 */
                const int x=(std::clamp)(input.GetMouseX(),0,width-1);
                const int y=(std::clamp)(input.GetMouseY(),0,height-1);
                Vector3 offset{};
                if (x <= 40) offset.x -= step;
                if (x >= width-40) offset.x += step;
                if (y <= 40) offset.z += step;
                if (y >= height-40) offset.z -= step;
                if (offset.LengthSquared() > 0.0f)
                {
                    /** @details （詳細）画面端操作を優先し、現在表示中の位置から動かす。
                     * 追従中の古い目標へ飛ばず、通常の画面端移動には遅れを加えない。 */
                    m_cameraTarget = m_cameraFocus + offset;
                    m_cameraFollowingTarget = false;
                }
            }
        }
    }
    if (m_cameraMin.x < m_cameraMax.x && m_cameraMin.z < m_cameraMax.z)
    {
        m_cameraTarget.x = (std::clamp)(m_cameraTarget.x, m_cameraMin.x, m_cameraMax.x);
        m_cameraTarget.z = (std::clamp)(m_cameraTarget.z, m_cameraMin.z, m_cameraMax.z);
    }
    m_cameraTarget.y = m_cameraBaseHeight;
    if (m_cameraFollowingTarget)
    {
        /** @brief （概要）ミニマップが指定した目標へ、経過時間に基づいて滑らかに近づける。
         * @details （詳細）指数関数の追従率でFPSによる速度差を抑える。約0.17秒で残り距離を5%にし、
         * 微小な距離では到着させて収束する。ドラッグ終了後も追従を継続する。 */
        const float blend = 1.0f - std::exp(-18.0f * (std::max)(0.0f, dt));
        m_cameraFocus += (m_cameraTarget - m_cameraFocus) * blend;
        if ((m_cameraTarget - m_cameraFocus).LengthSquared() < 0.0001f)
        {
            m_cameraFocus = m_cameraTarget;
            m_cameraFollowingTarget = false;
        }
    }
    else m_cameraFocus = m_cameraTarget;
    /** @details （詳細）対戦と同じ高さ400×倍率・後方距離250×倍率を、フィールドの固定基準に加える。
     * 共通カメラの下限0.1より安全な倍率が必要なら、フィールド内だけ下限を引き上げる。 */
    m_cameraFocus.y = m_cameraBaseHeight;
    if (m_camera.GetZoomRate() < m_cameraMinimumZoom)
        m_camera.SetZoomRate(m_cameraMinimumZoom - m_camera.GetZoomRate());
    const float zoom=m_camera.GetZoomRate();
    m_camera.SetLookat(m_cameraFocus);
    m_camera.SetPosition(m_cameraFocus+Vector3(0,400.0f*zoom,-250.0f*zoom));
    m_camera.Draw();
}

void FieldScene::GetMiniMapRect(Vector2& minimum, Vector2& maximum) const
{
    const float width = (std::max)(1.0f, static_cast<float>(Application::GetWidth()));
    const float height = (std::max)(1.0f, static_cast<float>(Application::GetHeight()));
    const float size = (std::min)(m_miniMapSize, (std::min)(width, height));
    const float x = (std::clamp)(width - size - m_miniMapRight, 0.0f, width - size);
    const float y = (std::clamp)(height - size - m_miniMapBottom, 0.0f, height - size);
    minimum = Vector2(x, y);
    maximum = minimum + Vector2(size, size);
}

Vector2 FieldScene::WorldToMiniMap(const Vector3& world) const
{
    Vector2 minimum, maximum;
    GetMiniMapContentRect(minimum, maximum);
    /** @details （詳細）マップ変換を逆に適用し、拡大しても背景の同じ地形へアイコンを重ねる。 */
    const Vector3 local = Vector3::Transform(world, m_mapWorld.Invert());
    const float width = (std::max)(0.001f, m_miniMapLocalMax.x - m_miniMapLocalMin.x);
    const float depth = (std::max)(0.001f, m_miniMapLocalMax.y - m_miniMapLocalMin.y);
    return Vector2(minimum.x + (local.x - m_miniMapLocalMin.x) / width * (maximum.x - minimum.x),
        minimum.y + (m_miniMapLocalMax.y - local.z) / depth * (maximum.y - minimum.y));
}

void FieldScene::GetMiniMapContentRect(Vector2& minimum, Vector2& maximum) const
{
    GetMiniMapRect(minimum, maximum);
    /** @details （詳細）金枠の幅を除いた同じ矩形を、背景・アイコン・クリックの座標変換で共用する。 */
    const float inset = (maximum.x - minimum.x) * 0.047f;
    minimum += Vector2(inset, inset);
    maximum -= Vector2(inset, inset);
}

Vector3 FieldScene::MiniMapToWorld(const Vector2& uv) const
{
    const Vector3 local(m_miniMapLocalMin.x + uv.x * (m_miniMapLocalMax.x - m_miniMapLocalMin.x), 0,
        m_miniMapLocalMax.y - uv.y * (m_miniMapLocalMax.y - m_miniMapLocalMin.y));
    return Vector3::Transform(local, m_mapWorld);
}

bool FieldScene::UpdateMiniMapInput(bool blocked)
{
    if (!m_showMiniMap || !m_mapReady || blocked || GetForegroundWindow() != Application::GetWindow())
    {
        m_miniMapDragging = false;
        return false;
    }
    auto& input = CInputManager::GetInstance();
    Vector2 minimum, maximum;
    GetMiniMapContentRect(minimum, maximum);
    const float x = static_cast<float>(input.GetMouseX()), y = static_cast<float>(input.GetMouseY());
    const bool inside = x >= minimum.x && x <= maximum.x && y >= minimum.y && y <= maximum.y;
    Vector2 outerMin, outerMax;
    GetMiniMapRect(outerMin, outerMax);
    const bool overFrame = x >= outerMin.x && x <= outerMax.x && y >= outerMin.y && y <= outerMax.y;
    const bool frameClick = overFrame && (input.IsMouseTriggered(CInputManager::MOUSE_LEFT) ||
        input.IsMouseTriggered(CInputManager::MOUSE_RIGHT));
    /** @details （詳細）金枠の上のクリックは移動先を指定せず消費し、背後の敵や地面へ伝えない。 */
    if (frameClick) m_attackMoveArmed = false;
    const bool wasDragging = m_miniMapDragging;
    /** @details （詳細）ミニマップ内で押し始めたクリックだけを受け取り、外から押したまま入っても開始しない。 */
    const bool leftClick = inside && input.IsMouseTriggered(CInputManager::MOUSE_LEFT);
    const bool rightClick = inside && input.IsMouseTriggered(CInputManager::MOUSE_RIGHT);
    if (leftClick)
    {
        m_miniMapDragging = true;
        m_attackMoveArmed = false;
    }
    if (!input.IsMousePressed(CInputManager::MOUSE_LEFT)) m_miniMapDragging = false;
    /** @details （詳細）描画と逆の座標変換を使い、ドラッグ中は地図の外へ出ても端で止める。 */
    const float u = (std::clamp)((x - minimum.x) / (maximum.x - minimum.x), 0.0f, 1.0f);
    const float v = (std::clamp)((y - minimum.y) / (maximum.y - minimum.y), 0.0f, 1.0f);
    Vector3 world = MiniMapToWorld(Vector2(u, v));
    if (m_miniMapDragging)
    {
        world.x = (std::clamp)(world.x, m_cameraMin.x, m_cameraMax.x);
        world.z = (std::clamp)(world.z, m_cameraMin.z, m_cameraMax.z);
        /** @details （詳細）ドラッグでは目標だけ更新する。カメラの実位置と行列はUpdateFieldCameraで一度だけ確定する。 */
        world.y = m_cameraBaseHeight;
        m_cameraTarget = world;
        m_cameraFollowingTarget = true;
    }
    if (rightClick)
    {
        m_attackMoveArmed = false;
        /** @details （詳細）アイコン上でも敵を指定せず、その地点への通常の経路探索移動にする。 */
        float ground = 0.0f;
        if (m_floorCollision.GetGroundHeight(world.x, world.z, ground))
        {
            world.y = ground;
            if (m_attacks[0].phase == AttackPhase::Prepare) m_attacks[0] = {};
            m_orderedTarget = -1;
            m_attackMoveActive = false;
            SetMovePath(world);
            m_clickIndicator.Show(world + Vector3(0, 0.5f, 0), false);
        }
    }
    /** @details （詳細）重ねただけなら画面端移動を妨げない。クリック・ドラッグ・終了フレームは背後へ伝えない。 */
    return frameClick || m_miniMapDragging || wasDragging;
}

void FieldScene::DrawMiniMap()
{
    if (!m_showMiniMap || !m_mapReady) return;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (!viewport) return;
    Vector2 minimum, maximum;
    GetMiniMapContentRect(minimum, maximum);
    const ImVec2 a(viewport->Pos.x + minimum.x, viewport->Pos.y + minimum.y);
    const ImVec2 b(viewport->Pos.x + maximum.x, viewport->Pos.y + maximum.y);
    Vector2 outerMin, outerMax;
    GetMiniMapRect(outerMin, outerMax);
    const ImVec2 frameMin(viewport->Pos.x + outerMin.x, viewport->Pos.y + outerMin.y);
    const ImVec2 frameMax(viewport->Pos.x + outerMax.x, viewport->Pos.y + outerMax.y);
    ImDrawList* draw = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
    const auto image = [&](int index, const ImVec2& low, const ImVec2& high, ImU32 tint = IM_COL32_WHITE)
    {
        const Vector4& uv = m_miniMapSpriteUV[index];
        if (auto* texture = m_miniMapTextures[index].GetShaderResourceView())
            draw->AddImage(reinterpret_cast<ImTextureID>(texture), low, high,
                ImVec2(uv.x, uv.y), ImVec2(uv.z, uv.w), tint);
    };
    /** @details （詳細）地形は位置合わせ済みの背景を維持し、少し落ち着いた色調でアイコンの明暗差を確保する。 */
    draw->AddRectFilled(ImVec2(frameMin.x + 3, frameMin.y + 4), ImVec2(frameMax.x + 3, frameMax.y + 4), IM_COL32(0, 0, 0, 150), 5.0f);
    draw->AddRectFilled(frameMin, frameMax, IM_COL32(9, 17, 16, 255), 4.0f);
    image(0, a, b, IM_COL32(235, 240, 234, 255));
    draw->PushClipRect(a, b, true);
    /** @details （詳細）カメラの画面四隅から地面への投影を求め、ズームに合った表示範囲を描く。 */
    ImVec2 footprint[4];
    bool valid = true;
    const float width = static_cast<float>(Application::GetWidth());
    const float height = static_cast<float>(Application::GetHeight());
    const Vector2 corners[] = {Vector2(0, 0), Vector2(width, 0), Vector2(width, height), Vector2(0, height)};
    for (int i = 0; i < 4; ++i)
    {
        const auto unproject = [&](float depth)
        {
            return utility::UnprojectSimpleMath(Vector3(corners[i].x, corners[i].y, depth),
                0, 0, Application::GetWidth(), Application::GetHeight(), 0.0f, 1.0f,
                m_camera.GetProjMatrix(), m_camera.GetViewMatrix(), Matrix4x4::Identity);
        };
        const Vector3 origin = unproject(0.0f), direction = unproject(1.0f) - origin;
        if (std::abs(direction.y) < 0.00001f) { valid = false; break; }
        /** @details （詳細）実カメラの行列から、注視点と共通のフィールド固定基準面へ投影する。 */
        const float t = (m_cameraBaseHeight - origin.y) / direction.y;
        if (t < 0.0f) { valid = false; break; }
        const Vector2 p = WorldToMiniMap(origin + direction * t);
        footprint[i] = ImVec2(viewport->Pos.x + p.x, viewport->Pos.y + p.y);
    }
    const auto drawCameraFrame = [&]()
    {
        if (!valid) return;
        /** @brief （概要）固定基準面へ投影した範囲を、従来の長方形の画像枠で表示する。
         * @details （詳細）台形へ変形せず、投影範囲を囲む長方形を画像の縦横比に合わせる。
         * 横幅・縦幅の手動倍率と保存値を維持し、以前と同じ方法でサイズを調整できるようにする。 */
        ImVec2 low = footprint[0], high = footprint[0];
        for (int i = 1; i < 4; ++i)
        {
            low.x = (std::min)(low.x, footprint[i].x); low.y = (std::min)(low.y, footprint[i].y);
            high.x = (std::max)(high.x, footprint[i].x); high.y = (std::max)(high.y, footprint[i].y);
        }
        const ImVec2 center((low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f);
        const Vector4& uv = m_miniMapSpriteUV[6];
        const float aspect = m_miniMapTextures[6].GetWidth() * (uv.z - uv.x) /
            (std::max)(1.0f, m_miniMapTextures[6].GetHeight() * (uv.w - uv.y));
        const float baseWidth = (std::max)(high.x - low.x, (high.y - low.y) * aspect);
        const float frameWidth = baseWidth * m_miniMapCameraWidthScale;
        const float frameHeight = baseWidth / aspect * m_miniMapCameraHeightScale;
        image(6, ImVec2(center.x - frameWidth * 0.5f, center.y - frameHeight * 0.5f),
            ImVec2(center.x + frameWidth * 0.5f, center.y + frameHeight * 0.5f));
    };
    const float iconScale = (outerMax.x - outerMin.x) / 240.0f;
    const auto icon = [&](int index, const Vector3& world, float size, float rotation = 0.0f)
    {
        const Vector2 p = WorldToMiniMap(world);
        const Vector4& uv = m_miniMapSpriteUV[index];
        const float sourceWidth = m_miniMapTextures[index].GetWidth() * (uv.z - uv.x);
        const float sourceHeight = m_miniMapTextures[index].GetHeight() * (uv.w - uv.y);
        const float scale = size * iconScale / (std::max)(1.0f, (std::max)(sourceWidth, sourceHeight));
        const float halfWidth = sourceWidth * scale * 0.5f, halfHeight = sourceHeight * scale * 0.5f;
        /** @details （詳細）盾・塔・結晶を縦横比を保って描く。自分の矢じりだけは実際の向きに回す。 */
        ImVec2 corners[4];
        const Vector2 offsets[] = {Vector2(-halfWidth,-halfHeight), Vector2(halfWidth,-halfHeight),
            Vector2(halfWidth,halfHeight), Vector2(-halfWidth,halfHeight)};
        for (int i = 0; i < 4; ++i)
            corners[i] = ImVec2(viewport->Pos.x + p.x + offsets[i].x * std::cos(rotation) - offsets[i].y * std::sin(rotation),
                viewport->Pos.y + p.y + offsets[i].x * std::sin(rotation) + offsets[i].y * std::cos(rotation));
        if (auto* texture = m_miniMapTextures[index].GetShaderResourceView())
        {
            ImVec2 shadow[4];
            for (int i = 0; i < 4; ++i) shadow[i] = ImVec2(corners[i].x + iconScale, corners[i].y + iconScale);
            draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture), shadow[0], shadow[1], shadow[2], shadow[3],
                ImVec2(uv.x,uv.y), ImVec2(uv.z,uv.y), ImVec2(uv.z,uv.w), ImVec2(uv.x,uv.w), IM_COL32(0,0,0,180));
            draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture), corners[0], corners[1], corners[2], corners[3],
                ImVec2(uv.x,uv.y), ImVec2(uv.z,uv.y), ImVec2(uv.z,uv.w), ImVec2(uv.x,uv.w));
        }
    };
    const auto& campaign = GameSession::Campaign();
    /** @details （詳細）視界制限は設けず、生存中の守護敵と未破壊の建造物を最初から表示する。 */
    for (int i = 0; i < 2; ++i)
        if (!campaign.guardianDefeated[i]) icon(3, m_guardians[i], 21.0f);
    if (campaign.structureHp[0] > 0) icon(4, m_structures[0], 21.0f);
    if (campaign.structureHp[1] > 0) icon(5, m_structures[1], 21.0f);
    icon(2, m_player, 24.0f, m_playerYaw + PI);
    draw->PopClipRect();
    image(1, frameMin, frameMax);
    /** @details （詳細）カメラ枠は最後に描き、移動するアイコンで枠が隠れたり現れたりしないようにする。 */
    draw->PushClipRect(a, b, true);
    drawCameraFrame();
    draw->PopClipRect();
}

int FieldScene::PickTarget() const
{
    /** @details （詳細）対戦の敵クリックと同じレイ対カプセル判定を守護敵に使う。 */
    const auto& input = CInputManager::GetInstance();
    const Matrix4x4 world = Matrix4x4::Identity;
    const auto unproject = [&](float depth)
    {
        return utility::UnprojectSimpleMath(
            Vector3(static_cast<float>(input.GetMouseX()),static_cast<float>(input.GetMouseY()),depth),
            0,0,Application::GetWidth(),Application::GetHeight(),0.0f,1.0f,
            m_camera.GetProjMatrix(),m_camera.GetViewMatrix(),world);
    };
    const Vector3 origin = unproject(0.0f);
    Vector3 direction = unproject(1.0f)-origin;
    direction.Normalize();
    const int available = AvailableTarget();
    if (available < 0) return -1;
    float distance = 0.0f;
    if (available < 2)
    {
        const Vector3 foot = m_guardians[available];
        /** @details （詳細）クリック判定だけ半径を広げ、矢の命中範囲は変えない。 */
        const auto capsule = GM31::GE::Collision::SetBoundingCapsule(
            foot+Vector3(0,m_bodyRadius,0),foot+Vector3(0,m_bodyHeight-m_bodyRadius,0),
            m_bodyRadius*kGuardianPickRadiusScale);
        return GM31::GE::Collision::CollisionRayCapsule(origin,direction,capsule,distance)
            ? available : -1;
    }
    auto sphere = GM31::GE::Collision::BoundingSphere{};
    sphere.center = m_structures[available-2]+Vector3(0,50,0);
    sphere.radius = 52.0f;
    return GM31::GE::Collision::CollisionRaySphere(origin,direction,sphere,distance)
        ? available : -1;
}

void FieldScene::RefreshNavigationCache()
{
    const uint64_t grid=m_navigationGrid.GetRevision(),floor=m_floorCollision.GetRevision(),wall=m_wallCollision.GetRevision();
    const size_t count=static_cast<size_t>(m_navigationGrid.GetWidth())*m_navigationGrid.GetHeight();
    if (floor==m_cachedFloorRevision && wall==m_cachedWallRevision && count==m_safeNodeCache.size() &&
        m_bodyRadius==m_cachedBodyRadius && m_bodyHeight==m_cachedBodyHeight)
    {
        /** @details （詳細）建造物の追加・破壊だけでは固定地形の計算を捨てない。動的な可否は利用時に別途重ねる。 */
        if (grid!=m_cachedGridRevision)
        {
            m_pathShortcutFrom=m_pathShortcutTo=0; m_pathOptimizationIndex=~size_t(0);
            m_cachedGridRevision=grid;
        }
        return;
    }
    m_staticNavigationReady=false;
    m_safeNodeCache.assign(count,0);
    m_clearanceCache.assign(count,0);
    m_safePointCache.clear();
    m_groundedNodeCache.resize(count);
    m_safeEdgeCache.assign(count,{});
    m_cachedGridRevision=grid; m_cachedFloorRevision=floor; m_cachedWallRevision=wall;
    m_cachedBodyRadius=m_bodyRadius; m_cachedBodyHeight=m_bodyHeight;
    m_pathShortcutFrom=m_pathShortcutTo=0;
    m_pathOptimizationIndex=~size_t(0);
    /** @details （詳細）探索用配列はロード・再構築時に確保し、クリック時は世代番号だけを進めて再利用する。 */
    auto& job=m_navigationJob;
    if (job.cost.size()!=count)
    {
        job.cost.resize(count); job.parent.resize(count); job.seen.assign(count,0); job.epoch=0;
        job.open.reserve(count); job.raw.reserve(count); job.reversed.reserve(count); job.smooth.reserve(count);
    }
}

void FieldScene::PrecomputeStaticNavigation()
{
    const auto begin=std::chrono::steady_clock::now();
    m_buildingStaticNavigation=true;
    const int width=m_navigationGrid.GetWidth(),height=m_navigationGrid.GetHeight();
    /** @details （詳細）まず全ノードの床と全身を計算する。次に区間を調べるので、両端の確認は再利用できる。 */
    for (int z=0;z<height;++z)
        for (int x=0;x<width;++x)
        {
            Vector3 point=m_navigationGrid.GetNode(x,z)->worldPos;
            TryGroundPlayerPosition(point);
        }
    for (int z=0;z<height;++z)
        for (int x=0;x<width;++x)
        {
            Node* from=m_navigationGrid.GetNode(x,z);
            const size_t index=static_cast<size_t>(z)*width+x;
            for (int dz=-1;dz<=1;++dz)
                for (int dx=-1;dx<=1;++dx)
                {
                    const int direction=(dz+1)*3+dx+1;
                    Node* to=m_navigationGrid.GetNode(x+dx,z+dz);
                    if (m_safeNodeCache[index]!=1 || !DynamicNeighborOpen(m_navigationGrid,from,to) ||
                        m_safeNodeCache[static_cast<size_t>(to->z)*width+to->x]!=1)
                    {
                        m_safeEdgeCache[index][direction]=2;
                        continue;
                    }
                    CanTraversePlayerSegment(from->worldPos,to->worldPos);
                }
        }
    /** @brief （概要）身体の周囲20単位まで壁がない領域を準備する。
     * @details （詳細）拡張した球が壁に触れなければ、その球に包含される身体も壁に触れない。
     * 余裕がないノードを歩行不可にはしない。そこでは従来の詳細確認を使う。 */
    for (size_t i=0;i<m_safeNodeCache.size();++i)
    {
        if (m_safeNodeCache[i]!=1) continue;
        const auto center=m_groundedNodeCache[i];
        const float axis=(std::max)(0.0f,m_bodyHeight-2*m_bodyRadius);
        const int intervals=(std::max)(1,static_cast<int>(std::ceil(axis/m_bodyRadius)));
        bool clear=true;
        for (int j=0;j<=intervals && clear;++j)
            clear=!m_wallCollision.IsBlocked(center+Vector3(0,m_bodyRadius+axis*j/intervals,0),m_bodyRadius+20.0f);
        m_clearanceCache[i]=clear ? 1 : 0;
    }
    m_buildingStaticNavigation=false;
    m_staticNavigationReady=true;
    m_staticNavigationBuildMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
}

FieldScene::CertifiedSegment FieldScene::MakeCertifiedSegment(const Vector3& start,const Vector3& end) const
{
    CertifiedSegment segment;
    segment.start=start; segment.end=end;
    segment.stamp={m_navigationGrid.GetRevision(),m_floorCollision.GetRevision(),m_wallCollision.GetRevision(),
        m_bodyRadius,m_bodyHeight,true};
    return segment;
}

bool FieldScene::IsTraversalCurrent(const TraversalStamp& stamp) const
{
    return stamp.valid && stamp.grid==m_navigationGrid.GetRevision() &&
        stamp.floor==m_floorCollision.GetRevision() && stamp.wall==m_wallCollision.GetRevision() &&
        stamp.radius==m_bodyRadius && stamp.height==m_bodyHeight;
}

bool FieldScene::IsOnCertifiedSegment(const Vector3& position,const CertifiedSegment& segment) const
{
    if (!IsTraversalCurrent(segment.stamp) || !std::isfinite(position.x) || !std::isfinite(position.z)) return false;
    const Vector3 delta(segment.end.x-segment.start.x,0,segment.end.z-segment.start.z);
    const Vector3 offset(position.x-segment.start.x,0,position.z-segment.start.z);
    constexpr float tolerance=0.001f;
    const float lengthSquared=delta.LengthSquared();
    if (lengthSquared<tolerance*tolerance) return offset.LengthSquared()<=tolerance*tolerance;
    const float t=offset.Dot(delta)/lengthSquared;
    const Vector3 closest=segment.start+delta*(std::clamp)(t,0.0f,1.0f);
    const float dx=position.x-closest.x,dz=position.z-closest.z;
    return dx*dx+dz*dz<=tolerance*tolerance;
}

bool FieldScene::TryCertifiedFloor(Vector3& position,const CertifiedSegment& segment)
{
    if (!IsOnCertifiedSegment(position,segment)) return false;
    Node* node=m_navigationGrid.GetNodeFromWorld(position);
    if (!node || !node->walkable) return false;
    const size_t index=static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
    if (index>=m_terrainWalkable.size() || !m_terrainWalkable[index]) return false;
    float height=0;
    /** @details （詳細）線分の保証があっても、実際の足元の床は毎回取得する。穴・取得失敗・不正値では進ませない。 */
    if (!m_floorCollision.GetGroundHeight(position.x,position.z,height) || !std::isfinite(height)) return false;
    position.y=height;
    return true;
}

void FieldScene::RecordSafePlayerPosition()
{
    m_standingPoint=MakeCertifiedSegment(m_player,m_player);
    m_hasSafePlayerPosition=true;
}

bool FieldScene::RestoreSafePlayerPosition()
{
    const auto restore=[&](Vector3 position)
    {
        ++m_positionRechecks;
        if (!TryGroundPlayerPosition(position)) return false;
        m_player=position;
        RecordSafePlayerPosition();
        return true;
    };
    if (m_hasSafePlayerPosition)
    {
        Vector3 lastSafe=m_standingPoint.end;
        /** @details （詳細）更新条件が同じなら床だけを確認する。変更済みなら全身の接触を再検査するが、壁からは押し出さない。 */
        if (TryCertifiedFloor(lastSafe,m_standingPoint))
        {
            m_player=lastSafe;
            RecordSafePlayerPosition();
            return true;
        }
        if (restore(lastSafe)) return true;
    }
    /** @details （詳細）地形編集などで以前の安全点も失効した場合の復旧先。開始地点自体も必ず再検査する。 */
    return restore(m_playerStart);
}

bool FieldScene::TryGroundPlayerPosition(Vector3& position)
{
    /** @details （詳細）中断できない単発判定の最大時間も、早期returnを含めて測る。 */
    struct QueryPeak
    {
        bool enabled; double& peak;
        std::chrono::steady_clock::time_point begin=std::chrono::steady_clock::now();
        ~QueryPeak() { if(enabled) peak=(std::max)(peak,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()); }
    } queryPeak{m_measuringNavigation,m_navigationMetrics.peakGroundMs};
    NavigationTimer timer(m_measuringNavigation,m_navigationMetrics.groundMs);
    if (m_measuringNavigation) ++m_navigationMetrics.nodeChecks;
    if (!std::isfinite(position.x) || !std::isfinite(position.z)) return false;
    RefreshNavigationCache();
    Node* node=m_navigationGrid.GetNodeFromWorld(position);
    if (!node) return false;
    const size_t nodeIndex=static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
    /** @details （詳細）固定ノード中心だけをキャッシュする。実際の移動中の任意位置は省略せず正確に確認する。 */
    const bool centered=node && position.x==node->worldPos.x && position.z==node->worldPos.z;
    const size_t index=centered ? static_cast<size_t>(node->z)*m_navigationGrid.GetWidth()+node->x : 0;
    /** @details （詳細）動的な障害物による不可は固定キャッシュへ書かない。破壊後も地形の事前計算を再利用する。 */
    if (!m_buildingStaticNavigation && !node->walkable) return false;
    if (centered && m_safeNodeCache[index])
    {
        if (m_measuringNavigation) ++m_navigationMetrics.nodeCacheHits;
        if (m_safeNodeCache[index]==2) return false;
        position=m_groundedNodeCache[index];
        return true;
    }
    const auto reject=[&]() { if (centered) m_safeNodeCache[index]=2; return false; };
    if (nodeIndex>=m_terrainWalkable.size() || !m_terrainWalkable[nodeIndex]) return reject();
    /** @details （詳細）同じ任意位置への再接続・再短縮は成功済みの判定を再利用する。
     * 建造物による禁止は上で毎回確認済み。固定地形・身体変更ではキャッシュ全体が破棄される。 */
    const auto pointKey=std::make_pair(position.x,position.z);
    if (!m_buildingStaticNavigation)
    {
        const auto found=m_safePointCache.find(pointKey);
        if(found!=m_safePointCache.end())
        {
            if(m_measuringNavigation) ++m_navigationMetrics.pointHits;
            position=found->second;
            return true;
        }
    }
    const auto remember=[&](const Vector3& point)
    {
        if(!m_buildingStaticNavigation)
        {
            /** @details （詳細）上限到達時は追加だけ止める。一括破棄の負荷をクリック中に発生させない。 */
            if(m_safePointCache.size()<32768) m_safePointCache.emplace(pointKey,point);
        }
    };
    float groundHeight=0;
    if (m_measuringNavigation) ++m_navigationMetrics.floorQueries;
    if (!m_floorCollision.GetGroundHeight(position.x,position.z,groundHeight) ||
        !std::isfinite(groundHeight)) return reject();
    Vector3 grounded(position.x,groundHeight,position.z);
    /** @details （詳細）実際の床は毎回確認する。水平距離＋高さ差が拡張量以内なら身体の各球が事前確認した球に収まる。
     * 壁際や高さ差の大きい地点では、この省略を使わず下の全身検査へ進む。 */
    if (nodeIndex<m_clearanceCache.size() && m_clearanceCache[nodeIndex] &&
        FlatDistance(grounded,m_groundedNodeCache[nodeIndex])+std::abs(groundHeight-m_groundedNodeCache[nodeIndex].y)<=20.0f)
    {
        if (m_measuringNavigation) ++m_navigationMetrics.clearanceHits;
        position=grounded;
        remember(grounded);
        return true;
    }
    /** @details （詳細）足元に球を置く判定ではなく、押し戻しと同じカプセル軸の球で全身を調べる。
     * グリッドは歩行可否だけを確認し、身体の半径は各球の中心から判定する。 */
    const float axisLength=(std::max)(0.0f,m_bodyHeight-2.0f*m_bodyRadius);
    const int intervals=(std::max)(1,static_cast<int>(std::ceil(axisLength/m_bodyRadius)));
    for (int i=0;i<=intervals;++i)
        if (m_wallCollision.IsBlocked(grounded+Vector3(0,m_bodyRadius+axisLength*i/intervals,0),m_bodyRadius))
            return reject();
    position=grounded;
    remember(grounded);
    if (centered) { m_safeNodeCache[index]=1; m_groundedNodeCache[index]=grounded; }
    return true;
}

bool FieldScene::CanTraversePlayerSegment(const Vector3& start,const Vector3& end)
{
    if (m_measuringNavigation) ++m_navigationMetrics.segmentChecks;
    RefreshNavigationCache();
    Node* a=m_navigationGrid.GetNodeFromWorld(start);
    Node* b=m_navigationGrid.GetNodeFromWorld(end);
    const bool centered=a && b && start.x==a->worldPos.x && start.z==a->worldPos.z &&
        end.x==b->worldPos.x && end.z==b->worldPos.z && std::abs(a->x-b->x)<=1 && std::abs(a->z-b->z)<=1;
    unsigned char* cached=nullptr;
    if (centered)
    {
        if (!DynamicNeighborOpen(m_navigationGrid,a,b)) return false;
        const size_t index=static_cast<size_t>(a->z)*m_navigationGrid.GetWidth()+a->x;
        cached=&m_safeEdgeCache[index][(b->z-a->z+1)*3+b->x-a->x+1];
        if (*cached)
        {
            if (m_measuringNavigation) ++m_navigationMetrics.edgeCacheHits;
            return *cached==1;
        }
    }
    const auto evaluate=[&]()
    {
        Vector3 previous=start;
        if (!TryGroundPlayerPosition(previous)) return false;
        const int count=(std::max)(1,static_cast<int>(std::ceil(FlatDistance(start,end)/4.0f)));
        std::vector<Node*> neighbors;
        for (int i=1;i<=count;++i)
        {
            Vector3 point=i==count ? end : start+(end-start)*(static_cast<float>(i)/count);
            /** @details （詳細）検査間隔と床・全身判定を維持する。固定の隣接区間だけ、同じ方向の検査結果を再利用する。 */
            if (!TryGroundPlayerPosition(point)) return false;
            Node* from=m_navigationGrid.GetNodeFromWorld(previous);
            Node* to=m_navigationGrid.GetNodeFromWorld(point);
            if (from!=to)
            {
                m_navigationGrid.GetNeighbors(from,neighbors);
                if (std::find(neighbors.begin(),neighbors.end(),to)==neighbors.end()) return false;
            }
            previous=point;
        }
        return true;
    };
    const bool safe=evaluate();
    if (cached && m_buildingStaticNavigation) *cached=safe ? 1 : 2;
    return safe;
}

void FieldScene::CancelNavigationJob()
{
    if(m_navigationJob.phase==NavigationJob::Phase::AuxSearch || m_navigationJob.phase==NavigationJob::Phase::AuxTrace)
    { m_connectionStatus=ConnectionStatus::Cancelled; ++m_auxCancellations; }
    m_navigationJob.phase=NavigationJob::Phase::Idle;
    m_navigationJob.probe.active=false;
    m_navigationJob.waiting=false;
    m_navigationJob.leading=false;
    m_navigationJob.extensionProbe.active=false;
    m_navigationJob.extensionWaiting=false;
}

bool FieldScene::BeginNavigationJob(const Vector3& goal,bool structure,bool retry)
{
    const Vector3 requested=goal;
    /** @details （詳細）ほぼ同じ連打は進行中の探索を利用する。対象・地形・身体が変わった指示は再利用しない。 */
    if (!retry && HasNavigationJob() && m_navigationJob.phase!=NavigationJob::Phase::Smooth &&
        m_navigationJob.structure==structure && m_navigationJob.target==(structure ? AvailableTarget() : m_orderedTarget) &&
        FlatDistance(requested,m_navigationJob.goal)<0.5f &&
        m_navigationJob.gridRevision==m_navigationGrid.GetRevision() &&
        m_navigationJob.floorRevision==m_floorCollision.GetRevision() && m_navigationJob.wallRevision==m_wallCollision.GetRevision() &&
        m_navigationJob.radius==m_bodyRadius && m_navigationJob.height==m_bodyHeight)
    { ++m_reusedNavigationRequests; return true; }
    CancelNavigationJob();
    RefreshNavigationCache();
    m_connectionStatus=ConnectionStatus::Normal;
    m_connectionAttempts=m_connectionSuccesses=m_auxExpanded=m_auxChecks=0;
    m_auxSearchMs=0;
    m_navigationMetrics={};
    m_navigationFrames=0;
    m_navigationLastSliceMs=0;
    m_requestedMoveGoal=requested;
    if (!retry) { m_moveRetryCount=0; m_moveRetryOrigin=m_player; m_routeMatchesClick=false; }
    if (!std::isfinite(requested.x) || !std::isfinite(requested.z) ||
        !m_navigationGrid.GetNodeFromWorld(m_player)) return false;
    auto& job=m_navigationJob;
    job.start=m_player; job.goal=requested; job.structure=structure;
    job.target=structure ? AvailableTarget() : m_orderedTarget;
    job.gridRevision=m_navigationGrid.GetRevision();
    job.floorRevision=m_floorCollision.GetRevision(); job.wallRevision=m_wallCollision.GetRevision();
    job.radius=m_bodyRadius; job.height=m_bodyHeight;
    job.candidateCount=0; job.candidateIndex=0; job.waiting=false; job.leadRestarts=0;
    job.leading=false; job.leadBlocked=false; job.extensionProbe.active=false; job.extensionWaiting=false;
    job.open.clear(); job.raw.clear(); job.reversed.clear(); job.smooth.clear();
    job.auxPath.clear(); job.auxUsed=false;
    if (structure) job.candidateCount=1;
    else if (Node* end=m_navigationGrid.GetNodeFromWorld(requested))
    {
        if (end->walkable) job.candidates[job.candidateCount++]=end;
        else
        {
            for (int dz=-1;dz<=1;++dz)
                for (int dx=-1;dx<=1;++dx)
                {
                    if (dx==0 && dz==0) continue;
                    Node* node=m_navigationGrid.GetNode(end->x+dx,end->z+dz);
                    if (node && node->walkable) job.candidates[job.candidateCount++]=node;
                }
            std::stable_sort(job.candidates.begin(),job.candidates.begin()+job.candidateCount,
                [&](const Node* a,const Node* b) { return FlatDistance(a->worldPos,requested)<FlatDistance(b->worldPos,requested); });
        }
    }
    /** @details （詳細）新しい指示では短い先行区間を最初に調べる。危険で止まった指示の再探索では先行を繰り返さない。 */
    /** @details （詳細）旧区間は回り道の予備として保持するが、新規指示は必ず短い方向転換の確認を優先する。 */
    Vector3 oldDirection=m_movementSegment.end-m_player; oldDirection.y=0;
    Vector3 newDirection=requested-m_player; newDirection.y=0;
    const bool retain=m_hasMoveGoal && IsTraversalCurrent(m_routeStamp) && IsOnCertifiedSegment(m_player,m_movementSegment) &&
        oldDirection.Dot(newDirection)>0;
    if (!retain) m_hasMoveGoal=false;
    job.phase=retry ? NavigationJob::Phase::Goal : NavigationJob::Phase::Lead;
    return true;
}

void FieldScene::SetMovePath(const Vector3& goal,bool retry)
{
    BeginNavigationJob(goal,false,retry);
}

bool FieldScene::SetStructureAttackPath(const Vector3& target,bool retry)
{
    return BeginNavigationJob(target,true,retry);
}

void FieldScene::BeginNavigationProbe(const Vector3& start,const Vector3& end,NavigationJob::Probe* target)
{
    auto& probe=target ? *target : m_navigationJob.probe;
    probe.start=start; probe.end=end; probe.previous=start;
    probe.cursor=0; probe.count=(std::max)(1,static_cast<int>(std::ceil(FlatDistance(start,end)/4.0f)));
    probe.safe=false; probe.active=true; probe.cacheNode=-1;
    if (m_measuringNavigation) ++m_navigationMetrics.segmentChecks;
    Node* a=m_navigationGrid.GetNodeFromWorld(start);
    Node* b=m_navigationGrid.GetNodeFromWorld(end);
    if (a && b && start.x==a->worldPos.x && start.z==a->worldPos.z &&
        end.x==b->worldPos.x && end.z==b->worldPos.z && std::abs(a->x-b->x)<=1 && std::abs(a->z-b->z)<=1)
    {
        if (!DynamicNeighborOpen(m_navigationGrid,a,b)) { probe.active=false; return; }
        probe.cacheNode=a->z*m_navigationGrid.GetWidth()+a->x;
        probe.cacheDirection=(b->z-a->z+1)*3+b->x-a->x+1;
        const auto cached=m_safeEdgeCache[probe.cacheNode][probe.cacheDirection];
        if (cached)
        {
            if (m_measuringNavigation) ++m_navigationMetrics.edgeCacheHits;
            probe.safe=cached==1; probe.active=false;
            if (probe.safe) probe.previous=m_groundedNodeCache[b->z*m_navigationGrid.GetWidth()+b->x];
        }
    }
}

void FieldScene::StepNavigationProbe(NavigationJob::Probe* target)
{
    auto& probe=target ? *target : m_navigationJob.probe;
    /** @details （詳細）終点は補間の丸め誤差を入れず元の座標を使い、隣接区間とノード中心のキャッシュを一致させる。 */
    Vector3 point=probe.cursor==probe.count ? probe.end :
        probe.start+(probe.end-probe.start)*(static_cast<float>(probe.cursor)/probe.count);
    bool valid=TryGroundPlayerPosition(point);
    if (valid && probe.cursor>0)
    {
        Node* from=m_navigationGrid.GetNodeFromWorld(probe.previous);
        Node* to=m_navigationGrid.GetNodeFromWorld(point);
        if (from!=to)
        {
            std::vector<Node*> neighbors;
            m_navigationGrid.GetNeighbors(from,neighbors);
            valid=std::find(neighbors.begin(),neighbors.end(),to)!=neighbors.end();
        }
    }
    if (valid) probe.previous=point;
    if (!valid || probe.cursor==probe.count)
    {
        probe.active=false; probe.safe=valid;
        if (probe.cacheNode>=0 && m_buildingStaticNavigation) m_safeEdgeCache[probe.cacheNode][probe.cacheDirection]=valid ? 1 : 2;
    }
    else ++probe.cursor;
}

bool FieldScene::StepLeadExtension()
{
    auto& job=m_navigationJob;
    if (!job.leading || job.leadBlocked) return false;
    auto& probe=job.extensionProbe;
    if (job.extensionWaiting)
    {
        if (probe.active) { StepNavigationProbe(&probe); return true; }
        job.extensionWaiting=false;
        /** @details （詳細）元の終点から連続して確認できた分だけ延長する。途中で障害物に当たれば、それ以降は探索経路を待つ。 */
        if (m_path.size()==1 && FlatDistance(m_moveGoal,job.extensionStart)<0.01f &&
            FlatDistance(job.extensionStart,probe.previous)>0.1f)
        {
            /** @details （詳細）延長前後が同じ直線なら、安全確認済みの2区間を1本の保証へ結合する。
             * 押し戻しなどで直線からずれていた場合は保証を作らず、移動側で再確認する。 */
            const auto extended=MakeCertifiedSegment(m_movementSegment.start,probe.previous);
            if (IsTraversalCurrent(m_movementSegment.stamp) &&
                FlatDistance(m_movementSegment.end,job.extensionStart)<=0.001f &&
                IsOnCertifiedSegment(m_movementSegment.end,extended) && IsOnCertifiedSegment(m_player,m_movementSegment))
                m_movementSegment=extended;
            else { job.leadBlocked=true; return true; }
            m_path[0]=probe.previous; m_pathIndex=0;
            m_moveGoal=probe.previous; m_hasMoveGoal=true;
            if (m_searchPath.size()==2) m_searchPath.back()=probe.previous;
        }
        if (!probe.safe) job.leadBlocked=true;
        return true;
    }
    /** @details （詳細）移動速度145に対して最大約0.66秒分の確認済み経路を先に確保する。
     * 1回の延長は32単位に限定し、到着直前にまとめて重い確認を行わない。 */
    const float room=96.0f-FlatDistance(m_player,m_moveGoal);
    if (m_path.size()!=1 || room<0.1f) return false;
    Vector3 direction=job.goal-m_moveGoal; direction.y=0;
    const float distance=direction.Length();
    const float remaining=job.target>=0 ? (std::max)(0.0f,distance-m_playerAttackRange) : distance;
    const float advance=(std::min)({32.0f,remaining,room});
    if (distance<0.1f || advance<0.1f) { job.leadBlocked=true; return false; }
    job.extensionStart=m_moveGoal; job.extensionWaiting=true;
    BeginNavigationProbe(job.extensionStart,job.extensionStart+direction*(advance/distance),&probe);
    return true;
}

void FieldScene::UpdateNavigationJob()
{
    if (!HasNavigationJob())
    {
        if (!m_hasMoveGoal || m_pathIndex+1>=m_path.size() || m_pathOptimizationIndex==m_pathIndex) return;
        /** @details （詳細）採用済みの経路を歩きながら、次の経由点の先だけを順次短縮する。新しい指示がある場合はここに入らない。 */
        auto& pending=m_navigationJob;
        pending.phase=NavigationJob::Phase::Smooth; pending.waiting=false; pending.probe.active=false;
        pending.target=m_orderedTarget; pending.structure=m_orderedTarget>=2;
        pending.goal=m_requestedMoveGoal;
        pending.gridRevision=m_navigationGrid.GetRevision(); pending.floorRevision=m_floorCollision.GetRevision();
        pending.wallRevision=m_wallCollision.GetRevision(); pending.radius=m_bodyRadius; pending.height=m_bodyHeight;
    }
    auto& job=m_navigationJob;
    if (job.target>=0 && job.target!=AvailableTarget())
    {
        CancelNavigationJob(); m_hasMoveGoal=false; m_orderedTarget=-1;
        return;
    }
    /** @details （詳細）フレームをまたぐ間に建造物・地形・身体が変われば、古い探索結果を採用せず再予約する。 */
    if (job.gridRevision!=m_navigationGrid.GetRevision() || job.floorRevision!=m_floorCollision.GetRevision() ||
        job.wallRevision!=m_wallCollision.GetRevision() || job.radius!=m_bodyRadius || job.height!=m_bodyHeight)
    {
        const Vector3 goal=job.goal;
        const bool structure=job.structure;
        BeginNavigationJob(goal,structure,true);
        return;
    }
    using Clock=std::chrono::steady_clock;
    const auto begin=Clock::now();
    /** @details （詳細）安全経路が尽きそうな場合だけ最大2msを使う。通常は1ms、短縮は移動開始後の余裕で処理する。 */
    const bool urgent=job.phase!=NavigationJob::Phase::Smooth &&
        (!m_hasMoveGoal || FlatDistance(m_player,m_movementSegment.end)<32.0f);
    const auto deadline=begin+std::chrono::microseconds(urgent ? 2000 : 1000);
    m_measuringNavigation=true;
    ++m_navigationFrames;
    if (job.phase==NavigationJob::Phase::Smooth && job.waiting && job.smoothIndex!=m_pathIndex)
    {
        job.probe.active=false; job.waiting=false;
    }
    /** @details （詳細）先行区間の補充に最大0.25msを配分し、残りは本経路の探索に使う。両方で共通の約1ms予算を守る。 */
    const auto extensionDeadline=begin+std::chrono::microseconds(250);
    {
        NavigationTimer timer(true,m_navigationMetrics.searchMs);
        while (Clock::now()<extensionDeadline && StepLeadExtension()) {}
    }
    /** @details （詳細）細かな256操作制限を撤廃し、実際の経過時間で譲る。計算済みの辺なら予算内で多くのノードを進められる。
     * 約1msは協調的な予算であり、単一の地形判定を途中で強制停止するものではない。 */
    while (HasNavigationJob() && Clock::now()<deadline)
    {
        const bool smoothing=job.phase==NavigationJob::Phase::Smooth;
        NavigationTimer auxiliary(job.phase==NavigationJob::Phase::AuxSearch || job.phase==NavigationJob::Phase::AuxTrace,m_auxSearchMs);
        NavigationTimer timer(true,smoothing ? m_navigationMetrics.smoothingMs : m_navigationMetrics.searchMs);
        if (job.probe.active) StepNavigationProbe();
        else StepNavigationJob();
    }
    m_measuringNavigation=false;
    m_navigationLastSliceMs=static_cast<float>(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
    m_navigationPeakSliceMs=(std::max)(m_navigationPeakSliceMs,m_navigationLastSliceMs);
    m_navigationMetrics.totalMs+=m_navigationLastSliceMs;
    m_navigationPeakMs=(std::max)(m_navigationPeakMs,m_navigationMetrics.totalMs);
}

void FieldScene::StepNavigationJob()
{
    using Phase=NavigationJob::Phase;
    auto& job=m_navigationJob;
    const int width=m_navigationGrid.GetWidth();
    const auto indexOf=[width](const Node* node) { return node->z*width+node->x; };
    const auto nodeAt=[&](int index) { return m_navigationGrid.GetNode(index%width,index/width); };
    const auto distanceAt=[&](int index) { return job.seen[index]==job.epoch ? job.cost[index] : FLT_MAX; };
    const auto heuristic=[&](const Node* node)
        { return job.structure ? 0.0f : FlatDistance(node->worldPos,job.candidates[job.candidateIndex]->worldPos); };
    const auto push=[&](int index,float cost,int parent)
    {
        job.seen[index]=job.epoch; job.cost[index]=cost; job.parent[index]=parent;
        job.open.emplace_back(cost+heuristic(nodeAt(index)),index);
        std::push_heap(job.open.begin(),job.open.end(),std::greater<NavigationJob::Entry>());
    };
    const auto fail=[&]()
    {
        m_hasMoveGoal=false;
        m_orderedTarget=-1;
        m_attackMoveActive=false;
        CancelNavigationJob();
    };
    const auto startRoute=[&]()
    {
        job.leading=false; job.extensionProbe.active=false; job.extensionWaiting=false;
        /** @details （詳細）A*の隣接区間は既に安全確認済み。全体の短縮を待たず、現在位置との接続を確認して採用する。 */
        /** @details （詳細）まず現在位置から直接接続し、次の経由点までの迂回を必須にしない。 */
        job.joinViaWaypoint=false;
        job.connectStart=m_player;
        job.waiting=false;
        job.joinCursor=0; job.joinBest=0; job.joinDistance=FLT_MAX;
        job.phase=Phase::JoinScan;
    };
    switch (job.phase)
    {
    case Phase::Lead:
        if (!job.waiting)
        {
            Vector3 direction=job.goal-m_player; direction.y=0;
            const float distance=direction.Length();
            /** @details （詳細）最初は8単位だけ確認して方向転換を優先する。残りは先行延長と本探索で補う。
             * 直接攻撃の指示では攻撃射程の内側まで踏み込まない。 */
            const float limit=job.target>=0 ? (std::max)(0.0f,distance-m_playerAttackRange) : distance;
            const float advance=(std::min)(8.0f,limit);
            if (distance<0.1f || advance<0.1f) { m_hasMoveGoal=false; job.phase=Phase::Goal; return; }
            job.anchor=m_player; job.waiting=true;
            BeginNavigationProbe(job.anchor,job.anchor+direction*(advance/distance));
            return;
        }
        job.waiting=false;
        if (FlatDistance(m_player,job.anchor)>0.01f)
        {
            if (++job.leadRestarts>=2) job.phase=Phase::Goal;
            return;
        }
        /** @details （詳細）区間途中で壁を検出した場合も、その直前まで確認できた短い範囲だけを使う。
         * 新しい指示の区間へ切り替え、古い指示の経路を後から採用しない。実際の歩行中の安全確認も継続する。 */
        m_pathShortcutFrom=m_pathShortcutTo=0; m_pathOptimizationIndex=~size_t(0);
        if (FlatDistance(job.anchor,job.probe.previous)>0.1f)
        {
            m_path.clear(); m_path.push_back(job.probe.previous); m_pathIndex=0;
            m_moveGoal=job.probe.previous; m_hasMoveGoal=true;
            m_pathShortcutFrom=m_pathShortcutTo=0;
            m_searchPath.clear(); m_searchPath.push_back(job.anchor); m_searchPath.push_back(job.probe.previous);
            job.leading=true; job.leadBlocked=!job.probe.safe;
            m_movementSegment=MakeCertifiedSegment(job.anchor,job.probe.previous);
            m_routeStamp=m_movementSegment.stamp;
            m_routeMatchesClick=true;
        }
        job.phase=Phase::Goal;
        return;
    case Phase::Goal:
        if (job.candidateIndex>=job.candidateCount)
        {
            if (job.structure) { fail(); return; }
            job.rayDirection=job.goal-job.start; job.rayDirection.y=0;
            job.rayLength=job.rayDirection.Length();
            if (job.rayLength<0.1f) { fail(); return; }
            job.rayDirection/=job.rayLength;
            job.rayDistance=0; job.rayLast=job.start;
            job.raw.clear(); job.raw.push_back(job.start); job.smooth.clear(); job.smooth.push_back(job.start);
            job.waiting=false; job.phase=Phase::Fallback;
            return;
        }
        if (!job.structure)
        {
            Vector3 goal=job.candidates[job.candidateIndex]->worldPos;
            if (!TryGroundPlayerPosition(goal)) { ++job.candidateIndex; return; }
        }
        ++m_navigationMetrics.searches;
        ++job.epoch;
        job.open.clear(); job.seed=0; job.waiting=false; job.phase=Phase::Seeds;
        job.auxUsed=false; job.auxPath.clear();
        return;
    case Phase::Seeds:
        if (job.waiting)
        {
            if (job.probe.safe) { push(job.next,FlatDistance(job.start,nodeAt(job.next)->worldPos),-1); ++m_connectionSuccesses; }
            job.waiting=false; ++job.seed;
        }
        if (job.seed>=9)
        {
            if(!job.open.empty()) { job.phase=Phase::Search; return; }
            /** @details （詳細）中心への直線が全て失敗した時だけ、現在位置を原点とした細かい局所探索へ移る。
             * 配列確保は不要で、各辺の安全確認は既存の分割Probeへ渡す。 */
            job.auxParent.fill(-2); job.auxHead=0; job.auxTail=1; job.auxCurrent=-1;
            const int origin=NavigationJob::auxCount/2;
            job.auxQueue[0]=origin; job.auxParent[origin]=-1; job.auxCost[origin]=0;
            job.waiting=false; m_connectionStatus=ConnectionStatus::Auxiliary;
            job.phase=Phase::AuxSearch;
            return;
        }
        if (Node* start=m_navigationGrid.GetNodeFromWorld(job.start))
        {
            Node* node=m_navigationGrid.GetNode(start->x+job.seed%3-1,start->z+job.seed/3-1);
            if (node && node->walkable)
            {
                job.next=indexOf(node); job.waiting=true;
                ++m_connectionAttempts;
                BeginNavigationProbe(job.start,node->worldPos);
                return;
            }
        }
        ++job.seed;
        return;
    case Phase::AuxSearch:
    {
        const auto point=[&](int index)
        { return job.start+Vector3((index%NavigationJob::auxWidth-10)*4.0f,0,(index/NavigationJob::auxWidth-10)*4.0f); };
        if(job.waiting)
        {
            job.waiting=false;
            if(job.probe.safe)
            {
                if(job.auxPending<0)
                {
                    /** @details （詳細）通常グリッドへ接続できた。局所の親を復元した後に本探索を再開する。 */
                    push(job.next,job.auxCost[job.auxCurrent]+FlatDistance(point(job.auxCurrent),nodeAt(job.next)->worldPos),-1);
                    job.auxTrace=job.auxCurrent; job.auxPath.clear(); job.auxUsed=true;
                    m_connectionStatus=ConnectionStatus::Connected; job.phase=Phase::AuxTrace;
                    return;
                }
                const int next=job.auxPending;
                job.auxParent[next]=job.auxCurrent;
                job.auxCost[next]=job.auxCost[job.auxCurrent]+FlatDistance(point(job.auxCurrent),point(next));
                job.auxQueue[job.auxTail++]=next;
            }
        }
        if(job.auxCurrent<0)
        {
            if(job.auxHead>=job.auxTail)
            {
                m_connectionStatus=ConnectionStatus::Exhausted;
                ++job.candidateIndex; job.phase=Phase::Goal; return;
            }
            job.auxCurrent=job.auxQueue[job.auxHead++]; job.auxNeighbor=-1; ++m_auxExpanded;
        }
        if(job.auxNeighbor<0)
        {
            job.auxNeighbor=0;
            Node* node=m_navigationGrid.GetNodeFromWorld(point(job.auxCurrent));
            if(node && node->walkable)
            {
                job.next=indexOf(node); job.auxPending=-1; job.waiting=true; ++m_auxChecks;
                BeginNavigationProbe(point(job.auxCurrent),node->worldPos); return;
            }
        }
        if(job.auxNeighbor>=9) { job.auxCurrent=-1; return; }
        const int direction=job.auxNeighbor++;
        const int dx=direction%3-1,dz=direction/3-1;
        const int x=job.auxCurrent%NavigationJob::auxWidth+dx,z=job.auxCurrent/NavigationJob::auxWidth+dz;
        if((dx==0 && dz==0) || x<0 || z<0 || x>=NavigationJob::auxWidth || z>=NavigationJob::auxWidth) return;
        const int next=z*NavigationJob::auxWidth+x;
        if(job.auxParent[next]!=-2) return;
        /** @details （詳細）失敗した辺は別の方向から到達できる可能性があるため、その点自体を禁止しない。
         * 成功した点だけ訪問済みにし、壁の反対側へ直線で飛ばすことはしない。 */
        job.auxPending=next; job.waiting=true; ++m_auxChecks;
        BeginNavigationProbe(point(job.auxCurrent),point(next));
        return;
    }
    case Phase::AuxTrace:
        if(job.auxTrace>=0)
        {
            const int index=job.auxTrace;
            job.auxPath.push_back(job.start+Vector3((index%NavigationJob::auxWidth-10)*4.0f,0,(index/NavigationJob::auxWidth-10)*4.0f));
            job.auxTrace=job.auxParent[index];
        }
        else { std::reverse(job.auxPath.begin(),job.auxPath.end()); job.phase=Phase::Search; }
        return;
    case Phase::Search:
        if (job.open.empty()) { ++job.candidateIndex; job.phase=Phase::Goal; return; }
        {
            std::pop_heap(job.open.begin(),job.open.end(),std::greater<NavigationJob::Entry>());
            const auto entry=job.open.back(); job.open.pop_back();
            Node* node=nodeAt(entry.second);
            if (entry.first>distanceAt(entry.second)+heuristic(node)+0.001f) return;
            ++m_navigationMetrics.expandedNodes;
            const bool destination=job.structure ? FlatDistance(node->worldPos,job.goal)<=m_playerAttackRange
                : node==job.candidates[job.candidateIndex];
            if (destination)
            {
                job.trace=entry.second; job.reversed.clear(); job.phase=Phase::Trace;
                return;
            }
            job.current=entry.second;
            m_navigationGrid.GetNeighbors(node,job.neighbors);
            job.neighborIndex=0; job.waiting=false; job.phase=Phase::Edge;
        }
        return;
    case Phase::Edge:
        if (job.waiting)
        {
            const float cost=distanceAt(job.current)+FlatDistance(nodeAt(job.current)->worldPos,nodeAt(job.next)->worldPos);
            if (job.probe.safe && cost<distanceAt(job.next)) push(job.next,cost,job.current);
            job.waiting=false; ++job.neighborIndex;
        }
        if (job.neighborIndex>=job.neighbors.size()) { job.phase=Phase::Search; return; }
        {
            Node* next=job.neighbors[job.neighborIndex];
            const float cost=distanceAt(job.current)+FlatDistance(nodeAt(job.current)->worldPos,next->worldPos);
            if (cost>=distanceAt(indexOf(next))) { ++job.neighborIndex; return; }
            job.next=indexOf(next); job.waiting=true;
            BeginNavigationProbe(nodeAt(job.current)->worldPos,next->worldPos);
        }
        return;
    case Phase::Trace:
        if (job.trace>=0)
        {
            job.reversed.push_back(nodeAt(job.trace)->worldPos);
            job.trace=job.parent[job.trace];
        }
        else
        {
            /** @details （詳細）安全確認済みの補助折れ線を先頭へ残す。グリッド中心まで直線化すると壁を横切るため省略しない。 */
            job.raw=job.auxUsed ? job.auxPath : std::vector<Vector3>{}; job.smooth=job.raw;
            job.reverseIndex=job.reversed.size(); job.phase=Phase::Reverse;
        }
        return;
    case Phase::Reverse:
        if (job.reverseIndex>0)
        {
            const Vector3 point=job.reversed[--job.reverseIndex];
            job.raw.push_back(point); job.smooth.push_back(point);
        }
        else if (job.raw.empty()) fail();
        else startRoute();
        return;
    case Phase::Smooth:
        /** @details （詳細）移動開始後は、次の経由点を始点とする短縮だけを先読みする。
         * 安全確認中も現在の経路で歩き続け、未確認の角を切らない。全経路の短縮完了を待たない。 */
        if (!m_hasMoveGoal || m_pathIndex+1>=m_path.size()) { CancelNavigationJob(); return; }
        if (job.waiting && job.smoothIndex!=m_pathIndex)
        {
            job.waiting=false;
        }
        if (!job.waiting)
        {
            job.smoothIndex=m_pathIndex;
            m_pathOptimizationIndex=m_pathIndex;
            /** @details （詳細）直近の曲がり角を優先し、遠方31点分の詳細検査を繰り返さない。 */
            job.smoothCandidate=(std::min)(m_pathIndex+7,m_path.size()-1);
            job.waiting=true;
            BeginNavigationProbe(m_path[job.smoothIndex],m_path[job.smoothCandidate]);
            return;
        }
        if (job.probe.safe)
        {
            m_pathShortcutFrom=job.smoothIndex; m_pathShortcutTo=job.smoothCandidate;
            job.waiting=false;
            /** @details （詳細）同じ区間を毎フレーム再確認しない。経由点に着くまで次の短縮は保留する。 */
            job.phase=Phase::Idle;
        }
        else if (job.smoothCandidate>job.smoothIndex+1)
        {
            job.smoothCandidate=job.smoothIndex+(job.smoothCandidate-job.smoothIndex)/2;
            BeginNavigationProbe(m_path[job.smoothIndex],m_path[job.smoothCandidate]);
        }
        else { job.waiting=false; job.phase=Phase::Idle; }
        return;
    case Phase::Fallback:
        if (job.waiting)
        {
            job.waiting=false;
            if (job.probe.safe)
            {
                job.rayDistance=(std::min)(job.rayLength,job.rayDistance+4.0f);
                job.rayLast=job.probe.previous; job.raw.push_back(job.rayLast); job.smooth.push_back(job.rayLast);
                if (job.rayDistance>=job.rayLength) { startRoute(); return; }
            }
            else
            {
                job.rayLow=job.rayDistance;
                job.rayHigh=(std::min)(job.rayLength,job.rayDistance+4.0f);
                job.refinements=0; job.phase=Phase::Refine;
                return;
            }
        }
        job.waiting=true;
        BeginNavigationProbe(job.rayLast,job.start+job.rayDirection*(std::min)(job.rayLength,job.rayDistance+4.0f));
        return;
    case Phase::Refine:
        if (job.waiting)
        {
            const float middle=(job.rayLow+job.rayHigh)*0.5f;
            if (job.probe.safe) { job.rayLow=middle; job.rayLast=job.probe.previous; }
            else job.rayHigh=middle;
            ++job.refinements; job.waiting=false;
        }
        if (job.refinements>=12)
        {
            if (FlatDistance(job.start,job.rayLast)<=0.1f) { fail(); return; }
            job.raw.push_back(job.rayLast); job.smooth.push_back(job.rayLast); startRoute(); return;
        }
        job.waiting=true;
        BeginNavigationProbe(job.rayLast,job.start+job.rayDirection*((job.rayLow+job.rayHigh)*0.5f));
        return;
    case Phase::JoinScan:
        /** @details （詳細）先行移動前の始点へ引き返さないよう、現在位置に近い経由点を1個ずつ探す。 */
        if (job.joinCursor<job.smooth.size())
        {
            const float distance=FlatDistance(job.connectStart,job.smooth[job.joinCursor]);
            if (distance<job.joinDistance) { job.joinDistance=distance; job.joinBest=job.joinCursor; }
            ++job.joinCursor;
        }
        else
        {
            job.connectIndex=(std::min)(job.joinBest+1,job.smooth.size()-1);
            job.connectFallback=job.joinBest;
            job.phase=Phase::Connect;
        }
        return;
    case Phase::Connect:
        /** @details （詳細）歩行中は次の経由点から完成経路へつなぐ。接続の確認中も旧経路で歩行する。 */
        if (job.waiting)
        {
            job.waiting=false;
            if (job.probe.safe) { job.phase=Phase::Commit; return; }
            /** @details （詳細）近い前方点と最寄り点の両方がつながらなければ、遠い点を延々調べず現在位置から再探索する。 */
            job.connectIndex=job.smooth.size();
        }
        if (job.connectIndex>=job.smooth.size())
        {
            if (job.connectFallback<job.smooth.size())
            {
                job.connectIndex=job.connectFallback; job.connectFallback=job.smooth.size();
                job.waiting=true; BeginNavigationProbe(job.connectStart,job.smooth[job.connectIndex]);
                return;
            }
            if (m_moveRetryCount>=2) { fail(); return; }
            ++m_moveRetryCount;
            const Vector3 goal=job.goal; const bool structure=job.structure;
            BeginNavigationJob(goal,structure,true);
            return;
        }
        job.waiting=true;
        BeginNavigationProbe(job.connectStart,job.smooth[job.connectIndex]);
        return;
    case Phase::Commit:
        /** @details （詳細）旧経路の次の点までを残して接続する。既にその点を通過した場合は現在の次の点へ合流し直す。 */
        if (job.joinViaWaypoint && (!IsTraversalCurrent(m_routeStamp) ||
            !IsOnCertifiedSegment(m_player,m_movementSegment) || FlatDistance(m_movementSegment.end,job.connectStart)>0.001f))
        { startRoute(); return; }
        if (!job.joinViaWaypoint && FlatDistance(m_player,job.connectStart)>0.01f &&
            !IsOnCertifiedSegment(m_player,MakeCertifiedSegment(job.connectStart,job.smooth[job.connectIndex])))
        {
            /** @details （詳細）接続検査中に曲がった場合だけ、次の経由点を予備の合流点にする。
             * 検査済み接続線上を進んだだけなら、その残り区間へ直ちに切り替えられる。 */
            job.joinViaWaypoint=m_hasMoveGoal && IsTraversalCurrent(m_routeStamp) && IsOnCertifiedSegment(m_player,m_movementSegment);
            job.connectStart=job.joinViaWaypoint ? m_movementSegment.end : m_player;
            job.joinCursor=0; job.joinBest=0; job.joinDistance=FLT_MAX; job.waiting=false; job.phase=Phase::JoinScan;
            return;
        }
        if (job.joinViaWaypoint)
        {
            job.smooth.insert(job.smooth.begin()+job.connectIndex,job.connectStart);
            job.connectStart=m_player;
        }
        job.connectStart=m_player;
        m_searchPath.swap(job.raw); m_path.swap(job.smooth);
        m_pathIndex=job.connectIndex; m_hasMoveGoal=m_pathIndex<m_path.size();
        if (m_hasMoveGoal) m_moveGoal=m_path.back();
        if (m_hasMoveGoal)
        {
            /** @details （詳細）接続検査の始点と終点を移動側へ渡す。A*の残りの隣接区間も同じ条件で確認済み。 */
            m_movementSegment=MakeCertifiedSegment(job.connectStart,m_path[m_pathIndex]);
            m_routeStamp=m_movementSegment.stamp;
            m_routeMatchesClick=true;
        }
        m_pathShortcutFrom=m_pathShortcutTo=0;
        m_pathOptimizationIndex=~size_t(0);
        job.waiting=false; job.phase=Phase::Smooth;
        return;
    case Phase::Idle: return;
    }
}

void FieldScene::RebuildNavigationGrid()
{
    CancelNavigationJob();
    m_routeStamp.valid=false; m_movementSegment.stamp.valid=false; m_standingPoint.stamp.valid=false;
    const auto ioStart=std::chrono::steady_clock::now();
    /** @details （詳細）変換済みコリジョンの内容・範囲・身体と判定規則を照合する。
     * 実行中だけのリビジョン番号をファイル条件には使わない。 */
    std::ostringstream signature;signature.imbue(std::locale::classic());signature<<std::setprecision(9);
    signature<<"{\"floorHash\":\""<<m_floorCollision.GetContentFingerprint()<<"\",\"wallHash\":\""<<m_wallCollision.GetContentFingerprint()
        <<"\",\"mapScale\":"<<m_mapScale<<",\"minX\":"<<m_cameraMin.x<<",\"maxX\":"<<m_cameraMax.x
        <<",\"minZ\":"<<m_cameraMin.z<<",\"maxZ\":"<<m_cameraMax.z<<",\"cellSize\":20,\"bodyRadius\":"<<m_bodyRadius
        <<",\"bodyHeight\":"<<m_bodyHeight<<",\"clearancePadding\":20,\"probeSpacing\":4,\"wallInteriors\":true}";
    const std::string conditions=signature.str();
    const auto cacheDirectory=RuntimePaths::userData/"navigation";
    std::vector<NavigationCache::Cell> cells;
    const double width=(m_cameraMax.x-m_cameraMin.x)/20.0f,height=(m_cameraMax.z-m_cameraMin.z)/20.0f;
    const bool valid=std::isfinite(width)&&std::isfinite(height)&&width>=1&&height>=1&&width<=100000&&height<=100000&&width*height<=4000000;
    const size_t count=valid ? static_cast<size_t>(width)*static_cast<size_t>(height) : 0;
    bool restored=valid && (NavigationCache::Load(cacheDirectory,conditions,count,cells) ||
        NavigationCache::Load(RuntimePaths::root/"assets/SaveDate/navigation",conditions,count,cells));
    if(restored)
    {
        std::vector<float> heights;std::vector<bool> terrain;heights.reserve(count);terrain.reserve(count);
        for(const auto& cell:cells){heights.push_back(cell.height);terrain.push_back(cell.walkable);}
        restored=m_navigationGrid.RestoreStatic(m_wallCollision,m_cameraMin.x,m_cameraMax.x,m_cameraMin.z,m_cameraMax.z,20,heights,terrain);
    }
    m_navigationCacheIoMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-ioStart).count();
    /** @details （詳細）建造物を登録する前の地形だけを復元・保存する。現在の破壊状態は最後に重ねる。 */
    if(!restored)
    {
        if (m_cameraMin.x < m_cameraMax.x && m_cameraMin.z < m_cameraMax.z)
            m_navigationGrid.Build(m_floorCollision,m_wallCollision,m_cameraMin.x,m_cameraMax.x,
                m_cameraMin.z,m_cameraMax.z,20.0f,m_bodyRadius,true);
        m_terrainWalkable.clear();
        for (int z=0; z<m_navigationGrid.GetHeight(); ++z)
            for (int x=0; x<m_navigationGrid.GetWidth(); ++x)
                m_terrainWalkable.push_back(m_navigationGrid.GetNode(x,z)->walkable);
        /** @details （詳細）建造物の通行禁止とは分離し、固定地形と身体サイズの通行情報をロード中にすべて作る。 */
        m_cachedFloorRevision=~uint64_t(0);
        RefreshNavigationCache();
        PrecomputeStaticNavigation();
        cells.clear();cells.reserve(m_terrainWalkable.size());
        for(size_t i=0;i<m_terrainWalkable.size();++i)
        {
            const auto* node=m_navigationGrid.GetNode(static_cast<int>(i)%m_navigationGrid.GetWidth(),static_cast<int>(i)/m_navigationGrid.GetWidth());
            NavigationCache::Cell cell;cell.walkable=m_terrainWalkable[i];cell.height=node->worldPos.y;
            cell.safe=m_safeNodeCache[i];cell.ground=cell.safe==1 ? m_groundedNodeCache[i].y : 0;
            cell.clear=m_clearanceCache[i];cell.edges=m_safeEdgeCache[i];cells.push_back(cell);
        }
        const auto saveStart=std::chrono::steady_clock::now();
        const bool saved=NavigationCache::Save(cacheDirectory,conditions,cells);
        m_navigationCacheIoMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-saveStart).count();
        m_navigationCacheStatus=saved ? reinterpret_cast<const char*>(u8"再生成・保存完了（初回／条件不一致／欠損・破損）") : reinterpret_cast<const char*>(u8"再生成完了・保存失敗（メモリ上の結果を使用）");
    }
    else
    {
        m_cachedFloorRevision=~uint64_t(0);RefreshNavigationCache();
        m_terrainWalkable.resize(count);
        for(size_t i=0;i<count;++i)
        {
            const auto& c=cells[i];const auto* n=m_navigationGrid.GetNode(static_cast<int>(i)%m_navigationGrid.GetWidth(),static_cast<int>(i)/m_navigationGrid.GetWidth());
            m_terrainWalkable[i]=c.walkable;m_safeNodeCache[i]=c.safe;m_clearanceCache[i]=c.clear;m_safeEdgeCache[i]=c.edges;
            m_groundedNodeCache[i]=Vector3(n->worldPos.x,c.ground,n->worldPos.z);
        }
        m_staticNavigationReady=true;m_staticNavigationBuildMs=0;
        m_navigationCacheStatus=reinterpret_cast<const char*>(u8"条件・整合性を検証してファイルから復元");
    }
    for (int i=0; i<2; ++i)
        if (GameSession::Campaign().structureHp[i] > 0)
            m_navigationGrid.AddObstacle(m_structures[i],40.0f);
    /** @details （詳細）構築直後にキャッシュの器を用意し、最初のクリックに初期確保を集中させない。 */
    RefreshNavigationCache();
}

int FieldScene::AvailableTarget() const
{
    const auto& state = GameSession::Campaign();
    if (!state.guardianDefeated[0]) return 0;
    if (state.structureHp[0] > 0) return 2;
    if (!state.guardianDefeated[1]) return 1;
    if (state.structureHp[1] > 0) return 3;
    return -1;
}

FieldScene::PlacementStatus FieldScene::CheckPlacement(std::size_t index, Vector3& position)
{
    /** @details （詳細）床がない場合は現在の対応オブジェクトの高さに仮表示する。 */
    const bool player=index==0;
    const bool guardian=index==1 || index==2;
    const std::size_t objectIndex=guardian ? index-1 : player ? 0 : index-3;
    position=player ? m_editPlayerStart : guardian ? m_editGuardians[objectIndex] : m_editStructures[objectIndex];
    float ground = 0.0f;
    if (!m_floorCollision.GetGroundHeight(position.x,position.z,ground))
    {
        position.y = player ? m_player.y : guardian ? m_guardians[objectIndex].y : m_structures[objectIndex].y;
        return PlacementStatus::NoFloor;
    }
    position.y = ground;
    if (position.x < m_cameraMin.x || position.x >= m_cameraMax.x ||
        position.z < m_cameraMin.z || position.z >= m_cameraMax.z)
        return PlacementStatus::OutsideGrid;
    const Node* node = m_navigationGrid.GetNodeFromWorld(position);
    if (!node) return PlacementStatus::OutsideGrid;
    const std::size_t cell=static_cast<std::size_t>(node->z)*m_navigationGrid.GetWidth()+node->x;
    const float radius=guardian || player ? m_bodyRadius : 40.0f;
    /** @details （詳細）地形と壁を確認し、保存予定の建造物も他の配置から避ける。 */
    if (cell>=m_terrainWalkable.size() || !m_terrainWalkable[cell] || m_wallCollision.IsBlocked(position,radius))
        return PlacementStatus::Blocked;
    for (std::size_t i=0; i<m_editStructures.size(); ++i)
    {
        if (!guardian && !player && i==objectIndex) continue;
        if (GameSession::Campaign().structureHp[i] <= 0) continue;
        if (FlatDistance(position,m_editStructures[i]) < radius+40.0f)
            return PlacementStatus::StructureOverlap;
    }
    return PlacementStatus::Valid;
}

void FieldScene::StartAttack(bool player, int target)
{
    if (target < 0) return;
    const int actor = player ? 0 : target+1;
    if (actor < 0 || actor >= static_cast<int>(m_characters.size()) ||
        m_attacks[actor].phase != AttackPhase::Ready)
        return;
    /** @details （詳細）1対1と同じく攻撃開始時に周期から3つの秒数を確定する。 */
    const auto& timing = m_attackTimings[player ? 0 : 1];
    auto& attack = m_attacks[actor];
    attack.phase = AttackPhase::Prepare;
    attack.target = target;
    attack.prepare = timing.cycle*timing.prepare;
    attack.commit = timing.cycle*timing.commit;
    attack.recovery = timing.cycle-attack.prepare-attack.commit;
    attack.remaining = attack.prepare;
    if (!player)
    {
        /** @details （詳細）攻撃開始時に照準方向を確定し、攻撃終了まで更新しない。 */
        const Vector3 direction = m_player-m_guardians[target];
        if (direction.x*direction.x+direction.z*direction.z > 0.0001f)
            m_guardianTargetYaw[target] = FacingYaw(direction);
    }
    if (player) { CancelNavigationJob(); m_path.clear(); m_hasMoveGoal = false; }
}

void FieldScene::UpdateCharacterAnimations(float dt)
{
    if (!m_archerReady) return;
    for (int actor=0; actor<3; ++actor)
    {
        const auto& attack = m_attacks[actor];
        const bool drawing = attack.phase == AttackPhase::Prepare || attack.phase == AttackPhase::Commit;
        const bool recovering = attack.phase == AttackPhase::Recovery;
        const bool running = !drawing && (actor == 0 ? m_hasMoveGoal : m_guardianAi[actor-1].moving);
        const aiAnimation* clip = drawing && m_attackClip ? m_attackClip :
            recovering && !running && m_recoilClip ? m_recoilClip :
            running && m_runClip ? m_runClip : m_idleClip;
        if (!clip) continue;
        const float drawDuration = attack.prepare+attack.commit;
        /** @details （詳細）後スキ中に移動しても、歩行には攻撃の再生時間を適用しない。 */
        const bool walkingClip = running && clip == m_runClip;
        const float duration = drawing ? drawDuration : recovering && !walkingClip ? attack.recovery : 0.0f;
        if (clip != m_playingClips[actor])
        {
            /** @details （詳細）攻撃への入り・反動への接続・待機への戻りを対戦と同じ補間設定でつなぐ。 */
            const float blend = drawing ? (std::min)(m_attackEntryBlend,drawDuration) :
                recovering ? (std::min)(m_attackExitBlend,attack.recovery) :
                (m_playingClips[actor] == m_runClip || m_playingClips[actor] == m_idleClip ?
                    m_locomotionBlend : m_attackExitBlend);
            /** @details （詳細）歩行は後スキの残り時間に関係なく通常速度でループする。 */
            m_characters[actor].PlayAnimation(clip,walkingClip || (!drawing && !recovering),
                duration > 0.0f ? ClipSpeed(clip,duration) : 1.0f,
                running,blend);
            m_playingClips[actor] = clip;
        }
        m_characters[actor].Update(dt);
        /** @details （詳細）引く動作は攻撃前＋攻撃確定、反動は後スキの進行率に直接同期する。 */
        if (drawing && drawDuration > 0.0f)
        {
            const float left = attack.phase == AttackPhase::Prepare ? attack.remaining+attack.commit : attack.remaining;
            m_characters[actor].SetNormalizedTime((std::clamp)(1.0f-left/drawDuration,0.0f,1.0f));
        }
        else if (recovering && attack.recovery > 0.0f && !running)
            m_characters[actor].SetNormalizedTime((std::clamp)(1.0f-attack.remaining/attack.recovery,0.0f,1.0f));
    }
}

/** @brief （概要）フィールド操作を実際に試しながら読める案内を表示する。
 * @details （詳細）小さいウィンドウだけがマウスを受け取り、その他の場所ではゲームを操作できる。 */
void FieldScene::DrawTutorialHud()
{
    auto& tutorial=GameSession::Campaign();
    if (tutorial.tutorialStep!=FieldCampaignState::TutorialStep::Move && tutorial.tutorialStep!=FieldCampaignState::TutorialStep::Attack) return;
    const ImGuiViewport* viewport=ImGui::GetMainViewport();
    if (!viewport) return;
    const auto text=[](const auto* value) { return reinterpret_cast<const char*>(value); };
    const float width=(std::min)(460.0f,viewport->Size.x*0.60f);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x+(viewport->Size.x-width)*0.5f,viewport->Pos.y+18.0f));
    ImGui::SetNextWindowSize(ImVec2(width,0));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(0.05f,0.08f,0.06f,0.94f));
    ImGui::PushStyleColor(ImGuiCol_Border,ImVec4(0.72f,0.54f,0.25f,1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,2.0f);
    ImGui::Begin("###FieldTutorial",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::TextColored(ImVec4(0.95f,0.79f,0.42f,1),"%s",text(u8"探索の手引き"));
    ImGui::Separator();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width-35.0f);
    if (tutorial.tutorialStep==FieldCampaignState::TutorialStep::Move)
        ImGui::TextWrapped("%s",text(u8"地面を右クリックして移動しましょう。画面端にカーソルを寄せるとカメラも動かせます。"));
    else if (!tutorial.tutorialArrowFired)
        ImGui::TextWrapped("%s",text(u8"守備敵を右クリックして通常攻撃しましょう。射程外なら近づいてから矢を放ちます。"));
    else
        ImGui::TextWrapped("%s",text(u8"矢が敵に当たるか、敵の矢が自分に当たると1対1が始まります。"));
    ImGui::PopTextWrapPos();
    if (ImGui::Button(text(u8"チュートリアルをスキップ"))) tutorial.tutorialStep=FieldCampaignState::TutorialStep::Disabled;
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

void FieldScene::Fire(bool player, int target, const Vector3& direction, float firstFrameTime)
{
    if (target < 0) return;
    /** @details （詳細）敵への発射を確認しても、着弾するまで案内は閉じない。 */
    if (player && target < 2 && GameSession::Campaign().tutorialStep==FieldCampaignState::TutorialStep::Attack)
        GameSession::Campaign().tutorialArrowFired=true;
    Shot shot{};
    shot.fromPlayer = player;
    shot.order = ++m_nextShotOrder;
    shot.target = target;
    shot.position = player ? m_player + Vector3(0,25,0) : m_guardians[target] + Vector3(0,25,0);
    shot.direction = direction;
    shot.life = 1.0f;
    shot.firstFrameTime = firstFrameTime;
    m_shots.push_back(shot);
}

void FieldScene::update(uint64_t delta)
{
    const Vector3 tutorialPreviousPosition=m_player;
    /** @brief （概要）HP演出は描画回数ではなく更新終了時の経過時間で進める。
     * @details （詳細）遭遇演出などの早期returnでも、最新HPの反映後に一度だけ実行する。 */
    const auto finishBars=[this,delta,tutorialPreviousPosition](void*)
    {
        /** @details （詳細）クリックだけではなく、安全判定を通った実際の移動距離で次の案内へ進める。 */
        auto& tutorial=GameSession::Campaign();
        if (tutorial.tutorialStep==FieldCampaignState::TutorialStep::Move)
        {
            tutorial.tutorialMoveDistance+=FlatDistance(tutorialPreviousPosition,m_player);
            if (tutorial.tutorialMoveDistance>=20.0f) tutorial.tutorialStep=FieldCampaignState::TutorialStep::Attack;
        }
        /** @details （詳細）移動・着弾・攻略状態を反映し終えた時点で更新する。早期returnでも暗転中の案内を確実に隠す。 */
        UpdateObjectiveHud((std::min)(0.05f,static_cast<float>(delta)/1000000.0f));
        const auto& campaign=GameSession::Campaign();
        for(size_t i=0;i<m_healthBars.size();++i)
        {
            if(!m_healthBars[i]) continue;
            const int hp=i==0 ? (campaign.encounterPending ? campaign.encounter.playerHp : campaign.playerHp) :
                i<3 ? m_guardianPreviewHp[i-1] : campaign.structureHp[i-3];
            m_healthBars[i]->SetHP(hp);
            m_healthBars[i]->update(delta);
        }
    };
    std::unique_ptr<void,decltype(finishBars)> barUpdate(this,finishBars);
    const float dt = (std::min)(0.05f, static_cast<float>(delta)/1000000.0f);
    m_time += dt;
    auto& input = CInputManager::GetInstance();
    auto& state = GameSession::Campaign();
    if (m_nexusEndHold >= 0.0f)
    {
        m_nexusEndHold -= dt;
        /** @details （詳細）結果画面への移動は、最後の目標が達成表示から退場するまで待つ。
         * 演出時間を調整しても途中で切れず、パネルを非表示にした場合は待たない。 */
        if (m_nexusEndHold <= 0.0f)
        {
            m_nexusEndHold=0;
            if (m_objectiveHud.IsCompletionAnimationFinished()) SceneManager::SetCurrentScene("ResultScene");
        }
        return;
    }
    if (m_encounterHold >= 0.0f)
    {
        /** @details （詳細）同時命中の確定後、HP減少を見せてから暗転する。 */
        m_encounterHold -= dt;
        if (m_encounterHold <= 0.0f) { m_encounterHold = -1.0f; m_encounterFade = 0.0f; }
        return;
    }
    /** @details （詳細）遭遇確定後は操作を止めて暗転し、暗転完了後に対戦を読み込む。 */
    if (m_encounterFade >= 0.0f)
    {
        m_encounterFade += dt;
        if (m_encounterFade >= 0.45f)
        {
            state.returnX=m_player.x; state.returnZ=m_player.z;
            SceneManager::SetCurrentScene("BattleScene");
        }
        return;
    }
    if (m_returnFade > 0.0f)
    {
        m_returnFade=(std::max)(0.0f,m_returnFade-dt);
        return;
    }
    m_arrowTrail.Advance(dt);
    /** @details （詳細）描画に使うカメラを先に確定し、同じ行列からクリック地点を求める。 */
    const bool settingsCapturingMouse = UiRuntime::WantCaptureMouse() || ImGui::GetIO().WantTextInput;
    /** @details （詳細）ミニマップ操作を先に処理し、同じクリックで背後の敵選択や移動をしない。 */
    const bool miniMapCapturingMouse = UpdateMiniMapInput(settingsCapturingMouse);
    const bool uiCapturingMouse = settingsCapturingMouse || miniMapCapturingMouse;
    UpdateFieldCamera(dt,uiCapturingMouse);
    const bool hasMouseGround = GetMouseGroundPosition(m_mouseWorld);
    m_clickIndicator.update(delta);
    m_hoverTarget = uiCapturingMouse ? -1 : PickTarget();
    m_selectedOutlineRemaining = (std::max)(0.0f,m_selectedOutlineRemaining-dt);
    if (m_selectedTarget != AvailableTarget())
    {
        m_selectedTarget = -1;
        m_selectedOutlineRemaining = 0.0f;
    }

    /** @details （詳細）攻撃時間の更新→最新入力→探索→移動の順に処理する。
     * 新規入力で用意できた区間を同じフレームで歩く。フレーム開始時に攻撃で拘束されていた場合は移動させない。 */
    const bool attackMovementLocked=m_attacks[0].phase==AttackPhase::Prepare || m_attacks[0].phase==AttackPhase::Commit;
    const int target = AvailableTarget();
    m_target = target;
    /** @details （詳細）攻撃段階を進める前に帰還条件を評価し、攻撃前の中断と確定後の維持を区別する。 */
    UpdateGuardians(dt);
    const Vector3 targetPos = target < 0 ? m_player :
        (target < 2 ? m_guardians[target] : m_structures[target-2]);
    /** @details （詳細）攻撃前に対象が射程を出ると不発にする。攻撃確定後は射程外でも発射する。 */
    for (int actor=0; actor<3; ++actor)
    {
        auto& attack = m_attacks[actor];
        if (attack.phase == AttackPhase::Ready) continue;
        const bool fromPlayer = actor == 0;
        const int attackedTarget = attack.target;
        if (attackedTarget != AvailableTarget())
        {
            if (attack.phase == AttackPhase::Recovery)
            {
                attack.remaining -= dt;
                if (attack.remaining <= 0.0f) attack = {};
            }
            else attack = {};
            continue;
        }
        const Vector3 source = fromPlayer ? m_player : m_guardians[attackedTarget];
        const Vector3 destination = fromPlayer ?
            (attackedTarget < 2 ? m_guardians[attackedTarget] : m_structures[attackedTarget-2]) : m_player;
        if (attack.phase == AttackPhase::Prepare &&
            FlatDistance(source,destination) > (fromPlayer ? m_playerAttackRange : m_enemyAttackRange))
        {
            attack = {};
            continue;
        }
        float remainingStep = dt;
        for (int transition=0; transition<3 && attack.phase != AttackPhase::Ready; ++transition)
        {
            const float consumed = (std::min)(remainingStep,attack.remaining);
            attack.remaining -= consumed;
            remainingStep -= consumed;
            if (attack.remaining > 0.000001f) break;
            if (attack.phase == AttackPhase::Prepare)
            {
                attack.phase = AttackPhase::Commit;
                attack.remaining = attack.commit;
            }
            else if (attack.phase == AttackPhase::Commit)
            {
                /** @details （詳細）1対1と同じ攻撃確定終了時に矢を生成し、飛行後は必中で追尾する。 */
                Vector3 direction = destination-source; direction.y = 0.0f;
                if (direction.LengthSquared() > 0.001f)
                {
                    direction.Normalize();
                    Fire(fromPlayer,attackedTarget,direction,remainingStep);
                }
                attack.phase = AttackPhase::Recovery;
                attack.remaining = attack.recovery;
            }
            else attack = {};
            if (remainingStep <= 0.0f) break;
        }
    }
    if (!uiCapturingMouse && input.IsKeyTriggered(DIK_A)) m_attackMoveArmed = true;
    const bool rightClick = !uiCapturingMouse && input.IsMouseTriggered(CInputManager::MOUSE_RIGHT);
    const bool attackMoveClick = !uiCapturingMouse && m_attackMoveArmed &&
        input.IsMouseTriggered(CInputManager::MOUSE_LEFT);
    if (rightClick || attackMoveClick)
    {
        /** @details （詳細）最新クリックで測定を開始する。移動不要の指示は下で測定対象から除く。 */
        m_clickReactionStart=std::chrono::steady_clock::now();
        m_clickReactionPending=true;
        m_attackMoveArmed = false;
        const int picked = m_hoverTarget;
        if (picked >= 0)
        {
            CancelNavigationJob();
            /** @details （詳細）攻撃前の別対象への指示は中断するが、確定後の矢は発射する。 */
            if (m_attacks[0].phase == AttackPhase::Prepare && m_orderedTarget != picked)
                m_attacks[0] = {};
            m_attackMoveActive = false;
            /** @details （詳細）直接クリックした瞬間から太くし、時間経過でホバー幅へ戻す。 */
            m_selectedTarget = picked;
            m_selectedOutlineRemaining = kSelectedOutlineSeconds;
            m_orderedTarget = picked;
            if (FlatDistance(m_player,targetPos) > m_playerAttackRange)
            {
                /** @details （詳細）建造物は中心が歩行不可のため、射程内の最短地点へ移動する。 */
                if (picked >= 2)
                {
                    if (!SetStructureAttackPath(targetPos)) m_orderedTarget = -1;
                }
                else SetMovePath(targetPos);
            }
            else { m_path.clear(); m_hasMoveGoal = false; m_clickReactionPending=false; }
        }
        else if (hasMouseGround)
        {
            if (m_attacks[0].phase == AttackPhase::Prepare) m_attacks[0] = {};
            m_orderedTarget = -1;
            m_attackMoveActive = attackMoveClick;
            m_attackMoveClickPosition = m_mouseWorld;
            SetMovePath(m_mouseWorld);
            /** @brief （概要）移動先の補正とは別に、クリックした場所自体の歩行可否を知らせる。
             * @details （詳細）床なし・グリッド外・歩行不可は警告マーカーにする。移動ルールは変えず、代替地点にはマーカーを追加しない。 */
            const Node* clickedNode=m_navigationGrid.GetNodeFromWorld(m_mouseWorld);
            float clickedHeight=0;
            const bool blocked=!clickedNode || !clickedNode->walkable ||
                !m_floorCollision.GetGroundHeight(m_mouseWorld.x,m_mouseWorld.z,clickedHeight);
            if (blocked) m_clickIndicator.ShowBlocked(m_mouseWorld,m_cameraBaseHeight);
            else m_clickIndicator.Show(m_mouseWorld,attackMoveClick);
        }
        else m_clickReactionPending=false;
    }
    /** @details （詳細）左クリック待ちの間は対象上でも攻撃移動カーソルを優先する。 */
    if (auto* cursor = SceneManager::GetMouseCursor())
        cursor->SetCursorType(m_attackMoveArmed ? MouseCursor::CursorType::AttackMove :
            (m_hoverTarget >= 0 ? MouseCursor::CursorType::EnemyHover : MouseCursor::CursorType::Normal));
    /** @details （詳細）地面への攻撃移動では、射程内でクリック地点に最も近い対象を指定する。 */
    if (m_attackMoveActive && m_attacks[0].phase != AttackPhase::Commit)
    {
        float bestDistanceSq = FLT_MAX;
        if (target >= 0 && MatchCombat::ConsiderAttackMoveTarget(m_player, m_attackMoveClickPosition,
            targetPos, m_playerAttackRange, bestDistanceSq))
        {
            m_attackMoveActive = false;
            m_orderedTarget = target;
            CancelNavigationJob();
            m_path.clear();
            m_hasMoveGoal = false;
        }
        else if (!m_hasMoveGoal && !HasNavigationJob()) m_attackMoveActive = false;
    }
    if (m_orderedTarget >= 0 && m_orderedTarget != target)
        m_orderedTarget = -1;
    if (m_orderedTarget == target && target >= 0)
    {
        if (FlatDistance(m_player,targetPos) > m_playerAttackRange && !m_hasMoveGoal && !HasNavigationJob())
        {
            if (target >= 2)
            {
                /** @details （詳細）到達できなければ指示を終え、毎フレームの再探索を防ぐ。 */
                if (!SetStructureAttackPath(targetPos)) m_orderedTarget = -1;
            }
            else SetMovePath(targetPos);
        }
        else if (FlatDistance(m_player,targetPos) <= m_playerAttackRange)
        {
            CancelNavigationJob();
            m_hasMoveGoal = false;
            m_path.clear();
            Vector3 shotDirection = targetPos-m_player;
            shotDirection.y = 0.0f;
            if (m_attacks[0].phase == AttackPhase::Ready && shotDirection.LengthSquared() > 0.001f)
            {
                shotDirection.Normalize();
                m_playerTargetYaw = FacingYaw(shotDirection);
                StartAttack(true,target);
                m_hasMoveGoal = false;
            }
        }
    }
    /** @details （詳細）そのフレームの最新入力を処理してから、時間予算内だけ探索を進める。 */
    UpdateNavigationJob();
    /** @details （詳細）移動を拒否した場合も、最新の移動目的を安全な復帰位置から再探索できるようにする。 */
    const bool hadMoveGoal=m_hasMoveGoal;
    const bool hadPendingMove=HasNavigationJob() && m_navigationJob.phase!=NavigationJob::Phase::Smooth;
    bool rejectedMovement=false;
    bool usedCertifiedMovement=false;
    const CertifiedSegment frameSegment=m_movementSegment;
    /** @details （詳細）地形変更・身体サイズ変更・経路外への位置変更では、以前の保証を使って進めない。
     * 新しい接続を分割探索に予約する。現在位置の安全性は下の通常判定で確認する。 */
    if (m_mapReady && m_hasMoveGoal && m_pathIndex<m_path.size() &&
        (!IsTraversalCurrent(m_routeStamp) || !IsOnCertifiedSegment(m_player,frameSegment) ||
            FlatDistance(frameSegment.end,m_path[m_pathIndex])>0.001f))
    {
        m_hasMoveGoal=false;
        if (!HasNavigationJob() || m_navigationJob.phase==NavigationJob::Phase::Smooth)
        {
            if (m_orderedTarget>=2 && m_orderedTarget==AvailableTarget()) SetStructureAttackPath(m_requestedMoveGoal,true);
            else SetMovePath(m_requestedMoveGoal,true);
        }
    }
    /** @brief （概要）1フレームの移動距離を確認済みの各区間へ順番に配分する。
     * @details （詳細）経由点を正確に通過してから残りの距離で次へ進む。角を斜めに省略しない。
     * 毎区間で保証と床を確認し、失敗した場合は下の共通処理で最後の安全位置へ戻す。 */
    const Vector3 reactionPosition=m_player;
    float remainingDistance=(std::max)(0.0f,kMoveSpeed*dt);
    while (!rejectedMovement && m_hasMoveGoal && m_pathIndex<m_path.size() &&
        m_navigationJob.phase!=NavigationJob::Phase::Lead && !attackMovementLocked &&
        m_attacks[0].phase!=AttackPhase::Prepare && m_attacks[0].phase!=AttackPhase::Commit)
    {
        const CertifiedSegment segment=m_movementSegment;
        if (m_mapReady && (!IsTraversalCurrent(m_routeStamp) || !IsTraversalCurrent(segment.stamp) ||
            !IsOnCertifiedSegment(m_player,segment) || FlatDistance(segment.end,m_path[m_pathIndex])>0.001f))
        { rejectedMovement=true; break; }
        Vector3 toGoal=m_path[m_pathIndex]-m_player; toGoal.y=0;
        const float distance=toGoal.Length();
        const bool reachesWaypoint=distance<=remainingDistance;
        if (!reachesWaypoint && remainingDistance<=0) break;
        const float travel=(std::min)(remainingDistance,distance);
        Vector3 candidate;
        if (reachesWaypoint) candidate=m_path[m_pathIndex];
        else
        {
            /** @details （詳細）固定線分の進行率から位置を作り、浮動小数の加算誤差で区間からずれないようにする。 */
            Vector3 direction=segment.end-segment.start; direction.y=0;
            const float lengthSquared=direction.LengthSquared();
            const Vector3 offset(m_player.x-segment.start.x,0,m_player.z-segment.start.z);
            const float progress=lengthSquared>0 ? offset.Dot(direction)/lengthSquared : 0;
            const float next=lengthSquared>0 ? (std::clamp)(progress+travel/std::sqrt(lengthSquared),0.0f,1.0f) : 1;
            candidate=m_mapReady ? segment.start+direction*next : m_player+toGoal*(travel/distance);
        }
        if (m_mapReady && !TryCertifiedFloor(candidate,segment)) { rejectedMovement=true; break; }
        if (distance>0.0001f) m_playerTargetYaw=FacingYaw(toGoal/distance);
        m_player=candidate;
        usedCertifiedMovement=m_mapReady;
        remainingDistance=(std::max)(0.0f,remainingDistance-travel);
        if (!reachesWaypoint) break;
        /** @details （詳細）短縮も始点への到着後だけ使う。各反復で添字が必ず増えるため、重複した経由点でも停止しない。 */
        if (m_pathShortcutFrom==m_pathIndex && m_pathShortcutTo>m_pathIndex && m_pathShortcutTo<m_path.size())
        {
            m_pathIndex=m_pathShortcutTo;
            m_pathShortcutFrom=m_pathShortcutTo=0;
        }
        else ++m_pathIndex;
        if (m_pathIndex>=m_path.size()) m_hasMoveGoal=false;
        else m_movementSegment=MakeCertifiedSegment(candidate,m_path[m_pathIndex]);
    }
    m_usedCertifiedPath=false;
    m_restoredSafePosition=false;
    m_safeRecoveryFailed=false;
    if (m_mapReady)
    {
        Vector3 grounded=m_player;
        /** @details （詳細）確認済み区間・停止点では、壁に押し戻さず床と歩行可否だけを確認する。 */
        if (!rejectedMovement && (usedCertifiedMovement ||
            (m_hasSafePlayerPosition && TryCertifiedFloor(grounded,m_standingPoint))))
        {
            m_player=grounded;
            RecordSafePlayerPosition();
            m_usedCertifiedPath=true;
            ++m_certifiedMovementFrames;
        }
        else if (!rejectedMovement && (!m_hasSafePlayerPosition ||
            (FlatDistance(m_player,m_standingPoint.end)<=0.001f && !IsTraversalCurrent(m_standingPoint.stamp))))
        {
            /** @details （詳細）初回配置と、同じ停止位置で地形・身体だけが変わった場合はその点を再検査する。
             * 経路外へ動かされた別の位置を、新しい安全位置として無条件に採用することはしない。 */
            ++m_positionRechecks;
            Vector3 verified=m_player;
            if (TryGroundPlayerPosition(verified))
            {
                m_player=verified;
                RecordSafePlayerPosition();
                m_movementSegment.stamp.valid=false;
            }
            else rejectedMovement=true;
        }
        else rejectedMovement=true;
        if (rejectedMovement)
        {
            /** @details （詳細）移動を拒否し、保存済みの安全位置へ直接戻す。壁の面に沿って押し出す処理は使わない。
             * 復帰先が更新後の条件で安全かも確認し、古い探索結果を取り消す。 */
            m_movementSegment.stamp.valid=false;
            m_hasMoveGoal=false;
            CancelNavigationJob();
            m_restoredSafePosition=RestoreSafePlayerPosition();
            m_safeRecoveryFailed=!m_restoredSafePosition;
            if (m_restoredSafePosition) ++m_safePositionRestores;
        }
    }
    /** @details （詳細）経路が用意できた時点ではなく、新指示の区間で実際に移動した時点の応答時間を記録する。
     * 旧経路の歩行・危険判定による復帰・攻撃中の停止は、新指示への反応として数えない。 */
    if (m_clickReactionPending && m_routeMatchesClick && !rejectedMovement && FlatDistance(reactionPosition,m_player)>0.001f)
    {
        m_clickReactionLastMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-m_clickReactionStart).count();
        m_clickReactionPeakMs=(std::max)(m_clickReactionPeakMs,m_clickReactionLastMs);
        m_clickReactionPending=false;
    }
    /** @details （詳細）十分に前進できたら連続失敗回数を解除する。失敗時は同じ目的地を最大2回だけ再探索し、
     * 到達不能な指示を毎フレーム探索し続けることを防ぐ。安全な位置への巻き戻しは維持する。 */
    if (FlatDistance(m_player,m_moveRetryOrigin)>=32.0f)
    {
        m_moveRetryCount=0;
        m_moveRetryOrigin=m_player;
    }
    if (rejectedMovement)
    {
        m_hasMoveGoal=false;
        if (!m_safeRecoveryFailed && (hadMoveGoal || hadPendingMove) && m_moveRetryCount<2)
        {
            ++m_moveRetryCount;
            m_moveRetryOrigin=m_player;
            if (m_orderedTarget>=2 && m_orderedTarget==AvailableTarget())
                SetStructureAttackPath(m_requestedMoveGoal,true);
            else SetMovePath(m_requestedMoveGoal,true);
        }
        if (!m_hasMoveGoal && !HasNavigationJob())
        {
            m_orderedTarget=-1;
            m_attackMoveActive=false;
        }
    }
    /** @details （詳細）開始地点では1秒に1HP回復し、離れたら端数を消す。 */
    if (FlatDistance(m_player, m_playerStart) < 70.0f && state.playerHp < FieldCampaignState::kCharacterMaxHp)
    {
        m_healProgress += dt;
        if (m_healProgress >= 1.0f) { state.playerHp=(std::min)(FieldCampaignState::kCharacterMaxHp,state.playerHp+100); m_healProgress -= 1.0f; }
    }
    else m_healProgress = 0.0f;


    /** @details （詳細）攻撃による停止を除き、経路がなく計算を待った時間を測る。 */
    if (HasNavigationJob() && m_navigationJob.phase!=NavigationJob::Phase::Smooth && !m_hasMoveGoal &&
        m_attacks[0].phase!=AttackPhase::Prepare && m_attacks[0].phase!=AttackPhase::Commit)
    { m_navigationWaitMs+=dt*1000.0; m_navigationLongestWaitMs=(std::max)(m_navigationLongestWaitMs,m_navigationWaitMs); }
    else m_navigationWaitMs=0;
    /** @details （詳細）移動中は進行方向へ、攻撃中は開始時の向きへ滑らかに回す。帰還中はプレイヤーへ向き直さない。 */
    for (std::size_t i=0; i<m_guardians.size(); ++i)
    {
        m_guardianYaw[i] = SmoothYaw(m_guardianYaw[i],m_guardianTargetYaw[i],dt);
    }
    m_playerYaw = SmoothYaw(m_playerYaw,m_playerTargetYaw,dt);
    UpdateCharacterAnimations(dt);

    for (auto& shot : m_shots)
    {
        if (shot.life <= 0) continue;
        if (shot.target != AvailableTarget()) { shot.life = 0; continue; }
        const Vector3 previous = shot.position;
        const Vector3 targetPosition = shot.fromPlayer ?
            (shot.target < 2 ? m_guardians[shot.target] : m_structures[shot.target-2]) : m_player;
        const bool characterTarget = !shot.fromPlayer || shot.target < 2;
        const Vector3 impact = targetPosition + Vector3(0,characterTarget ? m_bodyHeight*0.5f : 25.0f,0);
        Vector3 travel = impact-previous;
        const float distance = travel.Length();
        /** @details （詳細）発射したフレームだけ残り時間を使い、矢が発射前から飛んだ扱いにならないようにする。 */
        const float flightTime = shot.firstFrameTime >= 0.0f ? shot.firstFrameTime : dt;
        shot.firstFrameTime = -1.0f;
        const float step = 600.0f*flightTime;
        /** @details （詳細）発射後は現在の対象位置へ向きを更新する。壁で止めず、到達時に必ず命中させる。 */
        if (distance > 0.001f) { travel /= distance; shot.direction = travel; }
        float hitDistance = (std::max)(0.0f,distance-18.0f);
        bool hit = distance <= step+18.0f;
        if (characterTarget)
        {
            /** @details （詳細）移動区間とカプセルを照合し、高速の矢が通り抜けても命中する。 */
            const auto capsule=GM31::GE::Collision::SetBoundingCapsule(
                targetPosition+Vector3(0,m_bodyRadius,0),
                targetPosition+Vector3(0,m_bodyHeight-m_bodyRadius,0),m_bodyRadius);
            GM31::GE::Collision::BoundingSphere point{};
            point.center=previous; point.radius=0.0f;
            if (GM31::GE::Collision::CollisionSphereCapsule(point,capsule)) { hit=true; hitDistance=0.0f; }
            else hit = distance > 0.001f &&
                GM31::GE::Collision::CollisionRayCapsule(previous,shot.direction,capsule,hitDistance) &&
                hitDistance <= step;
        }
        const float fraction = step > 0.0f ? (std::clamp)(hitDistance/step,0.0f,1.0f) : 0.0f;
        shot.position = hit ? previous+shot.direction*hitDistance : previous+shot.direction*step;
        m_arrowTrail.Track(shot.order,previous,shot.position,shot.fromPlayer);
        if (!hit) continue;
        shot.life = 0;
        if (shot.fromPlayer && shot.target >= 2)
        {
            state.DamageStructure(shot.target-2, 100);
            if (state.structureHp[shot.target-2] == 0)
                m_navigationGrid.RemoveObstacle(m_structures[shot.target-2],40.0f);
            if (state.structureHp[1] == 0) m_nexusEndHold=0.8f;
        }
        else
        {
            const float impactTime = m_time-flightTime+flightTime*fraction;
            if (m_firstImpactTime < 0.0f || impactTime < m_firstImpactTime)
            {
                m_firstImpactTime = impactTime;
                m_firstHit = shot.fromPlayer ? FieldCampaignState::FirstHit::Player : FieldCampaignState::FirstHit::Enemy;
            }
            if (shot.fromPlayer) m_playerHit = true;
            else m_enemyHit = true;
            m_encounterGuardian = shot.target;
        }
    }
    m_shots.erase(std::remove_if(m_shots.begin(), m_shots.end(),
        [](const Shot& shot) { return shot.life <= 0; }), m_shots.end());

    /** @details （詳細）先着から50ms待ち、両方当たった場合は敵だけを減らす。 */
    if (m_firstImpactTime >= 0.0f && m_time-m_firstImpactTime >= kSimultaneousWindow)
    {
        state.returnX=m_player.x; state.returnZ=m_player.z;
        state.BeginEncounter(m_encounterGuardian,FieldCampaignState::kCharacterMaxHp,m_playerHit,m_enemyHit,m_firstHit);
        /** @details （詳細）先に敵から攻撃された場合も、最初の対戦前に勝利条件を知らせる。 */
        if (state.tutorialStep==FieldCampaignState::TutorialStep::Move || state.tutorialStep==FieldCampaignState::TutorialStep::Attack)
            state.tutorialStep=FieldCampaignState::TutorialStep::BattleIntro;
        m_guardianPreviewHp[m_encounterGuardian]=state.encounter.enemyHp;
        m_encounterHold=0.65f;
    }
}

void FieldScene::draw(uint64_t delta)
{
    m_camera.Draw();
    if (m_mapReady)
    {
        /** @details （詳細）背景の森を先に描き、地形の後で外周の霧だけを重ねる。人物やUIはその上に描く。 */
        m_backdrop.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix(), false, m_backdropSettings);
        Renderer::SetWorldMatrix(&m_mapWorld);
        ShaderManager::Get<CShader>("FieldMap")->SetGPU();
        m_mapRenderer.Draw();
        m_backdrop.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix(), true, m_backdropSettings);
    }
    /** @brief （概要）ホバーとクリックの残り時間から赤い縁の幅を求める。 */
    const auto outlineWidth = [this](int target, bool skinned)
    {
        const bool selected = target == m_selectedTarget && m_selectedOutlineRemaining > 0.0f;
        if (!selected && target != m_hoverTarget) return 0.0f;
        if (!selected) return kHoverOutlineWidth;
        const float remaining = (std::clamp)(m_selectedOutlineRemaining/kSelectedOutlineSeconds,0.0f,1.0f);
        /** @details （詳細）スキンモデルは1対1と同じく膨張幅を抑え、赤い塊に見えるのを防ぐ。 */
        const float expansion = (kSelectedOutlineWidth-kHoverOutlineWidth)*remaining*remaining;
        return kHoverOutlineWidth+expansion*(skinned ? 0.25f : 1.0f);
    };
    auto drawArcher = [this,&outlineWidth](int index, const Vector3& position, float yaw)
    {
        if (!m_archerReady) return;
        SRT pose{};
        pose.scale = Vector3(m_archerScale);
        pose.pos = position + Vector3(0,m_archerGroundOffset,0);
        pose.rot.y = yaw;
        Matrix4x4 world = pose.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        ShaderManager::Get<CShader>("FieldSkin")->SetGPU();
        m_archerMesh.SetArrowVisible(m_attacks[index].phase == AttackPhase::Prepare ||
            m_attacks[index].phase == AttackPhase::Commit);
        m_characters[index].RefreshPose();
        const float width = index > 0 ? outlineWidth(index-1,true) : 0.0f;
        if (width > 0.0f)
        {
            /** @details （詳細）1対1と同じ裏面描画で、守護敵の輪郭だけを赤く膨張させる。 */
            Renderer::SetDepthEnable(true);
            Renderer::SetOutline(width,1.0f,0.0f,0.0f,1.0f);
            Renderer::SetCullMode(D3D11_CULL_FRONT);
            ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
            m_characters[index].Draw();
        }
        Renderer::SetCullMode(D3D11_CULL_BACK);
        ShaderManager::Get<CShader>("FieldSkin")->SetGPU();
        m_characters[index].Draw();
    };
    drawArcher(0, m_player, m_playerYaw);
    const auto& state = GameSession::Campaign();
    for (int i=0; i<2; ++i)
    {
        if (!state.guardianDefeated[i])
            drawArcher(i+1, m_guardians[i], m_guardianYaw[i]);
        if (state.structureHp[i] > 0)
        {
            /** @details （詳細）塔とネクサスは個別の原点・高さを補正して床に置く。 */
            SRT pose{};
            pose.scale = Vector3(m_structureScale[i]);
            pose.pos = m_structures[i] + Vector3(0,m_structureYOffset[i],0);
            Matrix4x4 world = pose.GetMatrix();
            Renderer::SetWorldMatrix(&world);
            const float width = outlineWidth(i+2,false);
            if (width > 0.0f)
            {
                /** @details （詳細）タワーとネクサスも、クリック可能な時だけ同じ赤い縁を描く。 */
                Renderer::SetDepthEnable(true);
                Renderer::SetOutline(width,1.0f,0.0f,0.0f,1.0f);
                Renderer::SetCullMode(D3D11_CULL_FRONT);
                ShaderManager::Get<CShader>("OutlineShader")->SetGPU();
                m_structureRenderers[i].Draw();
            }
            Renderer::SetCullMode(D3D11_CULL_BACK);
            ShaderManager::Get<CShader>("FieldMap")->SetGPU();
            m_structureRenderers[i].Draw();
        }
    }
    /** @details （詳細）頭上のバーは現在のカメラへ向け、先制命中の確定値と建造物の残りHPを反映する。 */
    for (std::size_t i=0; i<m_healthBars.size(); ++i)
    {
        HPBar* bar=m_healthBars[i].get();
        if (!bar) continue;
        if (i>0 && i<3 && state.guardianDefeated[i-1]) continue;
        const int hp=i==0 ? (state.encounterPending ? state.encounter.playerHp : state.playerHp) :
            i<3 ? m_guardianPreviewHp[i-1] : state.structureHp[i-3];
        const Vector3 base=i==0 ? m_player : i<3 ? m_guardians[i-1] : m_structures[i-3];
        const float height=i<3 ? m_bodyHeight+m_characterBarHeight :
            (i==3 ? kTowerModelHeight : kNexusModelHeight)+m_structureBarHeight;
        bar->SetHP(hp);
        /** @details （詳細）毎回描画前に反映し、位置調整でマップの再読み込みを発生させない。 */
        bar->SetOffset(m_gaugeOffsets[i].y, m_gaugeOffsets[i].x);
        bar->SetGaugeScale(m_gaugeScales[i].x, m_gaugeScales[i].y);
        bar->SetSize(i>=3 ? m_structureBarWidth : m_characterBarWidth,
            i>=3 ? m_structureBarSizeY : m_characterBarSizeY);
        bar->SetPosition(base+Vector3(0,height,0));
        bar->SetViewMatrix(m_camera.GetViewMatrix());
        bar->draw(delta);
    }
    /** @details （詳細）対戦と同じ矢モデルと陣営別着色・軌道を描画する。 */
    m_arrowTrail.Draw();
    for (const auto& shot : m_shots)
    {
        SRT arrow{};
        arrow.pos = shot.position;
        arrow.scale = Vector3(3.0f);
        arrow.rot.y = std::atan2(-shot.direction.x,-shot.direction.z)-PI*0.5f;
        Matrix4x4 world = arrow.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        m_arrowTrail.SetArrowTint(shot.fromPlayer);
        m_arrowRenderer.Draw();
    }
    m_clickIndicator.draw(delta);
    /** @details （詳細）Aキーで対象を選ぶ間、対戦と同じ画像を実際の射程で表示する。 */
    if (m_attackMoveArmed)
    {
        SRT range = m_rangeIndicator.getSRT();
        range.pos = m_player + Vector3(0, 1.0f, 0);
        range.scale = Vector3(m_playerAttackRange, 1.0f, m_playerAttackRange);
        m_rangeIndicator.setSRT(range);
        m_rangeIndicator.draw(delta);
    }
    /** @details （詳細）確認用の線は実際のワールド座標に描き、床と重ならないよう少し上げる。 */
    SetLineWidth(1.5f);
    const auto line = [](const Vector3& a, const Vector3& b, const Color& color)
    {
        Vector3 direction = b-a;
        const float length = direction.Length();
        if (length <= 0.001f) return;
        direction /= length;
        LineDrawerDraw(length,a,direction,color);
    };
    if (m_showPlacementPreview)
    {
        /** @details （詳細）編集中の位置を円と縦線で示す。壁の内部でも確認できるよう深度判定を一時的に外す。 */
        Renderer::SetDepthEnable(false);
        for (std::size_t i=0; i<5; ++i)
        {
            Vector3 position{};
            const PlacementStatus status=CheckPlacement(i,position);
            const Color colors[] = {Color(0.25f,1,0.25f,1),Color(0.1f,1,0.9f,1),
                Color(0.4f,0.65f,1,1),Color(1,0.75f,0.15f,1),Color(0.9f,0.4f,1,1)};
            const Color color = status != PlacementStatus::Valid ? Color(1,0.1f,0.1f,1) :
                colors[i];
            const Vector3 center=position+Vector3(0,3,0);
            const float radius=i>=3 ? 40.0f : (std::max)(m_bodyRadius,12.0f);
            constexpr int segments=32;
            for (int n=0; n<segments; ++n)
            {
                const float a=2.0f*PI*n/segments, b=2.0f*PI*(n+1)/segments;
                line(center+Vector3(std::cos(a)*radius,0,std::sin(a)*radius),
                    center+Vector3(std::cos(b)*radius,0,std::sin(b)*radius),color);
            }
            line(center,center+Vector3(0,i==3 ? kTowerModelHeight : i==4 ? kNexusModelHeight : (std::max)(m_bodyHeight,50.0f),0),color);
        }
        Renderer::SetDepthEnable(true);
    }
    if (m_showCharacterCollision)
    {
        /** @details （詳細）球の3方向の輪を描き、モデルを隠さず判定の大きさを確認できるようにする。 */
        const auto sphere = [&](const Vector3& center, float radius, const Color& color)
        {
            constexpr int segments = 32;
            for (int plane=0; plane<3; ++plane)
            for (int i=0; i<segments; ++i)
            {
                const auto point = [&](int n)
                {
                    const float angle=2.0f*PI*n/segments;
                    const float a=std::cos(angle)*radius, b=std::sin(angle)*radius;
                    return center+(plane==0 ? Vector3(a,0,b) : plane==1 ? Vector3(a,b,0) : Vector3(0,a,b));
                };
                line(point(i),point(i+1),color);
            }
        };
        /** @details （詳細）矢とクリックの判定を、共通の軸とそれぞれの半径で表示する。 */
        const auto capsule = [&](const Vector3& foot, float radius, const Color& color)
        {
            const Vector3 bottom=foot+Vector3(0,m_bodyRadius,0);
            const Vector3 top=foot+Vector3(0,m_bodyHeight-m_bodyRadius,0);
            sphere(bottom,radius,color);
            sphere(top,radius,color);
            for (int n=0; n<4; ++n)
            {
                const float angle=2.0f*PI*n/4;
                const Vector3 offset(std::cos(angle)*radius,0,std::sin(angle)*radius);
                line(bottom+offset,top+offset,color);
            }
        };
        capsule(m_player,m_bodyRadius,Color(0.1f,0.9f,1.0f,1.0f));
        const auto& campaign = GameSession::Campaign();
        for (int i=0; i<2; ++i)
            if (!campaign.guardianDefeated[i])
            {
                capsule(m_guardians[i],m_bodyRadius,Color(1.0f,0.85f,0.1f,1.0f));
                if (AvailableTarget() == i)
                    capsule(m_guardians[i],m_bodyRadius*kGuardianPickRadiusScale,Color(1.0f,0.35f,0.1f,1.0f));
            }
    }
    if (m_showCollision)
    {
        m_floorCollision.DrawDebug(m_player,500.0f,Color(0.1f,0.8f,1.0f,1.0f));
        m_wallCollision.DrawDebug(m_player,500.0f,Color(1.0f,0.2f,0.8f,1.0f));
    }
    if (m_showGrid || m_showBlockedGrid)
    {
        int minX=0, maxX=-1, minZ=0, maxZ=-1;
        /** @details （詳細）周辺のセル番号だけを調べ、全ノードの走査を避ける。 */
        m_navigationGrid.GetBoundsInRadius(m_player,m_gridDisplayRadius,minX,maxX,minZ,maxZ);
        for (int z=minZ; z<=maxZ; ++z)
        for (int x=minX; x<=maxX; ++x)
        {
            const Node* node = m_navigationGrid.GetNode(x,z);
            if (!node || (node->walkable ? !m_showGrid : !m_showBlockedGrid)) continue;
            const float dx=node->worldPos.x-m_player.x, dz=node->worldPos.z-m_player.z;
            if (dx*dx+dz*dz > m_gridDisplayRadius*m_gridDisplayRadius) continue;
            Vector3 p=node->worldPos;
            float floorHeight = 0.0f;
            p.y = m_floorCollision.GetGroundHeight(p.x,p.z,floorHeight) ? floorHeight+3.0f : m_player.y+3.0f;
            const Color color = node->walkable ? Color(0.1f,1.0f,0.2f,1.0f) : Color(1.0f,0.15f,0.15f,1.0f);
            const Vector3 corners[] = {p+Vector3(-9,0,-9),p+Vector3(9,0,-9),
                p+Vector3(9,0,9),p+Vector3(-9,0,9),p+Vector3(-9,0,-9)};
            for (int i=0; i<4; ++i) line(corners[i],corners[i+1],color);
        }
    }
    const auto path = [&](const std::vector<Vector3>& points, const Color& color)
    {
        for (std::size_t i=1; i<points.size(); ++i)
            line(points[i-1]+Vector3(0,5,0),points[i]+Vector3(0,5,0),color);
    };
    /** @details （詳細）探索経路を太く先に描き、重なる短縮経路の縁から黄色が見えるようにする。 */
    if (m_showSearchPath)
    {
        SetLineWidth(3.5f);
        path(m_searchPath,Color(1.0f,0.85f,0.1f,1.0f));
    }
    if (m_showPath)
    {
        /** @details （詳細）青緑は少し高く細く描き、重なった時の深度競合を抑える。 */
        SetLineWidth(1.5f);
        const Vector3 lift(0,5.5f,0);
        const Color moveColor(0.1f,1.0f,1.0f,1.0f);
        /** @details （詳細）移動中に確定した短縮も表示へ反映し、確認用の線と実際に使う区間を一致させる。 */
        for (std::size_t i=m_hasMoveGoal ? m_pathIndex : 0; i+1<m_path.size();)
        {
            const std::size_t next=m_pathShortcutFrom==i && m_pathShortcutTo>i && m_pathShortcutTo<m_path.size()
                ? m_pathShortcutTo : i+1;
            line(m_path[i]+lift,m_path[next]+lift,moveColor);
            i=next;
        }
        /** @details （詳細）経由点が一つでも、現在位置から次の地点までの予定経路を示す。 */
        if (m_hasMoveGoal && m_pathIndex < m_path.size())
            line(m_player+lift,m_path[m_pathIndex]+lift,moveColor);
    }
    SetLineWidth(1.5f);
    if (m_showEnemyPath)
        for (const auto& enemyPath : m_enemyPaths) path(enemyPath,Color(1.0f,0.1f,0.1f,1.0f));
    /** @details （詳細）攻略中の敵ではなく、プルダウンで選んだ敵の範囲を表示する。
     * 配置確認に使えるよう、攻略順待ちや撃破済みの対象も同じ保存座標を基準に表示する。 */
    {
        const int active = m_selectedGuardian;
        if (active >= 0 && active < 2)
        {
            const auto& visibility=m_guardianRangeVisibility[active];
            /** @details （詳細）索敵は水色、攻撃射程は橙、建造物を中心とする守備範囲は薄い赤で描く。 */
            const Vector3 center = m_guardians[active]+Vector3(0,5,0);
            constexpr int segments = 64;
            for (int i=0; i<segments; ++i)
            {
                const float a = 2.0f*PI*i/segments, b = 2.0f*PI*(i+1)/segments;
                if (visibility.attack) line(center+Vector3(std::cos(a)*m_enemyAttackRange,0,std::sin(a)*m_enemyAttackRange),
                    center+Vector3(std::cos(b)*m_enemyAttackRange,0,std::sin(b)*m_enemyAttackRange),
                    Color(1.0f,0.4f,0.1f,1.0f));
                const float vision=m_guardianSettings[active].vision;
                if (visibility.vision) line(center+Vector3(std::cos(a)*vision,0,std::sin(a)*vision),
                    center+Vector3(std::cos(b)*vision,0,std::sin(b)*vision),Color(0.2f,0.8f,1,1));
                const Vector3 structure=m_structures[active]+Vector3(0,5,0);
                const float leash=m_guardianSettings[active].leash;
                if (visibility.leash) line(structure+Vector3(std::cos(a)*leash,0,std::sin(a)*leash),
                    structure+Vector3(std::cos(b)*leash,0,std::sin(b)*leash),Color(1,0.3f,0.3f,0.6f));
            }
        }
    }
}

/** @brief （概要）フィールド配置とデバッグ表示を調整し、配置を保存する。 */
void FieldScene::DrawFieldSettings()
{
    const auto label = [](const char8_t* s) { return reinterpret_cast<const char*>(s); };
    m_objectiveHud.DrawSettings();
    ImGui::TextUnformatted(label(u8"ミニマップ"));
    if (ImGui::Checkbox(label(u8"ミニマップを表示"), &m_showMiniMap)) m_miniMapDragging = false;
    ImGui::SliderFloat(label(u8"ミニマップの大きさ"), &m_miniMapSize, 120.0f, 500.0f, "%.0f px");
    ImGui::SliderFloat(label(u8"ミニマップの右端からの余白"), &m_miniMapRight, 0.0f,
        (std::max)(1.0f, static_cast<float>(Application::GetWidth())), "%.0f px");
    ImGui::SliderFloat(label(u8"ミニマップの下端からの余白"), &m_miniMapBottom, 0.0f,
        (std::max)(1.0f, static_cast<float>(Application::GetHeight())), "%.0f px");
    ImGui::TextWrapped(label(u8"左クリック・ドラッグ：カメラ移動／右クリック：地点へ移動。大きさと位置は画面内に収めて即時反映します。"));
    ImGui::SliderFloat(label(u8"カメラ枠の横幅倍率"), &m_miniMapCameraWidthScale, 0.1f, 3.0f, "%.2f");
    ImGui::SliderFloat(label(u8"カメラ枠の縦幅倍率"), &m_miniMapCameraHeightScale, 0.1f, 3.0f, "%.2f");
    ImGui::TextWrapped(label(u8"フィールドの固定基準高さに投影した範囲を長方形で表示します。台形には変形しません。横幅・縦幅の倍率はこれまで通り個別に調整・保存できます。"));
    if (ImGui::Button(label(u8"カメラ枠の倍率を1.0に戻す")))
        m_miniMapCameraWidthScale = m_miniMapCameraHeightScale = 1.0f;
    if (ImGui::Button(label(u8"ミニマップ設定を保存")))
    {
        /** @details （詳細）表示・配置に加えてカメラ枠の縦横倍率を保存し、次回起動時に復元する。 */
        const auto path = RuntimePaths::Settings("field_minimap.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << (m_showMiniMap ? 1 : 0) << ' ' << m_miniMapSize << ' '
            << m_miniMapRight << ' ' << m_miniMapBottom << '\n'
            << m_miniMapCameraWidthScale << ' ' << m_miniMapCameraHeightScale << '\n';
        m_miniMapSaveFailed = !RuntimePaths::CommitSettings(out, path);
    }
    if (m_miniMapSaveFailed) ImGui::TextUnformatted(label(u8"ミニマップ設定を保存できませんでした。"));
    ImGui::Separator();
    ImGui::TextUnformatted(label(u8"森の背景・外周の影・霧"));
    ImGui::Checkbox(label(u8"森の背景を表示"), &m_backdropSettings.showForest);
    ImGui::SliderFloat(label(u8"森の明るさ倍率"), &m_backdropSettings.brightness, 0.0f, 2.0f, "%.2f");
    ImGui::SliderFloat(label(u8"森の模様の大きさ倍率"), &m_backdropSettings.forestScale, 0.25f, 4.0f, "%.2f");
    ImGui::TextWrapped(label(u8"森は画面全体を覆います。大きさ倍率は木々の模様のサイズを変えます。"));
    ImGui::Checkbox(label(u8"外周の影を表示"), &m_backdropSettings.showShadow);
    ImGui::SliderFloat(label(u8"外周の影の濃さ"), &m_backdropSettings.shadowOpacity, 0.0f, 1.0f, "%.2f");
    ImGui::Checkbox(label(u8"外周・遠方の霧を表示"), &m_backdropSettings.showMist);
    ImGui::SliderFloat(label(u8"霧の濃さ倍率"), &m_backdropSettings.mistDensity, 0.0f, 2.0f, "%.2f");
    if (ImGui::Button(label(u8"森・影・霧の設定を保存")))
    {
        /** @details （詳細）背景専用の設定へ保存する。配置や対戦の設定値は書き換えない。 */
        const auto path = RuntimePaths::Settings("field_backdrop_settings.json");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << "{\n  \"showForest\": " << static_cast<int>(m_backdropSettings.showForest)
            << ",\n  \"showShadow\": " << static_cast<int>(m_backdropSettings.showShadow)
            << ",\n  \"showMist\": " << static_cast<int>(m_backdropSettings.showMist)
            << ",\n  \"brightness\": " << m_backdropSettings.brightness
            << ",\n  \"forestScale\": " << m_backdropSettings.forestScale
            << ",\n  \"shadowOpacity\": " << m_backdropSettings.shadowOpacity
            << ",\n  \"mistDensity\": " << m_backdropSettings.mistDensity << "\n}\n";
        m_backdropSaveFailed = !RuntimePaths::CommitSettings(out, path);
        m_backdropSaveAttempted = true;
    }
    if (ImGui::Button(label(u8"森・影・霧を初期値に戻す")))
    {
        /** @details （詳細）調整項目追加前と同じ既定値へ戻す。復元した値の永続化は保存ボタンで行う。 */
        m_backdropSettings = FieldBackdrop::Settings{};
        m_backdropSaveAttempted = false;
    }
    ImGui::TextWrapped(label(u8"初期値：森・影・霧ON／明るさ1.0／模様サイズ1.0／影0.55／霧1.0。変更と初期化は即時反映し、保存すると次回起動時に復元します。"));
    if (m_backdropSaveAttempted)
        ImGui::TextUnformatted(m_backdropSaveFailed ? label(u8"背景設定を保存できませんでした。") : label(u8"背景設定を保存しました。"));
    ImGui::Separator();
    ImGui::Checkbox(label(u8"コリジョンマップ（床：水色・壁：紫）"), &m_showCollision);
    ImGui::Checkbox(label(u8"プレイヤー・敵の当たり判定"), &m_showCharacterCollision);
    ImGui::SliderFloat(label(u8"キャラクター頭上HPバーの高さ"),&m_characterBarHeight,0.0f,100.0f,"%.0f");
    ImGui::SliderFloat(label(u8"建造物頭上HPバーの高さ"),&m_structureBarHeight,0.0f,100.0f,"%.0f");
    ImGui::SliderFloat(label(u8"キャラクターHPバーの幅"),&m_characterBarWidth,30.0f,200.0f,"%.0f");
    ImGui::SliderFloat(label(u8"キャラクターHPバーの縦幅"),&m_characterBarSizeY,8.0f,50.0f,"%.0f");
    ImGui::SliderFloat(label(u8"建造物HPバーの幅"),&m_structureBarWidth,30.0f,250.0f,"%.0f");
    ImGui::SliderFloat(label(u8"建造物HPバーの縦幅"),&m_structureBarSizeY,8.0f,50.0f,"%.0f");
    ImGui::TextUnformatted(label(u8"HPバー設定は「配置と倍率を保存して反映」で保存します。"));
    ImGui::TextUnformatted(label(u8"外枠に対する内側ゲージの位置"));
    const char* gaugeNames[] = {label(u8"プレイヤー"), label(u8"タワー前の敵"),
        label(u8"ネクサス前の敵"), label(u8"タワー"), label(u8"ネクサス")};
    for (std::size_t i = 0; i < m_gaugeOffsets.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));
        ImGui::TextUnformatted(gaugeNames[i]);
        ImGui::DragFloat(label(u8"ゲージ横位置"), &m_gaugeOffsets[i].x, 0.05f, -50.0f, 50.0f, "%.2f");
        ImGui::DragFloat(label(u8"ゲージ縦位置"), &m_gaugeOffsets[i].y, 0.05f, -50.0f, 50.0f, "%.2f");
        ImGui::SliderFloat(label(u8"ゲージ横幅倍率"), &m_gaugeScales[i].x, 0.05f, 1.5f, "%.2f");
        ImGui::SliderFloat(label(u8"ゲージ縦幅倍率"), &m_gaugeScales[i].y, 0.05f, 1.5f, "%.2f");
        ImGui::PopID();
    }
    ImGui::TextWrapped(label(u8"即時反映。横＋は右、縦＋は上。外枠は動かず、ゲージ・減少部分・黒線が一緒に動きます。"));
    ImGui::TextWrapped(label(u8"幅の倍率は外枠基準です。横幅0.90・縦幅0.38が従来のサイズです。"));
    if (ImGui::Button(label(u8"フィールドのゲージ位置・サイズを保存")))
    {
        /** @details （詳細）配置と分離して保存し、保存時にもキャラクターの位置や試合進行を保つ。 */
        const auto path = RuntimePaths::Settings("field_hp_gauge_offsets.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        for (const auto& offset : m_gaugeOffsets) out << offset.x << ' ' << offset.y << '\n';
        for (const auto& scale : m_gaugeScales) out << scale.x << ' ' << scale.y << '\n';
        m_gaugeSaveFailed = !RuntimePaths::CommitSettings(out, path);
    }
    if (m_gaugeSaveFailed) ImGui::TextUnformatted(label(u8"ゲージ位置を保存できませんでした。"));
    if (m_showCharacterCollision)
        ImGui::TextUnformatted(label(u8"水色：プレイヤー　黄色：敵への矢　橙：敵のクリック判定"));
    ImGui::Checkbox(label(u8"通行可能グリッド（緑）"), &m_showGrid);
    ImGui::Checkbox(label(u8"通行不可グリッド（赤）"), &m_showBlockedGrid);
    ImGui::SliderFloat(label(u8"グリッド表示距離"), &m_gridDisplayRadius, 20.0f, 500.0f, "%.0f");
    ImGui::TextUnformatted(label(u8"コリジョンはプレイヤー周辺500の範囲を表示"));
    ImGui::Checkbox(label(u8"探索経路（黄色）"), &m_showSearchPath);
    ImGui::Checkbox(label(u8"移動経路（青緑）"), &m_showPath);
    if (ImGui::TreeNode(label(u8"経路探索の処理時間")))
    {
        const auto& stats=m_navigationMetrics;
        ImGui::TextWrapped(label(u8"通行データ保存：%s"),m_navigationCacheStatus.c_str());
        ImGui::Text(label(u8"条件計算・ファイル入出力 %.3f ms"),m_navigationCacheIoMs);
        ImGui::TextWrapped(label(u8"保存先：ユーザーデータのLoreofLost/navigation。固定地形だけを保存し、マップ・身体・形式変更や破損時は再生成します。"));
        const char* connection=m_connectionStatus==ConnectionStatus::Auxiliary ? label(u8"通常接続失敗・補助探索中") :
            m_connectionStatus==ConnectionStatus::Connected ? label(u8"補助接続成功（目的地への到達可否は別途探索）") :
            m_connectionStatus==ConnectionStatus::Exhausted ? label(u8"補助範囲内に安全な接続なし") :
            m_connectionStatus==ConnectionStatus::Cancelled ? label(u8"補助探索を中断") :
            (m_connectionSuccesses ? label(u8"通常接続成功") : label(u8"通常接続を確認中・未実行"));
        ImGui::TextWrapped(label(u8"開始位置の接続：%s"),connection);
        ImGui::Text(label(u8"通常接続 検査%llu / 成功%llu / 補助 展開%llu / 区間検査%llu"),
            static_cast<unsigned long long>(m_connectionAttempts),static_cast<unsigned long long>(m_connectionSuccesses),
            static_cast<unsigned long long>(m_auxExpanded),static_cast<unsigned long long>(m_auxChecks));
        ImGui::Text(label(u8"補助処理 %.3f ms（探索時間の内訳） / 補助中断 累計%llu"),m_auxSearchMs,static_cast<unsigned long long>(m_auxCancellations));
        ImGui::TextWrapped(label(u8"通常3×3接続が全失敗した場合だけ、4単位刻み・各軸±40の範囲で安全な折れ線を探します。壁・床・身体とグリッドの接続を全区間で確認します。範囲内に接続がなければ既存の停止位置決定へ戻ります。"));
        ImGui::Text(label(u8"クリックから実移動：直近 %.2f ms / 最大 %.2f ms / %s"),m_clickReactionLastMs,m_clickReactionPeakMs,
            m_clickReactionPending ? label(u8"最新指示の移動待ち（到達不能・攻撃中を含む）") : label(u8"計測完了"));
        ImGui::Text(label(u8"安全領域の利用 %llu / 任意位置キャッシュ %llu / 単発安全確認の最大 %.3f ms"),
            static_cast<unsigned long long>(stats.clearanceHits),static_cast<unsigned long long>(stats.pointHits),stats.peakGroundMs);
        ImGui::Text(label(u8"同一指示の再利用 %llu / 計算待ち %.1f ms / 最長 %.1f ms"),
            static_cast<unsigned long long>(m_reusedNavigationRequests),m_navigationWaitMs,m_navigationLongestWaitMs);
        ImGui::Text(label(u8"固定地形の事前計算：%s / ロード中 %.3f ms"),
            m_staticNavigationReady ? label(u8"完了") : label(u8"未完了"),m_staticNavigationBuildMs);
        if (m_navigationJob.leading)
            ImGui::Text(label(u8"先行区間の残り %.1f / 継続確認：%s"),FlatDistance(m_player,m_moveGoal),
                m_navigationJob.leadBlocked ? label(u8"障害物または目的地で終了") : label(u8"延長中"));
        const char* state=label(u8"完了・待機");
        using Phase=NavigationJob::Phase;
        switch (m_navigationJob.phase)
        {
        case Phase::Lead: state=label(u8"短い安全区間を先に確認"); break;
        case Phase::Goal: state=label(u8"候補の選択"); break;
        case Phase::Seeds: state=label(u8"探索開始位置の接続"); break;
        case Phase::AuxSearch: state=label(u8"壁際から通常グリッドへの補助探索"); break;
        case Phase::AuxTrace: state=label(u8"補助接続経路の復元"); break;
        case Phase::Search: case Phase::Edge: state=label(u8"経路探索"); break;
        case Phase::Trace: case Phase::Reverse: state=label(u8"経路の復元"); break;
        case Phase::Smooth: state=label(u8"移動しながら次の区間を短縮"); break;
        case Phase::Fallback: case Phase::Refine: state=label(u8"障害物手前の停止位置を確認"); break;
        case Phase::JoinScan: case Phase::Connect: case Phase::Commit: state=label(u8"現在位置と完成経路を接続"); break;
        case Phase::Idle: break;
        }
        ImGui::Text(label(u8"状態：%s / 処理フレーム数 %llu"),state,static_cast<unsigned long long>(m_navigationFrames));
        ImGui::Text(label(u8"予算 通常1ms・経路不足時2ms / 直近 %.3f ms / 最大 %.3f ms"),m_navigationLastSliceMs,m_navigationPeakSliceMs);
        ImGui::Text(label(u8"直近の累積処理 %.3f ms / 最大累積 %.3f ms"),stats.totalMs,m_navigationPeakMs);
        ImGui::Text(label(u8"探索・接続・復元 %.3f ms / 短縮 %.3f ms"),stats.searchMs,stats.smoothingMs);
        ImGui::Text(label(u8"位置の安全確認（内訳） %.3f ms"),stats.groundMs);
        ImGui::Text(label(u8"探索回数 %llu / 展開ノード %llu"),
            static_cast<unsigned long long>(stats.searches),static_cast<unsigned long long>(stats.expandedNodes));
        ImGui::Text(label(u8"位置確認 %llu / 中心キャッシュ利用 %llu / 床検索 %llu"),
            static_cast<unsigned long long>(stats.nodeChecks),static_cast<unsigned long long>(stats.nodeCacheHits),
            static_cast<unsigned long long>(stats.floorQueries));
        ImGui::Text(label(u8"区間確認 %llu / 区間キャッシュ利用 %llu"),
            static_cast<unsigned long long>(stats.segmentChecks),static_cast<unsigned long long>(stats.edgeCacheHits));
        ImGui::TextWrapped(label(u8"探索は複数フレームで進めます。累積処理時間は計算に使った時間で、フレーム間の待ち時間は含みません。位置確認は各処理時間の内訳です。単一の点判定中は中断できないため約1msを少し超える場合があります。通常歩行は集計しません。"));
        if (ImGui::Button(label(u8"処理時間の最大値をリセット")))
        { m_navigationPeakMs=0; m_navigationPeakSliceMs=0; m_navigationMetrics.peakGroundMs=0; m_navigationLongestWaitMs=0; m_clickReactionPeakMs=0; }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode(label(u8"移動の安全確認")))
    {
        ImGui::TextUnformatted(label(u8"壁の押し戻し：廃止（危険な移動は拒否して安全位置へ復帰）"));
        const char* state=m_safeRecoveryFailed ? label(u8"有効な復帰先なし・移動停止") :
            m_restoredSafePosition ? label(u8"移動を拒否・安全位置へ復帰") :
            m_usedCertifiedPath ? label(u8"確認済み区間・停止点を利用") : label(u8"位置を再確認");
        ImGui::Text(label(u8"状態：%s"),state);
        ImGui::Text(label(u8"保証の再利用 %llu フレーム / 安全位置への復帰 %llu 回 / 位置の再確認 %llu 回"),
            static_cast<unsigned long long>(m_certifiedMovementFrames),
            static_cast<unsigned long long>(m_safePositionRestores),static_cast<unsigned long long>(m_positionRechecks));
        if (m_hasSafePlayerPosition)
            ImGui::Text(label(u8"最後の安全位置 X %.2f / Y %.2f / Z %.2f"),
                m_standingPoint.end.x,m_standingPoint.end.y,m_standingPoint.end.z);
        ImGui::TextWrapped(label(u8"床の高さ取得と確認済み経路の利用は維持します。経路外や床なしへの移動は拒否します。地形・身体が変わった場合は復帰先も再検査し、失効していれば開始地点を確認します。どちらも無効なら移動を停止します。"));
        if (ImGui::Button(label(u8"安全確認の回数をリセット")))
        { m_certifiedMovementFrames=0; m_safePositionRestores=0; m_positionRechecks=0; }
        ImGui::TreePop();
    }
    ImGui::SliderFloat(label(u8"プレイヤーの通常攻撃射程"), &m_playerAttackRange, 50.0f, 500.0f, "%.0f");
    ImGui::SliderFloat(label(u8"守護敵の通常攻撃射程"), &m_enemyAttackRange, 50.0f, 500.0f, "%.0f");
    ImGui::TextUnformatted(label(u8"射程は即時反映。未保存時は1対1の保存済み射程を使用します。"));
    if (ImGui::Button(label(u8"フィールドの射程を保存")))
    {
        /** @details （詳細）配置とは別に保存し、射程変更だけでマップを再構築しない。 */
        const auto path = RuntimePaths::Settings("field_attack_range.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << m_playerAttackRange << ' ' << m_enemyAttackRange << '\n';
        m_rangeSaveFailed = !RuntimePaths::CommitSettings(out, path);
    }
    if (m_rangeSaveFailed) ImGui::TextUnformatted(label(u8"射程設定を保存できませんでした。"));
    ImGui::Checkbox(label(u8"敵の移動経路（赤）"), &m_showEnemyPath);
    DrawGuardianSettings();
    const auto position = [&](const char* name, Vector3& p)
    {
        ImGui::PushID(name); ImGui::TextUnformatted(name);
        ImGui::DragFloat("X", &p.x, 1.0f); ImGui::DragFloat("Z", &p.z, 1.0f);
        ImGui::PopID();
    };
    ImGui::Separator();
    ImGui::SliderFloat(label(u8"マップ拡大率"),&m_editMapScale,0.25f,1.5f,"%.2f");
    ImGui::TextUnformatted(label(u8"地形・床・壁に同じ倍率を適用します。位置はワールド座標です。"));
    ImGui::Checkbox(label(u8"配置予定位置を表示"),&m_showPlacementPreview);
    ImGui::TextUnformatted(label(u8"正常：プレイヤー緑、敵は水色・青、タワー金、ネクサス紫／配置不可：赤"));
    if (std::abs(m_editMapScale-m_mapScale)>0.0001f)
        ImGui::TextUnformatted(label(u8"判定は反映済みの倍率で行います。倍率を保存して反映後、再確認してください。"));
    position(label(u8"プレイヤー開始位置"),m_editPlayerStart);
    position(label(u8"タワー前の敵"),m_editGuardians[0]);
    position(label(u8"ネクサス前の敵"),m_editGuardians[1]);
    position(label(u8"タワー"),m_editStructures[0]);
    position(label(u8"ネクサス"),m_editStructures[1]);
    const char* names[] = {label(u8"プレイヤー"),label(u8"タワー前の敵"),label(u8"ネクサス前の敵"),
        label(u8"タワー"),label(u8"ネクサス")};
    for (std::size_t i=0; i<5; ++i)
    {
        Vector3 marker{};
        const PlacementStatus status=CheckPlacement(i,marker);
        const char* reason=status==PlacementStatus::Valid ? label(u8"配置可能（床・歩行グリッド）") :
            status==PlacementStatus::NoFloor ? label(u8"床コリジョンがありません") :
            status==PlacementStatus::OutsideGrid ? label(u8"歩行グリッドの範囲外です") :
            status==PlacementStatus::StructureOverlap ? label(u8"別の建造物と重なっています") :
            label(u8"歩行不可のセル、または壁との重なりがあります");
        ImGui::Text("%s: %s",names[i],reason);
        if (status==PlacementStatus::NoFloor)
            ImGui::TextUnformatted(label(u8"床がないため、マーカーの高さは現在の位置を使用しています。"));
    }
    ImGui::TextUnformatted(label(u8"保存して反映するとフィールドを再読み込みし、開始位置に戻ります。"));
    if (ImGui::Button(label(u8"配置と倍率を保存して反映")))
    {
        const auto path = RuntimePaths::Settings("field_positions.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << m_editPlayerStart.x << ' ' << m_editPlayerStart.z << '\n';
        for (const auto& p : m_editGuardians) out << p.x << ' ' << p.z << '\n';
        for (const auto& p : m_editStructures) out << p.x << ' ' << p.z << '\n';
        out << m_editMapScale << '\n';
        out << m_characterBarHeight << ' ' << m_structureBarHeight << ' ' << m_characterBarWidth << ' '
            << m_characterBarSizeY << ' ' << m_structureBarWidth << ' ' << m_structureBarSizeY << '\n';
        m_fieldSaveFailed = !RuntimePaths::CommitSettings(out,path);
        if (!m_fieldSaveFailed) SceneManager::SetCurrentScene("FieldScene");
    }
    if (m_fieldSaveFailed) ImGui::TextUnformatted(label(u8"保存できませんでした。設定フォルダの書き込み権限を確認してください。"));
}

/** @brief （概要）先制命中の明滅と、シーン遷移前後の暗転を表示する。 */
void FieldScene::DrawEncounterTransition()
{
    const ImGuiViewport* viewport=ImGui::GetMainViewport();
    if (!viewport) return;
    ImDrawList* draw=ImGui::GetForegroundDrawList();
    const ImVec2 end(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
    if (m_firstImpactTime >= 0.0f && m_encounterFade < 0.0f && m_time-m_firstImpactTime < 0.12f)
        draw->AddRectFilled(viewport->Pos,end,IM_COL32(255,230,190,70));
    const float opacity=m_encounterFade >= 0.0f ? (std::clamp)(m_encounterFade/0.45f,0.0f,1.0f) :
        (std::clamp)(m_returnFade/0.45f,0.0f,1.0f);
    if (opacity > 0.0f)
        draw->AddRectFilled(viewport->Pos,end,IM_COL32(0,0,0,static_cast<int>(opacity*255.0f)));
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
    /** @details （詳細）対戦中にモデルサイズが変更された場合だけ、判定とグリッドを新しいサイズへ合わせる。 */
    float multiplier=m_loadedModelScaleMultiplier;
    std::ifstream modelSettings(RuntimePaths::Settings("player_model_settings.json"),std::ios::binary);
    if (modelSettings)
    {
        const std::string json((std::istreambuf_iterator<char>(modelSettings)),std::istreambuf_iterator<char>());
        if (ReadSetting(json,"characterScaleMultiplier",multiplier))
        {
            multiplier=(std::clamp)(multiplier,0.5f,3.0f);
            if (std::abs(multiplier-m_loadedModelScaleMultiplier)>0.0001f)
            {
                const float ratio=multiplier/m_loadedModelScaleMultiplier;
                m_archerScale*=ratio; m_archerGroundOffset*=ratio;
                m_bodyHeight*=ratio; m_bodyRadius*=ratio;
                m_loadedModelScaleMultiplier=multiplier;
                RebuildNavigationGrid();
            }
        }
    }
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
