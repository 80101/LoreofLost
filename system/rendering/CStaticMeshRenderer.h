/** @file
 * @brief （概要）静的メッシュのバッファと材質を用意し、サブセット単位で描画する。
 */
#pragma once

#include <cstddef>
#include <functional>

#include	"CStaticMesh.h"
#include	"CMeshRenderer.h"
#include	"CTexture.h"
#include    "CMaterial.h"

class CStaticMeshRenderer : public CMeshRenderer 
{
	std::vector<SUBSET> m_Subsets;
	std::vector<std::unique_ptr<CTexture>> m_DiffuseTextures;
	std::vector<std::unique_ptr<CMaterial>> m_Materiales;

public:	
	void Init(CStaticMesh& mesh);
	void Draw();
	/** @brief （概要）元の素材を使わず、全サブセットを指定マテリアルで描画する。 */
	void DrawWithMaterial(CMaterial& material);
	void DrawWithSubsetCallback(
		const std::function<void(std::size_t)>& beforeSubset,
		const std::function<bool(std::size_t)>& shouldDraw = {});
};
