/** @file
 * @brief （概要）粒子画像の矩形をカメラへ向けて描画する。粒子の発生・寿命判定は管理側が担当する。
 */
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