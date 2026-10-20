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
	void DrawWithSubsetCallback(
		const std::function<void(std::size_t)>& beforeSubset,
		const std::function<bool(std::size_t)>& shouldDraw = {});
};
