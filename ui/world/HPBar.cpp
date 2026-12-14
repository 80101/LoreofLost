/** @file
 * @brief （概要）カメラに向けたHP外枠・ゲージ・遅延減少と破砕の表示。
 */
#include "HPBar.h"

#include "../../system/core/CommonTypes.h"
#include "../../system/rendering/Renderer.h"
#include "../../system/math/Utility.h"
#include "../../system/resources/MeshManager.h"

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

	/** @details （詳細）4頂点は一枚の矩形を三角形ストリップで描く数。
	 * 位置の0.5は幅・高さを中心からの半寸法へ変換し、UVの0・1は画像の両端を表す。
	 * HP100は初期化用で、試合では実HPを別途反映する。
	 */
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
	m_vertexReady = true;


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
	/** @brief （概要）演出時間は更新時に一度だけ進め、描画回数に依存させない。 */
	m_visual.Advance(static_cast<float>(delta) / 1000000.0f);
}


void HPBar::draw(uint64_t delta)
{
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
		const float width = m_width * m_gaugeWidthRatio;
		const float center = width * ((left + right) * 0.5f - 0.5f) + shiftX;
		const float portion = right - left;
		world._11 *= portion * m_gaugeWidthRatio;
		world._12 *= portion * m_gaugeWidthRatio;
		world._13 *= portion * m_gaugeWidthRatio;
		world._21 *= m_gaugeHeightRatio * heightScale;
		world._22 *= m_gaugeHeightRatio * heightScale;
		world._23 *= m_gaugeHeightRatio * heightScale;
		/** @brief （概要）位置の微調整と破片の移動を、外枠と共通の平面内で行う。
		 * @details （詳細）billboardの第1行は画面の右、第2行は画面の上を表す。
		 * ワールドのX・Yへ直接オフセットを足すと、斜めのカメラでは枠との奥行きが変わり、
		 * 透視投影によって画面端ほどゲージがずれる。両方向を同じbillboardの軸へ変換し、
		 * ゲージ・ダメージ残量・区切り線・破片を全て外枠と同じ平面へ配置する。
		 */
		const float localX = center + m_hpXOffset;
		const float localY = shiftY + m_hpYOffset;
		world._41 = m_position.x + billboard._11 * localX + billboard._21 * localY;
		world._42 = m_position.y + billboard._12 * localX + billboard._22 * localY;
		world._43 = m_position.z + billboard._13 * localX + billboard._23 * localY;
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
	/** @details （詳細）指定されたHP間隔で黒線を描く。未指定なら従来の自動区切りを使う。 */
	const int divider = m_dividerInterval > 0 ? m_dividerInterval : m_maxHP <= 20 ? 1 : m_maxHP == 500 ? 100 : 0;
	if (m_hp > 0 && divider > 0)
	{
		const float halfWidth = 0.8f / (m_width * m_gaugeWidthRatio);
		for (int i = divider; i < m_maxHP; i += divider)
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

void HPBar::SetDividerInterval(int interval)
{
	m_dividerInterval = (std::max)(0, interval);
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
	if (m_width == width && m_height == height) return;
	m_width = width;
	m_height = height;
	if (!m_vertexReady) return;
	/** @details （詳細）生成済みのHPバーも大きさの変更を即時に描画へ反映する。 */
	std::vector<VERTEX_3D> vertices(4);
	vertices[0].Position=Vector3(-width*0.5f,height*0.5f,0);
	vertices[1].Position=Vector3(width*0.5f,height*0.5f,0);
	vertices[2].Position=Vector3(-width*0.5f,-height*0.5f,0);
	vertices[3].Position=Vector3(width*0.5f,-height*0.5f,0);
	vertices[0].TexCoord=Vector2(0,0); vertices[1].TexCoord=Vector2(1,0);
	vertices[2].TexCoord=Vector2(0,1); vertices[3].TexCoord=Vector2(1,1);
	for (auto& vertex : vertices) vertex.Diffuse=Color(1,1,1,1);
	m_VertexBuffer.Modify(vertices);
}

void HPBar::SetOffset(const float& yoffset, const float& xoffset)
{
	m_hpYOffset = yoffset;
	m_hpXOffset = xoffset;
}

void HPBar::SetGaugeScale(float widthRatio, float heightRatio)
{
	/** @details （詳細）ゼロ幅による区切り線の除算や、不正な保存値による描画崩れを防ぐ。 */
	m_gaugeWidthRatio = std::isfinite(widthRatio) ? (std::clamp)(widthRatio, 0.05f, 1.5f) : 0.9f;
	m_gaugeHeightRatio = std::isfinite(heightRatio) ? (std::clamp)(heightRatio, 0.05f, 1.5f) : 0.38f;
}

void HPBar::SetTexture(const std::string& backTexturePath, const std::string& hpTexturePath)
{
	m_backTexturePath = backTexturePath;
	m_hpTexturePath = hpTexturePath;
}
