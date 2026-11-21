/** @file
 * @brief （概要）射程の輪郭・塗り・強調を描くワールド表示。
 */
#include	<cstdint>
#include	<vector>
#include	<cassert>
#include	"RangeIndicator.h"	
#include	"../../system/core/CommonTypes.h"
#include	"../../system/resources/MeshManager.h"

void Rangeindicator::init() {

	m_srt.pos = Vector3(0, 0, 0);
	m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);
	m_srt.rot = Vector3(0, 0, 0);

	// 頂点データ
	std::vector<VERTEX_3D>	vertices;

	vertices.resize(4);

	float size = m_radius;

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

	// 頂点バッファ生成
	m_VertexBuffer.Create(vertices);

	// インデックスバッファ生成
	std::vector<unsigned int> indices;
	indices.resize(4);

	indices[0] = 0;
	indices[1] = 1;
	indices[2] = 2;
	indices[3] = 3;

	// インデックスバッファ生成
	m_IndexBuffer.Create(indices);

	// シェーダオブジェクト生成
	const std::string shaderID = "RangeIndicatorShader";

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

	// マテリアル生成
	MATERIAL	mtrl;
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(1, 1, 1, 1);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = TRUE;

	m_Material.Create(mtrl);

	// テクスチャロード
	// テクスチャ
	const std::string texturePath =
		"assets/texture/RangeIndicator.png";

	if (!TextureManager::Contains(texturePath))
	{
		auto texture = std::make_unique<CTexture>();

		bool sts = texture->Load(texturePath);

		assert(sts == true);

		bool result = TextureManager::Register(
			texturePath,
			std::move(texture)
		);

		assert(result);
	}
}

void Rangeindicator::update(uint64_t dt) {
	//m_srt.pos = m_position;
}

void Rangeindicator::draw(uint64_t dt) {

	Matrix4x4 mtx = m_srt.GetMatrix();
	Renderer::SetWorldMatrix(&mtx);

	// 深度テスト無効
	Renderer::SetDepthEnable(false);

	// トポロジーをセット（旧プリミティブタイプ）
	Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	ShaderManager::Get<CShader>("RangeIndicatorShader")->SetGPU();
	m_VertexBuffer.SetGPU();
	m_IndexBuffer.SetGPU();

	m_Material.SetGPU();
	TextureManager::Get<CTexture>("assets/texture/RangeIndicator.png")->SetGPU();

	Renderer::GetDeviceContext()->DrawIndexed(
		4,							// 描画するインデックス数（四角形なんで４）
		0,							// 最初のインデックスバッファの位置
		0);

	// 深度テスト有効
	Renderer::SetDepthEnable(true);
}

void Rangeindicator::dispose() {

}

void Rangeindicator::SetRadius(const float& radius)
{
	m_radius = radius;
}
