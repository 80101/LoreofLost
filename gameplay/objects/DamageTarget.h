/** @file
 * @brief （概要）攻撃対象の位置・当たり判定・生存状態とダメージ受付の共通契約。
 */
#pragma once

// 攻撃可能オブジェクト用のインターフェース

class DamageTarget
{
public:
    virtual ~DamageTarget() = default;
    /** @brief （概要）同じ格納先で対象が再生成されたことを識別する番号。
     * @details （詳細）資源の再出現などでは攻撃開始時の番号と比較し、古い攻撃を次の対象へ適用しない。
     *          世代を区別しない対象の既定値は0。 */
    virtual int GetGeneration() const { return 0; }

    // ダメージを受ける
    virtual void Damage(int damage) = 0;

    // 死亡判定
    virtual bool IsDead() const = 0;

    virtual const GM31::GE::Collision::BoundingSphere& GetWorldBoundingSphere() const = 0;

    virtual Vector3 getPos() const = 0;

    virtual SRT getSRT() const = 0;
};

