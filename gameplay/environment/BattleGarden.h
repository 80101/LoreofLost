/** @file
 * @brief （概要）1対1専用の回復花と、花への進路を分ける短い苔石壁。
 */
#pragma once
#include "HealingFlowerRules.h"
#include "../../system/core/CommonTypes.h"
#include "../../system/math/Transform.h"
#include "../../system/collision/Collision.h"
#include "../objects/DamageTarget.h"
#include "../../system/animation/CAnimationObject.h"
#include "../../system/animation/CAnimationData.h"
#include "../../system/rendering/CStaticMeshRenderer.h"
#include "../../system/rendering/CShader.h"
#include <array>
#include <vector>

class MapCollision;

/** @brief （概要）満開時だけ通常攻撃の対象になる。株は再生成せず、世代で矢を識別する。 */
class HealingFlower final : public DamageTarget
{
public:
    HealingFlowerRules::Growth growth;
    CAnimationObject animation;
    Vector3 ground = Vector3::Zero; ///< @brief （概要）モデルの株元。攻撃用の球中心とは分ける。
    void Place(const Vector3& position);
    void Damage(int) override { growth.TryHarvest(growth.generation); }
    bool IsDead() const override { return !growth.Ready(); }
    int GetGeneration() const override { return growth.generation; }
    const GM31::GE::Collision::BoundingSphere& GetWorldBoundingSphere() const override { return m_sphere; }
    Vector3 getPos() const override { return m_sphere.center; }
    SRT getSRT() const override { SRT s{};s.pos=ground;return s; }
private:
    GM31::GE::Collision::BoundingSphere m_sphere{};
};

/** @brief （概要）対称配置・素材の寿命と開花表示を管理する。取得時刻とHPの確定は戦闘側が担当する。 */
class BattleGarden final
{
public:
    /** @brief （概要）壁と花のモデルを読み、実際の床範囲に対称配置する。
     * @param floor （引数）株元と壁の接地高さを取得する床。
     * @param minimum （引数）床のXZ最小座標。
     * @param maximum （引数）床のXZ最大座標。
     * @param enabled （引数）通常対戦のみtrue。練習の配置・課題を変更しない。 */
    void Initialize(MapCollision& floor,const Vector3& minimum,const Vector3& maximum,bool enabled);
    void Reset(bool enabled);
    void Advance(float seconds);
    void Draw();
    /** @brief （概要）現在の花の姿勢と壁を、既に設定済みの深度シェーダーへ描く。 */
    void DrawShadow();
    /** @brief （概要）描画壁の外形と一致する閉じた箱を一度生成し、歩行判定へ渡す。 */
    std::vector<std::array<Vector3,3>> WallTriangles() const;
    /** @brief （概要）敵・勝利資源より後の優先順位で、満開の花をレイ選択する。 */
    HealingFlower* Pick(const GM31::GE::Collision::Ray& ray);
    HealingFlower* Find(DamageTarget* target);
    std::array<HealingFlower,2>& Flowers() { return m_flowers; }
    bool Enabled() const { return m_enabled; }
private:
    bool m_enabled=false;
    bool m_ready=false;
    std::array<HealingFlower,2> m_flowers;
    std::array<SRT,2> m_walls{}; ///< @brief （概要）描画と通行判定で共有する壁の配置。
    CAnimationMeshBlender m_flowerMesh;
    CAnimationData m_animationData;
    CStaticMesh m_wallMesh;
    CStaticMeshRenderer m_wallRenderer;
    CShader m_flowerShader; ///< @brief （概要）花弁の法線もスキニングする環境用照明。人物の三点照明とは分離する。
};
