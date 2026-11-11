#include "FieldScene.h"
#include "../system/scenemanager.h"
#include "../system/Inputmanager.h"
#include "../system/BoxDrawer.h"
#include "../system/SphereDrawer.h"
#include "../system/DebugUI.h"
#include "../system/renderer.h"
#include "../system/CShader.h"
#include "../system/MeshManager.h"
#include "../system/utility.h"
#include "../system/collision.h"
#include "../system/LineDrawer.h"
#include "../system/RuntimePaths.h"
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

namespace
{
    constexpr float kMoveSpeed = 145.0f;
    constexpr float kTowerModelHeight = 95.0f; ///< @brief （概要）フィールドのタワーの表示上の高さ。
    constexpr float kNexusModelHeight = 90.0f; ///< @brief （概要）縮小後のネクサスの表示上の高さ。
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
    DebugUI::SetFieldSettings(true);
    DebugUI::RedistDebugFunction([this]() { DrawFieldSettings(); });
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
    /** @details （詳細）HUDのImGui呼び出しはDebugUI::RenderのNewFrame後に行う。 */
    DebugUI::RegisterHUD([this]() { DrawMiniMap(); DrawEncounterTransition(); });
    if (SceneManager::Campaign().fadeInOnReturn)
    {
        m_returnFade=0.45f;
        SceneManager::Campaign().fadeInOnReturn=false;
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
    if (SceneManager::Campaign().playerHp <= 0) SceneManager::Campaign().playerHp = FieldCampaignState::kCharacterMaxHp;
    if (SceneManager::Campaign().returnToEncounter)
    {
        m_player.x = SceneManager::Campaign().returnX;
        m_player.z = SceneManager::Campaign().returnZ;
        m_player.y = m_floorCollision.GetGroundHeight(m_player.x, m_player.z);
        SceneManager::Campaign().returnToEncounter = false;
    }
    m_clickIndicator.init();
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
        const int hp=i==0 ? SceneManager::Campaign().playerHp :
            i<3 ? m_guardianPreviewHp[i-1] : SceneManager::Campaign().structureHp[i-3];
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
    /** @details （詳細）床がない場所は移動指示にせず、見えない平面への誤クリックを防ぐ。 */
    return m_floorCollision.RayCastGround(nearPoint, direction, hit);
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
    const auto& campaign = SceneManager::Campaign();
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

void FieldScene::SetMovePath(const Vector3& goal)
{
    m_path.clear(); m_searchPath.clear(); m_pathIndex = 0; m_hasMoveGoal = false;
    Node* start = m_navigationGrid.GetNodeFromWorld(m_player);
    Node* end = m_navigationGrid.GetNodeFromWorld(goal);
    if (!start || !end) return;
    if (!start->walkable) start = m_navigationGrid.FindAdjacentWalkableNode(start);
    if (!end->walkable) end = m_navigationGrid.FindAdjacentWalkableNode(end);
    if (!start || !end || !m_playerPathfinder.FindPath(m_navigationGrid,start,end)) return;
    const auto& nodes = m_playerPathfinder.GetPath();
    std::vector<Node*> ordered(nodes.rbegin(), nodes.rend());
    SetPathFromNodes(ordered);
}

void FieldScene::SetPathFromNodes(const std::vector<Node*>& nodes)
{
    m_path.clear(); m_searchPath.clear(); m_pathIndex = 0; m_hasMoveGoal = false;
    for (const auto* node : nodes) m_path.push_back(node->worldPos);
    /** @details （詳細）探索結果を保存し、短縮後の移動経路と比較できるようにする。 */
    m_searchPath = m_path;
    /** @details （詳細）直線で歩ける中間点は飛ばすが、壁を横切る近道は作らない。 */
    std::vector<Vector3> smooth;
    for (std::size_t i=0; i<m_path.size();)
    {
        std::size_t farthest=i;
        for (std::size_t j=i+1; j<m_path.size(); ++j)
        {
            if (!m_navigationGrid.IsLineWalkable(m_path[i],m_path[j],m_bodyRadius)) break;
            farthest=j;
        }
        smooth.push_back(m_path[farthest]);
        i=farthest+1;
    }
    m_path.swap(smooth);
    m_pathIndex=0;
    m_hasMoveGoal=!m_path.empty();
    if (m_hasMoveGoal) m_moveGoal=m_path.back();
}

/** @brief （概要）歩けるグリッドを移動距離順に調べ、最初に到達した建造物の射程内へ経路を作る。 */
bool FieldScene::SetStructureAttackPath(const Vector3& target)
{
    m_path.clear(); m_searchPath.clear(); m_pathIndex = 0; m_hasMoveGoal = false;
    Node* start = m_navigationGrid.GetNodeFromWorld(m_player);
    if (!start) return false;
    if (!start->walkable) start = m_navigationGrid.FindAdjacentWalkableNode(start);
    if (!start) return false;
    const int width = m_navigationGrid.GetWidth(), height = m_navigationGrid.GetHeight();
    if (width <= 0 || height <= 0) return false;
    const auto indexOf = [width](const Node* node) { return node->z * width + node->x; };
    const int count = width * height;
    std::vector<float> distance(count, FLT_MAX);
    std::vector<int> parent(count, -1);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    const int startIndex = indexOf(start);
    distance[startIndex] = FlatDistance(m_player, start->worldPos);
    open.emplace(distance[startIndex], startIndex);
    std::vector<Node*> neighbors;
    int destination = -1;
    while (!open.empty())
    {
        const auto [cost, index] = open.top(); open.pop();
        if (cost > distance[index]) continue;
        Node* current = m_navigationGrid.GetNode(index % width, index / width);
        /** @details （詳細）候補は足元から頭までのカプセルが壁に重ならない位置に限る。 */
        if (FlatDistance(current->worldPos, target) <= m_playerAttackRange)
        {
            const float axisLength = (std::max)(0.0f, m_bodyHeight - 2.0f * m_bodyRadius);
            const int intervals = (std::max)(1, static_cast<int>(std::ceil(axisLength / m_bodyRadius)));
            bool clear = true;
            for (int i = 0; i <= intervals; ++i)
            {
                const Vector3 center = current->worldPos + Vector3(0, m_bodyRadius + axisLength * i / intervals, 0);
                if (m_wallCollision.IsBlocked(center, m_bodyRadius)) { clear = false; break; }
            }
            if (clear) { destination = index; break; }
        }
        m_navigationGrid.GetNeighbors(current, neighbors);
        for (Node* next : neighbors)
        {
            const int nextIndex = indexOf(next);
            const float nextCost = cost + FlatDistance(current->worldPos, next->worldPos);
            if (nextCost < distance[nextIndex])
            {
                distance[nextIndex] = nextCost;
                parent[nextIndex] = index;
                open.emplace(nextCost, nextIndex);
            }
        }
    }
    if (destination < 0) return false;
    std::vector<Node*> nodes;
    for (int index = destination; index >= 0; index = parent[index])
        nodes.push_back(m_navigationGrid.GetNode(index % width, index / width));
    std::reverse(nodes.begin(), nodes.end());
    SetPathFromNodes(nodes);
    return m_hasMoveGoal;
}

void FieldScene::RebuildNavigationGrid()
{
    /** @details （詳細）建造物を登録する前の地形を保存し、配置確認で自分自身と重ならないようにする。 */
    if (m_cameraMin.x < m_cameraMax.x && m_cameraMin.z < m_cameraMax.z)
        m_navigationGrid.Build(m_floorCollision,m_wallCollision,m_cameraMin.x,m_cameraMax.x,
            m_cameraMin.z,m_cameraMax.z,20.0f,m_bodyRadius);
    m_terrainWalkable.clear();
    for (int z=0; z<m_navigationGrid.GetHeight(); ++z)
        for (int x=0; x<m_navigationGrid.GetWidth(); ++x)
            m_terrainWalkable.push_back(m_navigationGrid.GetNode(x,z)->walkable);
    for (int i=0; i<2; ++i)
        if (SceneManager::Campaign().structureHp[i] > 0)
            m_navigationGrid.AddObstacle(m_structures[i],40.0f);
}

int FieldScene::AvailableTarget() const
{
    const auto& state = SceneManager::Campaign();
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
        if (SceneManager::Campaign().structureHp[i] <= 0) continue;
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
    if (player) { m_path.clear(); m_hasMoveGoal = false; }
}

void FieldScene::UpdateCharacterAnimations(float dt)
{
    if (!m_archerReady) return;
    for (int actor=0; actor<3; ++actor)
    {
        const auto& attack = m_attacks[actor];
        const bool drawing = attack.phase == AttackPhase::Prepare || attack.phase == AttackPhase::Commit;
        const bool recovering = attack.phase == AttackPhase::Recovery;
        const bool running = actor == 0 && m_hasMoveGoal && !drawing;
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

void FieldScene::Fire(bool player, int target, const Vector3& direction, float firstFrameTime)
{
    if (target < 0) return;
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
    const float dt = (std::min)(0.05f, static_cast<float>(delta)/1000000.0f);
    m_time += dt;
    auto& input = CInputManager::GetInstance();
    auto& state = SceneManager::Campaign();
    if (m_nexusEndHold >= 0.0f)
    {
        m_nexusEndHold -= dt;
        if (m_nexusEndHold <= 0.0f) SceneManager::SetCurrentScene("ResultScene");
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
    const bool settingsCapturingMouse = DebugUI::WantCaptureMouse() || ImGui::GetIO().WantTextInput;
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

    /** @details （詳細）クリック経路上の次の点に進み、各フレームで壁の押し戻しを適用する。 */
    if (m_hasMoveGoal && m_pathIndex < m_path.size() &&
        m_attacks[0].phase != AttackPhase::Prepare && m_attacks[0].phase != AttackPhase::Commit)
    {
        Vector3 toGoal = m_path[m_pathIndex]-m_player; toGoal.y = 0.0f;
        const float distance = toGoal.Length();
        /** @details （詳細）最後の地点は射程境界付近でも届くよう、ほぼ到着してから完了する。 */
        const float arrivalDistance = m_pathIndex + 1 == m_path.size() ? 0.1f : 4.0f;
        if (distance < arrivalDistance)
        {
            ++m_pathIndex;
            if (m_pathIndex >= m_path.size()) m_hasMoveGoal = false;
        }
        else
        {
            toGoal /= distance;
            m_playerTargetYaw = FacingYaw(toGoal);
            m_player += toGoal*(std::min)(distance,kMoveSpeed*dt);
        }
    }
    if (m_mapReady)
    {
        /** @details （詳細）カプセル軸上の複数の球で壁を押し戻し、足元から頭までの接触を考慮する。 */
        const float axisLength=(std::max)(0.0f,m_bodyHeight-2.0f*m_bodyRadius);
        const int intervals=(std::max)(1,static_cast<int>(std::ceil(axisLength/m_bodyRadius)));
        for (int i=0; i<=intervals; ++i)
        {
            const float y=m_bodyRadius+axisLength*i/intervals;
            const Vector3 center=m_player+Vector3(0,y,0);
            const Vector3 resolved=m_wallCollision.ResolveSphere(center,m_bodyRadius);
            m_player.x += resolved.x-center.x;
            m_player.z += resolved.z-center.z;
        }
        m_player.y = m_floorCollision.GetGroundHeight(m_player.x, m_player.z);
    }
    /** @details （詳細）開始地点では1秒に1HP回復し、離れたら端数を消す。 */
    if (FlatDistance(m_player, m_playerStart) < 70.0f && state.playerHp < FieldCampaignState::kCharacterMaxHp)
    {
        m_healProgress += dt;
        if (m_healProgress >= 1.0f) { state.playerHp=(std::min)(FieldCampaignState::kCharacterMaxHp,state.playerHp+100); m_healProgress -= 1.0f; }
    }
    else m_healProgress = 0.0f;

    const int target = AvailableTarget();
    m_target = target;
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
        m_attackMoveArmed = false;
        const int picked = m_hoverTarget;
        if (picked >= 0)
        {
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
            else { m_path.clear(); m_hasMoveGoal = false; }
        }
        else if (hasMouseGround)
        {
            if (m_attacks[0].phase == AttackPhase::Prepare) m_attacks[0] = {};
            m_orderedTarget = -1;
            m_attackMoveActive = attackMoveClick;
            m_attackMoveClickPosition = m_mouseWorld;
            SetMovePath(m_mouseWorld);
            /** @details （詳細）移動先が補正された場合も、クリックした地点だけを表示する。 */
            m_clickIndicator.Show(m_mouseWorld+Vector3(0,0.5f,0),false);
        }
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
            m_path.clear();
            m_hasMoveGoal = false;
        }
        else if (!m_hasMoveGoal) m_attackMoveActive = false;
    }
    if (m_orderedTarget >= 0 && m_orderedTarget != target)
        m_orderedTarget = -1;
    if (m_orderedTarget == target && target >= 0)
    {
        if (FlatDistance(m_player,targetPos) > m_playerAttackRange && !m_hasMoveGoal)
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
    /** @details （詳細）フィールドではボスもQを使わず、射程内で通常攻撃のみ撃つ。 */
    if (m_enemyAttackEnabled && target >= 0 && target < 2 && m_attacks[target+1].phase == AttackPhase::Ready &&
        FlatDistance(m_player, m_guardians[target]) <= m_enemyAttackRange)
    {
        Vector3 direction = m_player-m_guardians[target]; direction.y = 0; direction.Normalize();
        StartAttack(false,target);
    }

    /** @details （詳細）待機中はプレイヤーへ向きを変え、攻撃中は開始時の目標角度を保つ。 */
    for (std::size_t i=0; i<m_guardians.size(); ++i)
    {
        const Vector3 direction = m_player-m_guardians[i];
        if (m_attacks[i+1].phase == AttackPhase::Ready &&
            direction.x*direction.x+direction.z*direction.z > 0.0001f)
            m_guardianTargetYaw[i] = FacingYaw(direction);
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
    const auto& state = SceneManager::Campaign();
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
        const auto& campaign = SceneManager::Campaign();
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
        for (std::size_t i=1; i<m_path.size(); ++i)
            line(m_path[i-1]+lift,m_path[i]+lift,moveColor);
        /** @details （詳細）経由点が一つでも、現在位置から次の地点までの予定経路を示す。 */
        if (m_hasMoveGoal && m_pathIndex < m_path.size())
            line(m_player+lift,m_path[m_pathIndex]+lift,moveColor);
    }
    SetLineWidth(1.5f);
    if (m_showEnemyPath)
        for (const auto& enemyPath : m_enemyPaths) path(enemyPath,Color(1.0f,0.1f,0.1f,1.0f));
    if (m_showVision)
    {
        const int active = AvailableTarget();
        if (active >= 0 && active < 2)
        {
            /** @details （詳細）守護敵の攻撃開始判定と同じ半径を使う。 */
            const Vector3 center = m_guardians[active]+Vector3(0,5,0);
            constexpr int segments = 64;
            for (int i=0; i<segments; ++i)
            {
                const float a = 2.0f*PI*i/segments, b = 2.0f*PI*(i+1)/segments;
                line(center+Vector3(std::cos(a)*m_enemyAttackRange,0,std::sin(a)*m_enemyAttackRange),
                    center+Vector3(std::cos(b)*m_enemyAttackRange,0,std::sin(b)*m_enemyAttackRange),
                    Color(1.0f,0.4f,0.1f,1.0f));
            }
        }
    }
}

/** @brief （概要）フィールド配置とデバッグ表示を調整し、配置を保存する。 */
void FieldScene::DrawFieldSettings()
{
    const auto label = [](const char8_t* s) { return reinterpret_cast<const char*>(s); };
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
    ImGui::Checkbox(label(u8"敵の視界・攻撃範囲（橙）"), &m_showVision);
    ImGui::TextUnformatted(label(u8"現在は視界と攻撃範囲が同じです"));
    ImGui::Checkbox(label(u8"敵の移動経路（赤）"), &m_showEnemyPath);
    ImGui::TextUnformatted(label(u8"守護敵は待機型のため、現在は移動経路がありません"));
    /** @details （詳細）無効に切り替えた時は発射前の攻撃を中止する。発射済みの矢はそのまま飛ぶ。 */
    if (ImGui::Checkbox(label(u8"敵の攻撃を有効にする"), &m_enemyAttackEnabled) && !m_enemyAttackEnabled)
    {
        for (std::size_t i=1; i<m_attacks.size(); ++i) m_attacks[i] = {};
    }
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
    DebugUI::ClearDebugFunctions();
}

void FieldScene::OnSuspend()
{
    /** @details （詳細）描画資源は保持し、他のシーンで呼ばれるImGuiの登録だけ解除する。 */
    DebugUI::ClearDebugFunctions();
}

void FieldScene::OnResume()
{
    /** @details （詳細）フィールドの設定・HUDを再登録する。モデルや床、壁、グリッドは再作成しない。 */
    DebugUI::SetFieldSettings(true);
    DebugUI::RedistDebugFunction([this]() { DrawFieldSettings(); });
    DebugUI::RegisterHUD([this]() { DrawMiniMap(); DrawEncounterTransition(); });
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
    auto& campaign = SceneManager::Campaign();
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
    m_player.y = m_floorCollision.GetGroundHeight(m_player.x,m_player.z);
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
