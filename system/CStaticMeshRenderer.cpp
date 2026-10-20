#include "CStaticMeshRenderer.h"

void CStaticMeshRenderer::Init(CStaticMesh& mesh)
{
	// 頂点バッファとインデックスバッファを生成
	CMeshRenderer::Init(mesh);

	// サブセット情報取得
	m_Subsets = mesh.GetSubsets();

	// diffuseテクスチャ情報取得
	m_DiffuseTextures = mesh.GetDiffuseTextures();

	// マテリアル情報取得	
	std::vector<MATERIAL> materials;
	materials = mesh.GetMaterials();

	// マテリアル数分ループしてマテリアルデータを生成
	for (int i = 0; i < materials.size(); i++)
	{
		// マテリアルオブジェクト生成
		std::unique_ptr<CMaterial> m = std::make_unique<CMaterial>();

		// マテリアル情報をセット
		m->Create(materials[i]);

		// マテリアルオブジェクトを配列に追加
		m_Materiales.push_back(std::move(m));
	}
}

void CStaticMeshRenderer::Draw()
{
	DrawWithSubsetCallback({});
}

void CStaticMeshRenderer::DrawWithSubsetCallback(
	const std::function<void(std::size_t)>& beforeSubset,
	const std::function<bool(std::size_t)>& shouldDraw)
{
	BeforeDraw();
	for (std::size_t i = 0; i < m_Subsets.size(); ++i)
	{
		if (shouldDraw && !shouldDraw(i))
		{
			continue;
		}
		if (beforeSubset) beforeSubset(i);
		m_Materiales[m_Subsets[i].MaterialIdx]->SetGPU();
		if (m_Materiales[m_Subsets[i].MaterialIdx]->isDiffuseTextureEnable())
			m_DiffuseTextures[m_Subsets[i].MaterialIdx]->SetGPU();
		DrawSubset(m_Subsets[i].IndexNum, m_Subsets[i].IndexBase, m_Subsets[i].VertexBase);
	}
}
