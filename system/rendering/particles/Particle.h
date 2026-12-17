/** @file
 * @brief （概要）粒子の位置・速度・重力・寿命・不透明度・大きさと、それらの時間変化を表す。
 */
#pragma once

#include "../../core/CommonTypes.h"

class Camera;
class ParticleBillboard;

class Particle
{
private:

    Vector3 m_position{}; ///< @brief （概要）現在のワールド位置。
    Vector3 m_velocity{}; ///< @brief （概要）速度。単位はワールド距離／秒。
    float m_gravity = 100.0f; ///< @brief （概要）Y速度から毎秒引く加速度。100ワールド距離／秒²で、物理実測値ではない。

    float m_lifeTime = 1.0f; ///< @brief （概要）発生から消えるまでの総秒数。Initで渡された寿命へ置き換わる。
    float m_elapsedTime = 0.0f; ///< @brief （概要）発生から経過した秒数。スロー・停止の扱いは呼び出し側のdeltaTimeに従う。

    Vector3 m_scale{ 50.0f, 50.0f, 50.0f }; ///< @brief （概要）基準矩形へ掛ける現在の描画拡縮。初期値はInit時に置き換える。
    Vector3 m_startScale{ 50.0f, 50.0f, 50.0f }; ///< @brief （概要）発生時の大きさ。寿命比に応じた縮小の基準。

    float m_alpha = 1.0f; ///< @brief （概要）不透明度。1は不透明、0は透明で、寿命の進行に合わせて減らす。

public:

    /** @brief （概要）発生時の状態と寿命を記録する。
     * @param position （引数）発生ワールド位置。
     * @param velocity （引数）ワールド距離／秒の初速度。
     * @param lifeTime （引数）寿命（秒）。Updateが寿命比の分母に使うため正の値を渡す。
     * @param scale （引数）画像の基準矩形へ掛ける初期拡縮。 */
    void Init(
        const Vector3& position,
        const Vector3& velocity,
        float lifeTime,
        const Vector3& scale
    );

    /** @brief （概要）重力・移動・寿命比から大きさと不透明度を進める。
     * @param deltaTime （引数）この更新で進める秒数。マイクロ秒をそのまま渡さない。 */
    void Update(float deltaTime);

    void Draw(
        ParticleBillboard& billboard,
        const Camera& camera
    );

    /** @brief （概要）経過秒数が寿命に達していないか確認する。
     * @return （戻り値）まだ表示可能ならtrue。削除は管理側が担当する。 */
    bool IsAlive() const;
};