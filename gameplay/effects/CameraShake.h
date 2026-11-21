/** @file
 * @brief （概要）ノイズと減衰による位置・回転の揺れ。基準カメラの移動とは別に適用する。
 */
#pragma once

#include <cstdint>
#include <vector>
#include <numeric>
#include <random>
#include <algorithm>
#include <cmath>

#include "../../system/core/CommonTypes.h"


class CameraShake
{
public:

    //==================================================
    // 1D Perlin Noise
    //==================================================
    class Perlin1D
    {
    public:

        Perlin1D(unsigned int seed = 1234)
        {
            m_p.resize(256);

            std::iota(
                m_p.begin(),
                m_p.end(),
                0
            );

            std::mt19937 engine(seed);

            std::shuffle(
                m_p.begin(),
                m_p.end(),
                engine
            );

            // 256 → 512
            // インデックスを循環させるため
            m_p.insert(
                m_p.end(),
                m_p.begin(),
                m_p.end()
            );
        }

        float Noise(float x) const
        {
            int X = static_cast<int>(std::floor(x)) & 255;

            float localX = x - std::floor(x);

            float u = Fade(localX);

            float a =
                Grad(
                    m_p[X],
                    localX
                );

            float b =
                Grad(
                    m_p[X + 1],
                    localX - 1.0f
                );

            return Lerp(u, a, b);
        }

        float OctaveNoise(
            float x,
            int octaves,
            float persistence,
            float lacunarity) const
        {
            float total = 0.0f;

            float frequency = 1.0f;
            float amplitude = 1.0f;

            float maxValue = 0.0f;

            for (int i = 0; i < octaves; i++)
            {
                total +=
                    Noise(x * frequency)
                    * amplitude;

                maxValue += amplitude;

                amplitude *= persistence;
                frequency *= lacunarity;
            }

            if (maxValue <= 0.0f)
            {
                return 0.0f;
            }

            return total / maxValue;
        }

    private:

        float Fade(float t) const
        {
            return
                t * t * t *
                (t * (t * 6.0f - 15.0f) + 10.0f);
        }

        float Lerp(
            float t,
            float a,
            float b) const
        {
            return a + t * (b - a);
        }

        float Grad(
            int hash,
            float x) const
        {
            return (hash & 1)
                ? x
                : -x;
        }

    private:

        std::vector<int> m_p;
    };


public:

    enum class Direction
    {
        X,
        Y,
        Z,
        XY,
        XZ,
        XYZ,
        Rotation
    };


    enum class Falloff
    {
        None,
        Linear,
        EaseOut
    };


public:

    //==================================================
    // シェイク開始
    //==================================================

    void Start(
        float intensity,
        float duration,
        Direction direction,
        float frequency,
        Falloff falloff,
        float rotationIntensity);


    //==================================================
    // 毎フレーム更新
    //==================================================

    void Update(uint64_t delta);


    //==================================================
    // 現在の揺れ量
    //==================================================

    Vector3 GetOffset() const;


    //==================================================
    // 回転の揺れ量
    //==================================================

    Vector3 GetRotationOffset() const;


    //==================================================
    // シェイク中か
    //==================================================

    void Reset()
    {
        m_active = false;
        m_elapsed = 0.0f;
        m_noiseTime = 0.0f;
        m_offset = Vector3::Zero;
        m_rotationOffset = Vector3::Zero;
    }
    bool IsActive() const;


    //==================================================
    // 各種設定
    //==================================================

    void SetIntensity(float intensity);

    void SetDuration(float duration);

    void SetFrequency(float frequency);

    void SetDirection(Direction direction);

    void SetFalloff(Falloff falloff);


private:

    float m_intensity = 0.3f;

    float m_duration = 0.1f;

    float m_elapsed = 0.0f;

    float m_frequency = 25.0f;

    float m_rotationIntensity = 0.008f;

    Direction m_direction =
        Direction::XZ;


    Falloff m_falloff =
        Falloff::EaseOut;


    Vector3 m_offset =
        Vector3(0, 0, 0);


    Vector3 m_rotationOffset =
        Vector3(0, 0, 0);


    //==================================================
    // Perlin Noise
    //==================================================

    Perlin1D m_perlinX;

    Perlin1D m_perlinY;

    Perlin1D m_perlinZ;


    float m_noiseTime = 0.0f;


    bool m_active = false;
};