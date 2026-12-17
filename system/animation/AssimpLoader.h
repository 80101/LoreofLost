/** @file
 * @brief （概要）Assimpのシーンから頂点・材質・階層・関節情報を読み、ゲーム用のメッシュデータへ変換する。
 */
#pragma once
#include	<assimp\Importer.hpp>
#include	<assimp\scene.h>
#include	<assimp\postprocess.h>
#include	<assimp/cimport.h>
#include	"../rendering/CTexture.h"
#include	"../rendering/CTreeNode.h"

namespace GM31 {namespace GE {namespace {}
namespace myAssimp
{
	struct VERTEX {
		std::string meshname;				// メッシュ名
		aiVector3D	pos;					// 位置
		aiVector3D	normal;					// 法線
		aiColor4D	color;					// 頂点カラー	
		aiVector3D	texcoord;				// テクスチャ座標	
		int			materialindex;			// マテリアルインデックス
		std::string mtrlname;				// マテリアル名

		int			BoneIndex[4];			// ボーンインデックス
		float		BoneWeight[4];			// ボーンウェイト
		std::string	BoneName[4];			// ボーン名
		int			bonecnt = 0;			// ボーン数
	};

	struct SUBSET {
		std::string meshname;				// メッシュ名
		int materialindex;					// マテリアルインデックス
		unsigned int VertexBase;			// 頂点バッファのベース
		unsigned int VertexNum;				// 頂点数
		unsigned int IndexBase;				// インデックスバッファのベース
		unsigned int IndexNum;				// インデックス数
		std::string	 mtrlname;				// マテリアル名
	};

	struct MATERIAL {
		std::string mtrlname;					// マテリアル名
		aiColor4D	Ambient;					// アンビエント
		aiColor4D	Diffuse;					// ディフューズ
		aiColor4D	Specular;					// スペキュラ
		aiColor4D	Emission;					// エミッション
		float		Shiness;					// シャイネス
		std::string diffusetexturename;			// ディフューズテクスチャ名
	};

	// ウェイト情報
	struct WEIGHT {
		std::string bonename;						// ボーン名
		std::string meshname;						// メッシュ名
		float weight;								// ウェイト値
		int	vertexindex;							// 頂点インデックス
	};

	//ボーン構造体
	struct BONE
	{
		std::string bonename;						// ボーン名
		std::string meshname;						// メッシュ名
		std::string armaturename;					// アーマチュア名
		aiMatrix4x4 Matrix{};						// Combined parent transform
		aiMatrix4x4 NodeMatrix{};					// Original local node transform
		aiMatrix4x4 AnimationMatrix{};				// 自分の事だけを考えた行列
		aiMatrix4x4 OffsetMatrix{};					// ボーンオフセット行列
		int			idx;							// 配列の何番目か			
		std::vector<WEIGHT> weights;				// このボーンが影響を与える頂点インデックス・ウェイト値
	};

	/** @brief （概要）モデルを読み込み、指定された場合だけ元のテクスチャも読み込む。
	 * @param filename （引数） モデルファイルのパス。
	 * @param texturedirectory （引数） テクスチャを探すフォルダー。
	 * @param loadTextures （引数） false の場合、モデルに記録されたテクスチャパスを参照しない。
	 */
	void GetModelData(std::string filename, std::string texturedirectory, bool loadTextures = true);

	std::vector<SUBSET> GetSubsets();

	std::vector<std::vector<VERTEX>> GetVertices();

	std::vector<std::vector<unsigned int>> GetIndices();

	std::vector<MATERIAL> GetMaterials();

	std::vector<std::unique_ptr<CTexture>> GetDiffuseTextures();

	std::unordered_map<std::string, BONE> GetBoneDictionary();


	std::vector<std::vector<BONE>> GetBonesPerMeshes();
	CTreeNode<std::string> GetBoneNameTree();
}
}	
} // namespace GM31
