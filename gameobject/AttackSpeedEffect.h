#pragma once

#include <cstdint>
#include <array>
#include <cassert>

#include "../system/commontypes.h"
#include "../system/CIndexBuffer.h"
#include "../system/CVertexBuffer.h"
#include "../system/CShader.h"
#include "../system/CMaterial.h"
#include "../system/CTexture.h"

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
        float angle;  // Œö“]Šp“x
        float radius; // ƒvƒŒƒCƒ„[‚©‚ç‚Ì‹——£
        float speed;  // Œö“]‘¬“xi³•‰‚Å•ûŒü‚ğ•Ï‚¦‚éj
        float size;   // Œõ‚Ì‘å‚«‚³
    };

    static constexpr int LIGHT_COUNT = 6;

    std::array<OrbitLight, LIGHT_COUNT> m_lights;

    CIndexBuffer m_IndexBuffer;
    CVertexBuffer<VERTEX_3D> m_VertexBuffer;

    CShader m_Shader;
    CMaterial m_Material;
    CTexture m_Texture;

    // ©“]Šp“x
    float m_outerAngle = 0.0f;
    float m_innerAngle = 0.0f;

    // Œö“]Šp“x
    float m_outerOrbitAngle = 0.0f;
    float m_innerOrbitAngle = 0.0f;

    // Œö“]”¼Œa
    float m_outerOrbitRadius = 15.0f;
    float m_innerOrbitRadius = 15.0f;

    // Šgk
    float m_outerScale = 1.0f;
    float m_innerScale = 1.0f;
};