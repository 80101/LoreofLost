#pragma once

#include "../../core/CommonTypes.h"
#include "../CShader.h"
#include "../CTexture.h"
#include "../CMaterial.h"
#include "../CVertexBuffer.h"
#include "../CIndexBuffer.h"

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