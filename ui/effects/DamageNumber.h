/** @file
 * @brief （概要）ダメージ数値の生成・移動・フェード表示。
 */
#pragma once

#include <cstdint>
#include <string>
#include <d2d1.h>

#include "../../system/core/CommonTypes.h"

class Camera;

class DamageNumber
{
public:

    void Start(
        int damage,
        const Vector3& worldPosition,
        const Vector3& attackDirection,
        const Camera& camera,
        const float & fontsize,
        const D2D1_COLOR_F& color
    );

    void Update(uint64_t delta);
    /** @brief （概要）既存の浮上・フェードを使い、回復だけ緑色の「+HP」で表示する。
     * @param amount （引数）実際に増えたHP。最大HPで切り詰めた後の値。
     * @param position （引数）表示を開始するワールド座標。
     * @param camera （引数）現在の投影カメラ。 */
    void StartHealing(int amount,const Vector3& position,const Camera& camera);

    void Draw();

    bool IsDead() const
    {
        return m_dead;
    }

private:

    //========================================
    // 演出設定
    //========================================

    // 表示時間（秒）
    float m_lifetime = 0.45f;

    // 移動距離（画面上のピクセル）
    float m_moveDistance = 80.0f;

    // 元のサイズ
    float m_baseSize = 40.0f;

    // 最大サイズ倍率
    float m_maxScale = 1.0f;

    // 拡大する時間の割合
    float m_scaleUpRatio = 0.4f;

    // 色
    D2D1_COLOR_F m_color = D2D1::ColorF(D2D1::ColorF::White);

    //========================================
    // 状態
    //========================================

    // 初期位置
    Vector2 m_startPosition = Vector2(0, 0);

    // ダメージ値
    int m_damage = 0;
    bool m_healing=false; ///< @brief （概要）回復数値にだけ+記号を付ける。ダメージの既存表示は変えない。

    // 画面上の位置
    Vector2 m_screenPosition = Vector2(0, 0);

    // 画面上での移動方向
    Vector2 m_screenDirection = Vector2(0, 0);

    // 経過時間
    float m_elapsed = 0.0f;

    // 現在の文字サイズ倍率
    float m_scale = 1.0f;

    // 透明度
    float m_alpha = 1.0f;

    bool m_dead = false;
};
