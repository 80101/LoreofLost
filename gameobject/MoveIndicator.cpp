#include <cstdint>
#include <vector>
#include <cassert>

#include "MoveIndicator.h"
#include "../system/commontypes.h"
#include "../system/meshmanager.h"

void MoveIndicator::init()
{
    m_srt.pos = Vector3(0, 0, 0);
    m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);
    m_srt.rot = Vector3(0, 0, 0);

    m_active = false;
    m_lifeTime = 0.0f;

    // =========================================
    // 頂点データ
    // =========================================

    std::vector<VERTEX_3D> vertices;

    vertices.resize(4);

    float size = m_size;

    vertices[0].Position = Vector3(-size, 0.02f, size);
    vertices[1].Position = Vector3(size, 0.02f, size);
    vertices[2].Position = Vector3(-size, 0.02f, -size);
    vertices[3].Position = Vector3(size, 0.02f, -size);

    vertices[0].Diffuse = Color(1, 1, 1, 1);
    vertices[1].Diffuse = Color(1, 1, 1, 1);
    vertices[2].Diffuse = Color(1, 1, 1, 1);
    vertices[3].Diffuse = Color(1, 1, 1, 1);

    vertices[0].TexCoord = Vector2(0, 0);
    vertices[1].TexCoord = Vector2(1, 0);
    vertices[2].TexCoord = Vector2(0, 1);
    vertices[3].TexCoord = Vector2(1, 1);

    m_VertexBuffer.Create(vertices);

    // =========================================
    // インデックス
    // =========================================

    std::vector<unsigned int> indices;

    indices.resize(4);

    indices[0] = 0;
    indices[1] = 1;
    indices[2] = 2;
    indices[3] = 3;

    m_IndexBuffer.Create(indices);

    // =========================================
    // シェーダー
    // =========================================

    const std::string shaderID = "MoveIndicatorShader";

    if (!ShaderManager::Contains(shaderID))
    {
        auto shader = std::make_unique<CShader>();

        shader->Create(
            "shader/unlitTextureVS.hlsl",
            "shader/unlitTexturePS.hlsl"
        );

        bool result = ShaderManager::Register(
            shaderID,
            std::move(shader)
        );

        assert(result);
    }

    // =========================================
    // マテリアル
    // =========================================

    MATERIAL mtrl;

    mtrl.Ambient = Color(0, 0, 0, 0);
    mtrl.Diffuse = Color(1, 1, 1, 1);
    mtrl.Emission = Color(0, 0, 0, 0);
    mtrl.Specular = Color(0, 0, 0, 0);
    mtrl.Shiness = 0;
    mtrl.TextureEnable = TRUE;

    m_Material.Create(mtrl);

    // =========================================
    // 通常クリック用テクスチャ
    // =========================================

    const std::string normalTexturePath =
        "assets/texture/MoveIndicator.png";

    if (!TextureManager::Contains(normalTexturePath))
    {
        auto texture = std::make_unique<CTexture>();

        bool sts = texture->Load(normalTexturePath);

        assert(sts == true);

        bool result = TextureManager::Register(
            normalTexturePath,
            std::move(texture)
        );

        assert(result);
    }

    m_normalTexture = TextureManager::Get<CTexture>(normalTexturePath);


    // =========================================
    // アタックムーブ用テクスチャ
    // =========================================

    const std::string attackMoveTexturePath =
        "assets/texture/AttackMoveIndicator.png";

    if (!TextureManager::Contains(attackMoveTexturePath))
    {
        auto texture = std::make_unique<CTexture>();

        bool sts = texture->Load(attackMoveTexturePath);

        assert(sts == true);

        bool result = TextureManager::Register(
            attackMoveTexturePath,
            std::move(texture)
        );

        assert(result);
    }

    m_attackMoveTexture = TextureManager::Get<CTexture>(attackMoveTexturePath);


    // 最初は通常クリック用
    m_currentTexture = m_normalTexture;
}

void MoveIndicator::update(uint64_t dt)
{
    if (!m_active)
    {
        return;
    }

    float delta = dt / 1000000.0f;

    m_lifeTime -= delta;

    if (m_lifeTime <= 0.0f)
    {
        m_lifeTime = 0.0f;
        m_active = false;

        m_srt.scale = Vector3(0, 0, 0);

        return;
    }

    // 残り時間に応じて縮小
    float rate = m_lifeTime / m_maxLifeTime;

    m_srt.scale = Vector3(
        rate,
        rate,
        rate
    );
}

void MoveIndicator::draw(uint64_t dt)
{
    if (!m_active)
    {
        return;
    }

    Matrix4x4 mtx = m_srt.GetMatrix();

    Renderer::SetWorldMatrix(&mtx);

    // 深度テスト無効
    Renderer::SetDepthEnable(false);

    Renderer::GetDeviceContext()->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
    );

    ShaderManager::Get<CShader>(
        "MoveIndicatorShader"
    )->SetGPU();

    m_VertexBuffer.SetGPU();
    m_IndexBuffer.SetGPU();

    m_Material.SetGPU();

    // 現在選択されているテクスチャを使用
    if (m_currentTexture != nullptr)
    {
        m_currentTexture->SetGPU();
    }

    Renderer::GetDeviceContext()->DrawIndexed(
        4,
        0,
        0
    );

    // 深度テスト有効
    Renderer::SetDepthEnable(true);
}

void MoveIndicator::Show(const Vector3& pos, bool attackMove)
{
    // クリック地点
    m_srt.pos = pos;

    // 地面に埋まらないように少し上
    m_srt.pos.y += 0.03f;

    // 最初は最大サイズ
    m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);

    // 表示時間リセット
    m_lifeTime = m_maxLifeTime;

    // =========================================
    // テクスチャ切り替え
    // =========================================

    if (attackMove)
    {
        m_currentTexture = m_attackMoveTexture;
    }
    else
    {
        m_currentTexture = m_normalTexture;
    }

    // 表示開始
    m_active = true;
}

bool MoveIndicator::IsActive() const
{
    return m_active;
}

void MoveIndicator::dispose()
{
}