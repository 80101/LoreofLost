#include "HPBar.h"

#include "../system/commontypes.h"
#include "../system/renderer.h"
#include "../system/utility.h"
#include "../system/meshmanager.h"

#include <algorithm>
#include <cassert>
#include <cmath>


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
	m_visual.Advance(static_cast<float>(delta) / 1000000.0f);
	if (m_maxHP <= 0 || !IsVisualActive()) return;

	const Matrix4x4 billboard = utility::CaliculateBillBoardMtx(m_viewMatrix);
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetDepthEnable(true);
	Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	ShaderManager::Get<CShader>("HPBarShader")->SetGPU();
	m_VertexBuffer.SetGPU();
	m_IndexBuffer.SetGPU();
	m_Material.SetDiffuse(DirectX::XMFLOAT4(1, 1, 1, 1));
	m_Material.Update();

	if (m_hp > 0)
	{
		Matrix4x4 backWorld = billboard;
		backWorld._41 = m_position.x;
		backWorld._42 = m_position.y;
		backWorld._43 = m_position.z;
		Renderer::SetWorldMatrix(&backWorld);
		TextureManager::Get<CTexture>(m_backTexturePath)->SetGPU();
		Renderer::GetDeviceContext()->DrawIndexed(4, 0, 0);
	}

	TextureManager::Get<CTexture>(m_hpTexturePath)->SetGPU();
	/** @brief （概要）頭上ゲージの一部分を、左端を固定した位置へ描く。
	 *  @param left （引数）左端のHP割合。
	 *  @param right （引数）右端のHP割合。
	 *  @param shiftX （引数）破片を横へ動かす距離。
	 *  @param shiftY （引数）破片を縦へ動かす距離。
	 *  @param heightScale （引数）破片の縦幅の倍率。
	 *  @param tint （引数）黄色や破片の色と透明度。
	 *  @param solid （引数）テクスチャを使わず指定色で描くかどうか。
	 */
	const auto drawPiece = [&](float left, float right, float shiftX, float shiftY,
		float heightScale, const DirectX::XMFLOAT4& tint, bool solid)
	{
		if (right <= left) return;
		Matrix4x4 world = billboard;
		const float width = m_width * 0.9f;
		const float center = width * ((left + right) * 0.5f - 0.5f) + shiftX;
		const float portion = right - left;
		world._11 *= portion * 0.9f;
		world._12 *= portion * 0.9f;
		world._13 *= portion * 0.9f;
		world._21 *= 0.38f * heightScale;
		world._22 *= 0.38f * heightScale;
		world._23 *= 0.38f * heightScale;
		world._41 = m_position.x + billboard._11 * center + m_hpXOffset + billboard._21 * shiftY;
		world._42 = m_position.y + billboard._12 * center + m_hpYOffset + billboard._22 * shiftY;
		world._43 = m_position.z + billboard._13 * center + billboard._23 * shiftY;
		if (solid)
		{
			MATERIAL colorMaterial{};
			colorMaterial.Diffuse = tint;
			colorMaterial.TextureEnable = FALSE;
			m_Material.SetMaterial(colorMaterial);
		}
		else
		{
			m_Material.SetDiffuse(tint);
			m_Material.Update();
		}
		Renderer::SetWorldMatrix(&world);
		Renderer::GetDeviceContext()->DrawIndexed(4, 0, 0);
	};

	if (m_visual.IsShattering())
	{
		// HP0の瞬間に見えていた長さを分割し、外へ散らして消す。
		const float t = m_visual.ShatterProgress();
		const float alpha = (1.0f - t) * (1.0f - t);
		const float length = m_visual.ShatterRatio();
		for (int i = 0; i < 10; ++i)
		{
			const float angle = i * 2.39996f;
			const float x = std::cos(angle) * 24.0f * t;
			const float y = std::sin(angle) * 15.0f * t + 18.0f * t * t;
			drawPiece(length * i / 10.0f, length * (i + 1) / 10.0f,
				x, y, 1.0f - 0.6f * t,
				m_redDamageTrail ? DirectX::XMFLOAT4(0.96f, 0.20f, 0.24f, alpha)
				: DirectX::XMFLOAT4(1.0f, 0.76f, 0.34f, alpha), true);
		}
	}
	else
	{
		// 被弾後の残量を先に描く。自分は赤、敵は黄色にする。
		drawPiece(m_visual.CurrentRatio(), m_visual.TrailingRatio(),
			0.0f, 0.0f, 1.0f,
			m_redDamageTrail ? DirectX::XMFLOAT4(0.96f, 0.20f, 0.24f, 1.0f)
			: DirectX::XMFLOAT4(1.0f, 0.79f, 0.25f, 1.0f), true);
		drawPiece(0.0f, m_visual.CurrentRatio(),
			0.0f, 0.0f, 1.0f, DirectX::XMFLOAT4(1, 1, 1, 1), false);
	}
	/** @brief （概要）HP1点ごとに黒い区切り線をゲージの上から重ねる。
	 *  @details （詳細）最大HPが大きい場合は線が密集するので20点まで表示する。
	 */
	if (m_hp > 0 && m_maxHP <= 20)
	{
		const float halfWidth = 0.8f / (m_width * 0.9f);
		for (int i = 1; i < m_maxHP; ++i)
		{
			const float boundary = static_cast<float>(i) / m_maxHP;
			drawPiece(boundary - halfWidth, boundary + halfWidth,
				0.0f, 0.0f, 1.14f, DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.95f), true);
		}
	}
	m_Material.SetDiffuse(DirectX::XMFLOAT4(1, 1, 1, 1));
	m_Material.Update();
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
	m_visual.SetHealth(m_hp, m_maxHP);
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
	m_visual.SetHealth(m_hp, m_maxHP);
}


//------------------------------------------------------------
// 表示位置
//------------------------------------------------------------


/** @brief （概要）再戦時に前の試合の黄色や破片を消す。 */
void HPBar::ResetVisual()
{
	m_visual.Reset(m_hp, m_maxHP);
}

/** @brief （概要）プレイヤー側のHP減少部分を赤く表示する。 */
void HPBar::SetDamageTrailRed(bool red)
{
	m_redDamageTrail = red;
}
/** @brief （概要）HPが残っているか、死亡時の破片がまだ動いているかを返す。 */
bool HPBar::IsVisualActive() const
{
	return m_hp > 0 || m_visual.IsShattering();
}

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
