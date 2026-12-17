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
    HealingFlowerRules::Growth growth; ///< @brief （概要）この株の開花時計・世代・取得可否。HP回復は戦闘確定側が担当する。
    CAnimationObject animation; ///< @brief （概要）この株だけの姿勢。成長率から再生位置を決め、花同士で姿勢を共有しない。
    Vector3 ground = Vector3::Zero; ///< @brief （概要）モデルの株元。攻撃用の球中心とは分ける。
    /** @brief （概要）株元を置き、命中対象の球を株元より上へ配置する。
     * @param position （引数）床へ接地済みのワールド座標。 */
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
     * @param enabled （引数）素材を読み込む場合true。練習では花の有効化を課題ごとに別途指定する。 */
    void Initialize(MapCollision& floor,const Vector3& minimum,const Vector3& maximum,bool enabled);
    /** @brief （概要）花の成長・ホバー・見た目を初期化する。モデルと壁の配置・GPU資源は保持する。
     * @param enabled （引数）環境全体を使うか。花だけの課題別切替はSetPracticeFlowersで後から指定する。
     * @pre （前提）再出現前の花を狙う矢は呼び出し側で先に破棄する。 */
    void Reset(bool enabled);
    /** @brief （概要）有効な花の成長時計だけを進める。
     * @param seconds （引数）スロー・停止を反映済みの戦闘秒数。生成やHP回復は行わない。 */
    void Advance(float seconds);
    /** @brief （概要）練習では壁を本番と共通にし、花は取得課題の1株だけを有効にする。
     * @param flowers （引数）回復花の課題だけtrue。保存済みの開花秒数は変更しない。 */
    void SetPracticeFlowers(bool flowers) { for(size_t i=0;i<m_flowers.size();++i)m_flowers[i].growth.Reset(flowers&&i==0); }
    /** @brief （概要）迂回練習の開始・目的地を、実際に描画と衝突に使う最初の壁へ合わせる。 */
    Vector3 PracticeWallCenter() const { return m_walls[0].pos; }
    /** @brief （概要）両株へ共通の成長秒数を反映する。HP・取得者・保存処理には触れない。
     * @param initial （引数）初回の開花待ち秒数。
     * @param regrow （引数）取得後の再開花秒数。 */
    void ConfigureGrowth(float initial,float regrow) { for(auto& flower:m_flowers)flower.growth.Configure(initial,regrow); }
    /** @brief （概要）通常表示と、満開時の中心部を除く赤いホバー輪郭を描く。
     * @param allowHover （引数）対戦中かつメニュー・UI操作中でない場合だけtrue。 */
    void Draw(bool allowHover);
    /** @brief （概要）実際のクリック選択と同じ対象を輪郭へ渡す。nullptrで解除する。
     * @param target （引数）この更新の入力選択対象。花以外なら強調しない。 */
    void SetHoveredTarget(DamageTarget* target) { m_hoveredFlower=Find(target); }
    /** @brief （概要）現在の花の姿勢と壁を、既に設定済みの深度シェーダーへ描く。 */
    void DrawShadow();
    /** @brief （概要）描画壁の外形と一致する閉じた箱を一度生成し、歩行判定へ渡す。 */
    std::vector<std::array<Vector3,3>> WallTriangles() const;
    /** @brief （概要）敵・勝利資源より後の優先順位で、満開の花をレイ選択する。 */
    HealingFlower* Pick(const GM31::GE::Collision::Ray& ray);
    /** @brief （概要）対象がこの環境の花なら、シーン寿命内の非所有参照を返す。
     * @param target （引数）命中・ホバーで得た対象。nullptrも許可する。
     * @return （戻り値）一致する株。花以外ならnullptrで、開花状態はここでは判定しない。 */
    HealingFlower* Find(DamageTarget* target);
    std::array<HealingFlower,2>& Flowers() { return m_flowers; }
    bool Enabled() const { return m_enabled; }
private:
    bool m_enabled=false; ///< @brief （概要）壁・花を含む環境全体の実行時の有効状態。素材読込の成否とは別。
    bool m_ready=false; ///< @brief （概要）開花モーションと花・壁メッシュが描画に必要なデータを持つか。
    HealingFlower* m_hoveredFlower=nullptr; ///< @brief （概要）シーン内に保持する花への参照。取得・リセット・UI操作中は描画側でも無効にする。
    std::vector<bool> m_outlineSubsets; ///< @brief （概要）中心部の金色素材以外を輪郭の対象にする。通常表示・影には適用しない。
    std::array<HealingFlower,2> m_flowers; ///< @brief （概要）対称配置した2株の所有データ。練習は最初の1株だけを有効にする。
    std::array<SRT,2> m_walls{}; ///< @brief （概要）描画と通行判定で共有する壁の配置。
    CAnimationMeshBlender m_flowerMesh;
    CAnimationData m_animationData;
    CStaticMesh m_wallMesh;
    CStaticMeshRenderer m_wallRenderer;
    CShader m_flowerShader; ///< @brief （概要）花弁の法線もスキニングする環境用照明。人物の三点照明とは分離する。
};
