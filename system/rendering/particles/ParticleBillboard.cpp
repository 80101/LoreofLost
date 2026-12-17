/** @file
 * @brief （概要）粒子画像の矩形をカメラへ向けて描画する。粒子の発生・寿命判定は管理側が担当する。
 */
#include "ParticleBillboard.h"

#include "../Camera.h"
#include "../Renderer.h"
#include "../../math/Utility.h"

#include <cassert>


void ParticleBillboard::Init(const std::string& textureFile)
{
    // ============================================================
    // 頂点
    // ============================================================

    std::vector<VERTEX_3D> vertices;
    vertices.resize(4);

    // XY平面のQuad
    const float width = 2.0f;
    const float height = 2.0f;

    vertices[0].Position =
        Vector3(-width * 0.5f, height * 0.5f, 0.0f);

    vertices[1].Position =
        Vector3(width * 0.5f, height * 0.5f, 0.0f);

    vertices[2].Position =
        Vector3(-width * 0.5f, -height * 0.5f, 0.0f);

    vertices[3].Position =
        Vector3(width * 0.5f, -height * 0.5f, 0.0f);


    // ============================================================
    // 法線・色・ボーン
    // ============================================================

    for (auto& vertex : vertices)
    {
        vertex.Normal =
            Vector3(0.0f, 0.0f, -1.0f);

        vertex.Diffuse =
            Color(1.0f, 1.0f, 1.0f, 1.0f);

        // BoneIndex
        vertex.BoneIndex[0] = 0;
        vertex.BoneIndex[1] = 0;
        vertex.BoneIndex[2] = 0;
        vertex.BoneIndex[3] = 0;

        // BoneWeight
        vertex.BoneWeight[0] = 0.0f;
        vertex.BoneWeight[1] = 0.0f;
        vertex.BoneWeight[2] = 0.0f;
        vertex.BoneWeight[3] = 0.0f;
    }


    // ============================================================
    // UV
    // ============================================================

    vertices[0].TexCoord =
        Vector2(0.0f, 0.0f);

    vertices[1].TexCoord =
        Vector2(1.0f, 0.0f);

    vertices[2].TexCoord =
        Vector2(0.0f, 1.0f);

    vertices[3].TexCoord =
        Vector2(1.0f, 1.0f);


    // ============================================================
    // VertexBuffer
    // ============================================================

    m_VertexBuffer.Create(vertices);


    // ============================================================
    // IndexBuffer
    // ============================================================

    std::vector<unsigned int> indices;

    indices.resize(4);

    indices[0] = 0;
    indices[1] = 1;
    indices[2] = 2;
    indices[3] = 3;

    m_IndexBuffer.Create(indices);


    // ============================================================
    // Shader
    // ============================================================

    m_shader.Create(
        "shader/unlitTextureVS.hlsl",
        "shader/unlitTexturePS.hlsl"
    );


    // ============================================================
    // Material
    // ============================================================

    MATERIAL mtrl{};

    mtrl.Ambient =
        Color(0, 0, 0, 0);

    mtrl.Diffuse =
        Color(1, 1, 1, 1);

    mtrl.Emission =
        Color(0, 0, 0, 0);

    mtrl.Specular =
        Color(0, 0, 0, 0);

    mtrl.Shiness = 0.0f;

    mtrl.TextureEnable = TRUE;

    m_material.Create(mtrl);


    // ============================================================
    // Texture
    // ============================================================

    bool result = m_texture.Load(textureFile);

    assert(result == true);
}


void ParticleBillboard::Draw(
    const Vector3& position,
    const Vector3& scale,
    const float& alpha,
    const Camera& camera
)
{
    // ============================================================
    // Billboard行列
    // ============================================================

    Matrix4x4 billboard =
        utility::CaliculateBillBoardMtx(
            camera.GetViewMatrix()
        );


    // ============================================================
    // サイズ
    // ============================================================

    billboard._11 *= scale.x;
    billboard._12 *= scale.x;
    billboard._13 *= scale.x;

    billboard._21 *= scale.y;
    billboard._22 *= scale.y;
    billboard._23 *= scale.y;

    billboard._31 *= scale.z;
    billboard._32 *= scale.z;
    billboard._33 *= scale.z;


    // ============================================================
    // ワールド座標
    // ============================================================

    billboard._41 = position.x;
    billboard._42 = position.y;
    billboard._43 = position.z;


    // ============================================================
    // World行列
    // ============================================================

    Renderer::SetWorldMatrix(&billboard);


    // ============================================================
    // 描画設定
    // ============================================================

    // パーティクル描画開始
    Renderer::SetBlendState(BS_ADDITIVE);

    // 深度テスト無効
    Renderer::SetDepthEnable(false);

    // 裏面も描画可能
    Renderer::DisableCulling(false);


    Renderer::GetDeviceContext()->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
    );


    // ============================================================
    // GPUへセット
    // ============================================================

    m_shader.SetGPU();

    m_VertexBuffer.SetGPU();

    m_IndexBuffer.SetGPU();

    m_material.SetDiffuse(
        DirectX::XMFLOAT4(
            1.0f,
            0.5f,
            0.1f,
            alpha
        )
    );

    m_material.Update();

    m_texture.SetGPU();


    // ============================================================
    // 描画
    // ============================================================

    Renderer::GetDeviceContext()->DrawIndexed(
        4,
        0,
        0
    );


    // ============================================================
    // 描画状態を戻す
    // ============================================================

    Renderer::SetBlendState(BS_ALPHABLEND);

    Renderer::SetDepthEnable(true);

    Renderer::DisableCulling(true);
}


void ParticleBillboard::Uninit()
{
}