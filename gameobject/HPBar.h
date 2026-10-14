#pragma once

#include "gameobject.h"
#include "../system/commontypes.h"
#include "../system/IScene.h"
#include "../system/CIndexBuffer.h"
#include "../system/CVertexBuffer.h"
#include "../system/CMaterial.h"

class HPBar : public gameobject
{
public:

	HPBar(IScene* scene) : gameobject(scene) {}

	void init() override;
	void update(uint64_t delta) override;
	void draw(uint64_t delta) override;
	void dispose() override;

	// HP設定
	void SetHP(const int& hp);
	void SetMaxHP(const int& maxHP);

	// 表示位置設定
	void SetPosition(const Vector3& position);

	// カメラのViewMatrix設定
	void SetViewMatrix(const Matrix4x4& viewMatrix);

	// HPバーのサイズ設定
	void SetSize(const float& width, const float& height);

	// HPゲージの位置調整
	void SetOffset(const float& yoffset, const float& xoffset);

	// テクスチャ設定
	void SetTexture(
		const std::string& backTexturePath,
		const std::string& hpTexturePath
	);

private:

	// HP情報
	int m_hp = 100;
	int m_maxHP = 100;

	// ワールド座標
	Vector3 m_position{};

	// カメラのViewMatrix
	Matrix4x4 m_viewMatrix = Matrix4x4::Identity;

	// サイズ
	float m_width = 90.0f;
	float m_height = 20.0f;

	// Hpゲージの位置微調整オフセット
	// 縦方向への移動量
	float m_hpYOffset = 3.3f;
	// 横方向への移動量
	float m_hpXOffset = -0.25f;

	// テクスチャのパス
	// HPバー背景
	std::string m_backTexturePath = "assets/texture/HPBar_Back.png";
	// HPゲージ
	std::string m_hpTexturePath = "assets/texture/HPBar_HP.png";

	// -----------------------------
	// 描画用
	// -----------------------------

	CIndexBuffer m_IndexBuffer;
	CVertexBuffer<VERTEX_3D> m_VertexBuffer;

	CMaterial m_Material;
};