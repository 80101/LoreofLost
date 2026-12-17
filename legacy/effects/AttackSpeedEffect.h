/** @file
 * @brief （概要）旧攻撃速度効果の表示。現行の成功特典とは別の既存処理として保持する。
 */
#pragma once

#include <cstdint>
#include <array>
#include <cassert>

#include "../../system/core/CommonTypes.h"
#include "../../system/rendering/CIndexBuffer.h"
#include "../../system/rendering/CVertexBuffer.h"
#include "../../system/rendering/CShader.h"
#include "../../system/rendering/CMaterial.h"
#include "../../system/rendering/CTexture.h"

class AttackSpeedEffect
{
public:

    void init();
    void update(float delta);
    void draw(Vector3 playerPos, int stack);
    void dispose();

private:

    struct OrbitLight
    {
        float angle;  // 公転角度
        float radius; // プレイヤーからの距離
        float speed;  // 公転速度（正負で方向を変える）
        float size;   // 光の大きさ
    };

    static constexpr int LIGHT_COUNT = 6;

    std::array<OrbitLight, LIGHT_COUNT> m_lights;

    CIndexBuffer m_IndexBuffer;
    CVertexBuffer<VERTEX_3D> m_VertexBuffer;

    CShader m_Shader;
    CMaterial m_Material;
    CTexture m_Texture;

    // 自転角度
    float m_outerAngle = 0.0f;
    float m_innerAngle = 0.0f;

    // 公転角度
    float m_outerOrbitAngle = 0.0f;
    float m_innerOrbitAngle = 0.0f;

    // 公転半径
    float m_outerOrbitRadius = 15.0f;
    float m_innerOrbitRadius = 15.0f;

    // 拡縮
    float m_outerScale = 1.0f;
    float m_innerScale = 1.0f;
};