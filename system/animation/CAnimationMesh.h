/** @file
 * @brief （概要）関節付きメッシュの読込・姿勢計算・描画と、関節行列・関節内の形状範囲の取得。
 */
#pragma once

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/cimport.h>
#include <unordered_map>
#include <vector>
#include "../math/Transform.h"
#include "../rendering/CStaticMesh.h"
#include "AssimpLoader.h"
#include "CAnimationData.h"
#include "../rendering/CTreeNode.h"
#include "../rendering/Renderer.h"
#include "BoneCombMatrix.h"
#include "../rendering/CStaticMeshRenderer.h"

class CAnimationMesh : public CStaticMesh
{
protected:
    std::unordered_map<std::string, BONE> m_BoneDictionary{};
    const aiAnimation* m_CurrentAnimation{};
    std::vector<std::unordered_map<int, Matrix4x4>> m_MeshBoneOffsets{};
    struct BoneAttachment
    {
        std::string parentBone;
        Matrix4x4 localOffset{ Matrix4x4::Identity };
    };
    std::unordered_map<std::string, BoneAttachment> m_BoneAttachments{};
    Matrix4x4 m_InverseRootMatrix{ Matrix4x4::Identity };
    int m_ArrowMeshSubsetIndex = -1;
    bool m_ArrowVisible = true;
    CTreeNode<std::string> m_AssimpNodeNameTree{};
    CStaticMeshRenderer m_StaticMeshRenderer{};

    void BuildLocalPoseMap(
        const aiAnimation* animationdata,
        double timeSeconds,
        std::unordered_map<std::string, SRTQ>& localposemap,
        bool loop = true,
        bool removeHorizontalRootMotion = false);
    void ApplyBoneAttachments();
    void WriteBoneCombMatrices(BoneCombMatrix& bonecombarray);

public:
    void SetCurrentAnimation(const aiAnimation* currentanimation);
    void SetArrowVisible(bool visible) { m_ArrowVisible = visible; }
    /** @brief （概要）前のシーンで設定した骨の付け替えを解除する。 */
    void ClearBoneAttachments() { m_BoneAttachments.clear(); }
    void SetCurentAnimation(aiAnimation* currentanimation) { SetCurrentAnimation(currentanimation); }
    void Load(std::string filename, std::string texturedirectory = "");
    void UpdateBoneMatrix(CTreeNode<std::string>* ptree, Matrix4x4 matrix);
    void Update(
        BoneCombMatrix& bonecombarray,
        double timeSeconds,
        bool loop = true,
        bool removeHorizontalRootMotion = false);
    void Draw();
    /** @brief （概要）現在の姿勢を描画し、必要な素材の部分だけを選択できる。
     * @param bonecombarray （引数）この個体の関節行列。
     * @param shouldDraw （引数）描画するサブセット番号を選ぶ関数。省略時は従来どおり全体を描く。 */
    void Draw(BoneCombMatrix& bonecombarray,const std::function<bool(std::size_t)>& shouldDraw = {});
    void AttachBone(const std::string& bone, const std::string& parentBone, const Matrix4x4& localOffset);
    bool GetBoneGlobalMatrix(const std::string& bone, Matrix4x4& outGlobalMatrix) const;
    bool GetBoneLocalBounds(const std::string& bone, Vector3& outMin, Vector3& outMax) const;
};
