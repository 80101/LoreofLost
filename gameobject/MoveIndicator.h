#pragma once

#include <cstdint>
#include "gameobject.h"
#include "../system/commontypes.h"
#include "../system/IScene.h"
#include "../system/CIndexBuffer.h"
#include "../system/CVertexBuffer.h"
#include "../system/CMaterial.h"
#include "../system/CTexture.h"

class MoveIndicator : public gameobject
{
public:
    MoveIndicator(IScene* scene) : gameobject(scene) {}

    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void init() override;
    void dispose() override;

    // 通常クリック / アタックムーブを指定して表示
    // attackMove = false → 通常クリック
    // attackMove = true  → アタックムーブ
    void Show(const Vector3& pos, bool attackMove);

    void Reset() { m_active = false; m_lifeTime = 0.0f; m_currentTexture = nullptr; }

    bool IsActive() const;

private:
    CIndexBuffer                m_IndexBuffer;
    CVertexBuffer<VERTEX_3D>    m_VertexBuffer;
    CMaterial                   m_Material;

    // 2種類のテクスチャ
    CTexture* m_normalTexture = nullptr;
    CTexture* m_attackMoveTexture = nullptr;

    // 現在表示するテクスチャ
    CTexture* m_currentTexture = nullptr;

    // 表示時間
    float m_lifeTime = 0.0f;

    // 最大表示時間
    float m_maxLifeTime = 0.5f;

    // 円の大きさ
    float m_size = 20.0f;

    // 表示中か
    bool m_active = false;
};