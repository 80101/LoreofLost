#pragma once

#include "../system/commontypes.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/CMaterial.h"
#include "../system/CVertexBuffer.h"
#include "../system/CIndexBuffer.h"

class Camera;

class ParticleBillboard
{
private:

    CShader m_shader;
    CTexture m_texture;
    CMaterial m_material;

    CVertexBuffer<VERTEX_3D> m_VertexBuffer;
    CIndexBuffer m_IndexBuffer;

public:

    void Init(const std::string& textureFile);

    void Draw(
        const Vector3& position,
        const Vector3& scale,
        const float& alpha,
        const Camera& camera
    );

    void Uninit();
};