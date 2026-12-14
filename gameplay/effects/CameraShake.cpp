/** @file
 * @brief （概要）ノイズと減衰による位置・回転の揺れ。基準カメラの移動とは別に適用する。
 */
#include "CameraShake.h"

#include <algorithm>
#include <cmath>


//==================================================
// シェイク開始
//==================================================

void CameraShake::Start(
    float intensity,
    float duration,
    Direction direction,
    float frequency,
    Falloff falloff,
    float rotationIntensity)
{
    m_intensity = intensity;
    m_duration = duration;
    m_direction = direction;
    m_frequency = frequency;
    m_falloff = falloff;

    // 回転の強さ
    m_rotationIntensity = rotationIntensity;

    m_elapsed = 0.0f;
    m_noiseTime = 0.0f;

    m_active = true;

    m_offset = Vector3(0, 0, 0);
    m_rotationOffset = Vector3(0, 0, 0);
}


//==================================================
// 毎フレーム更新
//==================================================

void CameraShake::Update(uint64_t delta)
{
    //========================================
    // シェイクしていない
    //========================================

    if (!m_active)
    {
        m_offset =
            Vector3(0, 0, 0);

        m_rotationOffset =
            Vector3(0, 0, 0);

        return;
    }


    //========================================
    // 秒に変換
    //========================================

    float dt =
        static_cast<float>(delta)
        / 1000000.0f;


    m_elapsed += dt;


    //========================================
    // 終了
    //========================================

    if (m_elapsed >= m_duration)
    {
        m_active = false;

        m_offset =
            Vector3(0, 0, 0);

        m_rotationOffset =
            Vector3(0, 0, 0);

        return;
    }


    //========================================
    // 0～1
    //========================================

    float t =
        m_elapsed / m_duration;


    t = std::clamp(
        t,
        0.0f,
        1.0f
    );


    //========================================
    // Falloff
    //========================================

    float falloff = 1.0f;


    switch (m_falloff)
    {
    case Falloff::None:

        falloff = 1.0f;

        break;


    case Falloff::Linear:

        falloff =
            1.0f - t;

        break;


    case Falloff::EaseOut:

        falloff =
            1.0f - (t * t);

        break;
    }


    //========================================
    // Perlin Noiseの時間を進める
    //========================================

    m_noiseTime +=
        dt * m_frequency;


    //========================================
    // Perlin Noise
    //
    // X / Y / Z で別の場所を参照
    //========================================

    /** @details （詳細）OctaveNoiseの3は重ねる層数、0.5は層ごとの振幅減衰、2は周波数倍率。
     * Y・Zへ足す100・200は別のノイズ位置を参照するための位相差で、ワールド位置の移動量ではない。
     */
    float x =
        m_perlinX.OctaveNoise(
            m_noiseTime,
            3,
            0.5f,
            2.0f
        );


    float y =
        m_perlinY.OctaveNoise(
            m_noiseTime + 100.0f,
            3,
            0.5f,
            2.0f
        );


    float z =
        m_perlinZ.OctaveNoise(
            m_noiseTime + 200.0f,
            3,
            0.5f,
            2.0f
        );


    //========================================
    // 揺れ
    //========================================

    Vector3 offset(
        0,
        0,
        0
    );


    switch (m_direction)
    {
    case Direction::X:

        offset.x = x;

        break;


    case Direction::Y:

        offset.y = y;

        break;


    case Direction::Z:

        offset.z = z;

        break;


    case Direction::XY:

        offset.x = x;
        offset.y = y;

        break;


    case Direction::XZ:

        offset.x = x;
        offset.z = z;

        break;


    case Direction::XYZ:

        offset.x = x;
        offset.y = y;
        offset.z = z;

        break;


    case Direction::Rotation:

        m_rotationOffset =
            Vector3(
                x * m_intensity * falloff,
                y * m_intensity * falloff,
                z * m_intensity * falloff
            );

        m_offset =
            Vector3(0, 0, 0);

        return;
    }


    //========================================
    // カメラ位置の揺れ
    //========================================

    m_offset =
        offset *
        (m_intensity * falloff);


    //========================================
    // 回転
    //
    // 普段はかなり小さくする
    //========================================

    m_rotationOffset =
        Vector3(
            x * m_intensity * m_rotationIntensity * falloff,
            y * m_intensity * m_rotationIntensity * falloff,
            z * m_intensity * m_rotationIntensity * falloff
        );
}


//==================================================
// 現在の揺れ量
//==================================================

Vector3 CameraShake::GetOffset() const
{
    return m_offset;
}


//==================================================
// 回転の揺れ量
//==================================================

Vector3 CameraShake::GetRotationOffset() const
{
    return m_rotationOffset;
}


//==================================================
// シェイク中か
//==================================================

bool CameraShake::IsActive() const
{
    return m_active;
}


//==================================================
// 強さ
//==================================================

void CameraShake::SetIntensity(float intensity)
{
    m_intensity = intensity;
}


//==================================================
// 時間
//==================================================

void CameraShake::SetDuration(float duration)
{
    m_duration = duration;
}


//==================================================
// 周波数
//==================================================

void CameraShake::SetFrequency(float frequency)
{
    m_frequency = frequency;
}


//==================================================
// 方向
//==================================================

void CameraShake::SetDirection(Direction direction)
{
    m_direction = direction;
}


//==================================================
// 減衰
//==================================================

void CameraShake::SetFalloff(Falloff falloff)
{
    m_falloff = falloff;
}