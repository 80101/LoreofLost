/** @file
 * @brief （概要）射程の輪郭・塗り・強調を描くワールド表示。
 */
#pragma once

#include	<cstdint>
#include	"../../gameplay/objects/GameObject.h"
#include	"../../system/core/CommonTypes.h"	
#include	"../../system/scene/IScene.h"
#include	"../../system/rendering/CIndexBuffer.h"
#include	"../../system/rendering/CVertexBuffer.h"
#include	"../../system/rendering/CMaterial.h"

class Rangeindicator : public gameobject {
public:
	// 所属シーンは参照のみ保持する。シーンの所有権は取得しない。
	Rangeindicator(IScene* scene) :gameobject(scene) {}

	void update(uint64_t delta) override;
	void draw(uint64_t delta) override;
	void init() override;
	void dispose() override;

	void SetRadius(const float& radius);

private:
	// 描画の為の情報（メッシュに関わる情報）
	CIndexBuffer				m_IndexBuffer;				// インデックスバッファ
	CVertexBuffer<VERTEX_3D>	m_VertexBuffer;				// 頂点バッファ
	// 描画の為の情報（見た目に関わる部分）
	CMaterial					m_Material;					// マテリアル

	float m_radius = 1.0f;
};