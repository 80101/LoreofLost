/** @file
 * @brief （概要）回復花・短い壁の素材、対称配置、開花アニメーションの描画。
 */
#include "BattleGarden.h"
#include "../../system/collision/MapCollision.h"
#include "../../system/resources/MeshManager.h"
#include <algorithm>
#include <cfloat>

namespace
{
    constexpr float kWallLength=120.f,kWallHeight=42.f,kWallDepth=28.f; ///< @brief （概要）苔石壁モデルのワールド寸法。通行用の箱も同じ外形にする。
    constexpr float kFlowerScale=.8f; ///< @brief （概要）花の元寸法に対する描画倍率。満開の直径は約57ワールド単位。
    const char* kFlowerModel="assets/model/Environment/HealingFlower/Exports/healing_flower_game.fbx";
}

void HealingFlower::Place(const Vector3& position)
{
    ground=position;
    /** @details （詳細）Y+18・半径19は満開の中心部を狙う球。葉全体を巨大な当たり判定にはしない。 */
    m_sphere.center=ground+Vector3(0,18,0);m_sphere.radius=19.f;
}

void BattleGarden::Initialize(MapCollision& floor,const Vector3& minimum,const Vector3& maximum,bool enabled)
{
    m_enabled=enabled;
    if (!enabled) { Reset(false);return; }
    m_flowerMesh.Load(kFlowerModel,"assets/model/Environment/HealingFlower/Exports/");
    /** @details （詳細）中心部・雄しべに使う金色素材だけを輪郭から除外する。素材番号の並び替えに依存せず、ロード時に一度分類する。 */
    m_outlineSubsets.clear();
    for(const auto& subset:m_flowerMesh.GetSubsets())
        m_outlineSubsets.push_back(subset.MtrlName.find("nectar_gold")==std::string::npos);
    m_flowerShader.Create("shader/environmentSkinVS.hlsl","shader/vertexLightingPS.hlsl");
    m_animationData.LoadAnimation(kFlowerModel,"opening");
    const auto* opening=m_animationData.GetAnimation("opening");
    m_wallMesh.Load("assets/model/Environment/MossyStoneWall/arena_mossy_wall.obj",
        "assets/model/Environment/MossyStoneWall/Textures/");
    m_wallRenderer.Init(m_wallMesh);
    m_ready=opening && !m_flowerMesh.GetVertices().empty() && !m_wallMesh.GetVertices().empty();
    const Vector3 center=(minimum+maximum)*.5f;
    const float width=maximum.x-minimum.x,depth=maximum.z-minimum.z;
    for (size_t i=0;i<m_flowers.size();++i)
    {
        const float sign=i==0 ? -1.f : 1.f;
        /** @details （詳細）X15%・Z32%は花の中心からの距離、壁はX10%・Z19%。180度対称で中央資源と両端通路を空ける。 */
        Vector3 flower(center.x+sign*width*.15f,0,center.z-sign*depth*.32f);
        flower.y=floor.GetGroundHeight(flower.x,flower.z);
        m_flowers[i].Place(flower);
        m_flowers[i].animation.Init();m_flowers[i].animation.SetAnimationMesh(&m_flowerMesh);
        m_flowers[i].animation.PlayAnimation(opening,false);
        auto& wall=m_walls[i];wall.pos=Vector3(center.x+sign*width*.10f,0,center.z-sign*depth*.19f);
        wall.pos.y=floor.GetGroundHeight(wall.pos.x,wall.pos.z)-.8f;
        wall.scale=Vector3(1,1,1);wall.rot=Vector3::Zero;
    }
    Reset(enabled);
}

void BattleGarden::Reset(bool enabled)
{
    m_enabled=enabled;
    m_hoveredFlower=nullptr;
    for (auto& flower:m_flowers)
    {
        flower.growth.Reset(enabled);
        if(m_ready) flower.animation.SetNormalizedTime(0);
    }
}

void BattleGarden::Advance(float seconds)
{
    if (!m_enabled) return;
    for (auto& flower:m_flowers) flower.growth.Advance(seconds);
}

void BattleGarden::DrawShadow()
{
    if (!m_enabled || !m_ready) return;
    for (auto& flower:m_flowers)
    {
        if(!flower.growth.enabled)continue;
        SRT pose{};pose.pos=flower.ground;pose.scale=Vector3(kFlowerScale,kFlowerScale,kFlowerScale);
        auto world=pose.GetMatrix();Renderer::SetWorldMatrix(&world);
        flower.animation.SetNormalizedTime(flower.growth.OpenFraction());flower.animation.Draw();
    }
    for (const auto& wall:m_walls)
    {
        auto world=wall.GetMatrix();Renderer::SetWorldMatrix(&world);m_wallRenderer.Draw();
    }
}

void BattleGarden::Draw(bool allowHover)
{
    if (!m_enabled || !m_ready) return;
    ShaderManager::Get<CShader>("Shader3D")->SetGPU();
    for (const auto& wall:m_walls)
    {
        auto world=wall.GetMatrix();Renderer::SetWorldMatrix(&world);m_wallRenderer.Draw();
    }
    m_flowerShader.SetGPU();
    for (auto& flower:m_flowers)
    {
        if(!flower.growth.enabled)continue;
        SRT pose{};pose.pos=flower.ground;pose.scale=Vector3(kFlowerScale,kFlowerScale,kFlowerScale);
        auto world=pose.GetMatrix();Renderer::SetWorldMatrix(&world);
        flower.animation.SetNormalizedTime(flower.growth.OpenFraction());flower.animation.Draw();
        if(allowHover && &flower==m_hoveredFlower && !flower.IsDead())
        {
            /** @details （詳細）0.8は資源のホバー時と同じ輪郭の厚さ（ワールド単位）。RGBA(1,0,0,1)は同じ不透明な赤。
             * 花弁・葉・茎に輪郭を描き、中心部は通常のモデル表示だけを保つ。
             * 既存の反転ハル法・深度テストを使い、キャラクターや壁の前へ透かして表示しない。 */
            Renderer::SetOutline(.8f,1.f,0.f,0.f,1.f);
            Renderer::SetCullMode(D3D11_CULL_FRONT);
            ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
            flower.animation.Draw([this](std::size_t subset){return subset<m_outlineSubsets.size() && m_outlineSubsets[subset];});
            Renderer::SetCullMode(D3D11_CULL_BACK);
            m_flowerShader.SetGPU();
        }
    }
    ShaderManager::Get<CShader>("Shader3D")->SetGPU();
}

std::vector<std::array<Vector3,3>> BattleGarden::WallTriangles() const
{
    std::vector<std::array<Vector3,3>> triangles;
    if (!m_enabled) return triangles;
    for (const auto& wall:m_walls)
    {
        const Vector3 h(kWallLength*.5f,kWallHeight,kWallDepth*.5f);
        std::array<Vector3,8> p;
        for (int i=0;i<8;++i) p[i]=wall.pos+Vector3(i&1 ? h.x : -h.x,i&2 ? h.y : 0,i&4 ? h.z : -h.z);
        /** @details （詳細）6面を2三角形ずつに分ける。内部まで歩行不可にできるよう、同じ向きの閉じた面を渡す。 */
        constexpr int faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
        for (const auto& f:faces){triangles.push_back({p[f[0]],p[f[1]],p[f[2]]});triangles.push_back({p[f[0]],p[f[2]],p[f[3]]});}
    }
    return triangles;
}

HealingFlower* BattleGarden::Pick(const GM31::GE::Collision::Ray& ray)
{
    HealingFlower* result=nullptr;float nearest=FLT_MAX;
    for (auto& flower:m_flowers)
    {
        if (flower.IsDead()) continue;
        auto sphere=flower.GetWorldBoundingSphere();sphere.radius=27.f; // @brief （概要）クリック用は花弁を含める。矢の命中半径19とは分離する。
        float distance=0;
        if(GM31::GE::Collision::CollisionRaySphere(ray.origin,ray.direction,sphere,distance) && distance<nearest)
        {result=&flower;nearest=distance;}
    }
    return result;
}

HealingFlower* BattleGarden::Find(DamageTarget* target)
{
    for (auto& flower:m_flowers) if(target==&flower) return &flower;
    return nullptr;
}
