#include "HPBar.h"

#include "../system/commontypes.h"
#include "../system/renderer.h"
#include "../system/utility.h"
#include "../system/meshmanager.h"

#include <algorithm>
#include <cassert>


void HPBar::init()
{
	// 初期位置
	m_position = Vector3(0.0f, 0.0f, 0.0f);

	// HP初期値
	m_hp = 100;
	m_maxHP = 100;


	// -----------------------------
	// 頂点データ
	// -----------------------------

	std::vector<VERTEX_3D> vertices;

	vertices.resize(4);


	vertices[0].Position =
		Vector3(-m_width * 0.5f, m_height * 0.5f, 0.0f);

	vertices[1].Position =
		Vector3(m_width * 0.5f, m_height * 0.5f, 0.0f);

	vertices[2].Position =
		Vector3(-m_width * 0.5f, -m_height * 0.5f, 0.0f);

	vertices[3].Position =
		Vector3(m_width * 0.5f, -m_height * 0.5f, 0.0f);


	// 色
	vertices[0].Diffuse = Color(1, 1, 1, 1);
	vertices[1].Diffuse = Color(1, 1, 1, 1);
	vertices[2].Diffuse = Color(1, 1, 1, 1);
	vertices[3].Diffuse = Color(1, 1, 1, 1);


	// テクスチャ座標
	vertices[0].TexCoord = Vector2(0, 0);
	vertices[1].TexCoord = Vector2(1, 0);
	vertices[2].TexCoord = Vector2(0, 1);
	vertices[3].TexCoord = Vector2(1, 1);


	// 頂点バッファ生成
	m_VertexBuffer.Create(vertices);


	// -----------------------------
	// インデックス
	// -----------------------------

	std::vector<unsigned int> indices;

	indices.resize(4);

	indices[0] = 0;
	indices[1] = 1;
	indices[2] = 2;
	indices[3] = 3;

	m_IndexBuffer.Create(indices);


	// -----------------------------
	// シェーダー
	// -----------------------------

	const std::string shaderID = "HPBarShader";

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

	// -----------------------------
	// マテリアル
	// -----------------------------

	MATERIAL mtrl{};

	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(1, 1, 1, 1);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = TRUE;

	m_Material.Create(mtrl);


	// -----------------------------
	// テクスチャ
	// -----------------------------

	// 背景
	if (!TextureManager::Contains(m_backTexturePath))
	{
		auto texture = std::make_unique<CTexture>();

		bool sts = texture->Load(m_backTexturePath);

		assert(sts == true);

		TextureManager::Register<CTexture>(
			m_backTexturePath,
			std::move(texture)
		);
	}


	// HPゲージ
	if (!TextureManager::Contains(m_hpTexturePath))
	{
		auto texture = std::make_unique<CTexture>();

		bool sts = texture->Load(m_hpTexturePath);

		assert(sts == true);

		TextureManager::Register<CTexture>(
			m_hpTexturePath,
			std::move(texture)
		);
	}
}


void HPBar::update(uint64_t delta)
{
	// 現時点では特に処理なし
}


void HPBar::draw(uint64_t delta)
{
	// HPが0以下なら描画しない
	if (m_hp <= 0)
	{
		return;
	}

	// 最大HPが0以下の場合も描画しない
	if (m_maxHP <= 0)
	{
		return;
	}


	// -----------------------------
	// HP割合
	// -----------------------------

	float ratio = static_cast<float>(m_hp) / static_cast<float>(m_maxHP);

	// 0～1に制限
	ratio = std::clamp(ratio, 0.0f, 1.0f);


	// -----------------------------
	// ビルボード行列
	// -----------------------------

	Matrix4x4 billboard =
		utility::CaliculateBillBoardMtx(m_viewMatrix);


	// ============================================================
	// 背景
	// ============================================================

	Matrix4x4 backWorld = billboard;

	backWorld._41 = m_position.x;
	backWorld._42 = m_position.y;
	backWorld._43 = m_position.z;

	Renderer::SetWorldMatrix(&backWorld);

	// 半透明
	Renderer::SetBlendState(BS_ALPHABLEND);

	// 深度テスト有効
	Renderer::SetDepthEnable(true);

	// GPUへセット
	Renderer::GetDeviceContext()->IASetPrimitiveTopology(
		D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
	);

	ShaderManager::Get<CShader>("HPBarShader")->SetGPU();

	m_VertexBuffer.SetGPU();
	m_IndexBuffer.SetGPU();

	m_Material.SetGPU();
	TextureManager::Get<CTexture>(m_backTexturePath)->SetGPU();

	// 背景描画
	Renderer::GetDeviceContext()->DrawIndexed(
		4,
		0,
		0
	);


	// ============================================================
	// HPゲージ
	// ============================================================

	Matrix4x4 hpWorld = billboard;

	// 横・縦を別々に調整
	const float hpScaleX = 0.9f;
	const float hpScaleY = 0.38f;

	// -----------------------------
	// HPゲージのサイズ
	// -----------------------------

	// 横方向
	hpWorld._11 *= ratio * hpScaleX;
	hpWorld._12 *= ratio * hpScaleX;
	hpWorld._13 *= ratio * hpScaleX;

	// 縦方向
	hpWorld._21 *= hpScaleY;
	hpWorld._22 *= hpScaleY;
	hpWorld._23 *= hpScaleY;


	// -----------------------------
	// 左端を固定
	// -----------------------------

	const float hpWidth = m_width * hpScaleX;

	// 背景の左端から少し内側
	const float margin =
		m_width * (1.0f - hpScaleX) * 0.5f;

	// HPゲージの中心位置
	float offset =
		m_width * 0.5f
		- margin
		- (hpWidth * ratio * 0.5f);


	hpWorld._41 =
		m_position.x - billboard._11 * offset + m_hpXOffset;

	hpWorld._42 =
		m_position.y - billboard._12 * offset + m_hpYOffset;

	hpWorld._43 =
		m_position.z - billboard._13 * offset;


	Renderer::SetWorldMatrix(&hpWorld);

	TextureManager::Get<CTexture>(m_hpTexturePath)->SetGPU();

	Renderer::GetDeviceContext()->DrawIndexed(
		4,
		0,
		0
	);
}


void HPBar::dispose()
{
}


//------------------------------------------------------------
// HP設定
//------------------------------------------------------------

void HPBar::SetHP(const int& hp)
{
	m_hp = hp;

	if (m_hp < 0)
	{
		m_hp = 0;
	}

	if (m_hp > m_maxHP)
	{
		m_hp = m_maxHP;
	}
}


//------------------------------------------------------------
// 最大HP設定
//------------------------------------------------------------

void HPBar::SetMaxHP(const int& maxHP)
{
	m_maxHP = maxHP;

	if (m_maxHP < 1)
	{
		m_maxHP = 1;
	}

	// 最大HP変更によって
	// 現在HPが超えないようにする
	if (m_hp > m_maxHP)
	{
		m_hp = m_maxHP;
	}
}


//------------------------------------------------------------
// 表示位置
//------------------------------------------------------------

void HPBar::SetPosition(const Vector3& position)
{
	m_position = position;
}


//------------------------------------------------------------
// ViewMatrix
//------------------------------------------------------------

void HPBar::SetViewMatrix(const Matrix4x4& viewMatrix)
{
	m_viewMatrix = viewMatrix;
}

void HPBar::SetSize(const float& width, const float& height)
{
	m_width = width;
	m_height = height;
}

void HPBar::SetOffset(const float& yoffset, const float& xoffset)
{
	m_hpYOffset = yoffset;
	m_hpXOffset = xoffset;
}

void HPBar::SetTexture(const std::string& backTexturePath, const std::string& hpTexturePath)
{
	m_backTexturePath = backTexturePath;
	m_hpTexturePath = hpTexturePath;
}
