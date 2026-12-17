/** @file
 * @brief （概要）関節付きメッシュの読込・姿勢計算・描画と、関節行列・関節内の形状範囲の取得。
 */
#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>
#include "CAnimationMesh.h"
#include "../math/Utility.h"

namespace
{
    CTreeNode<std::string>* FindNode(
        CTreeNode<std::string>* node,
        const std::string& name)
    {
        if (node == nullptr)
        {
            return nullptr;
        }
        if (node->m_nodedata == name)
        {
            return node;
        }
        for (auto& child : node->m_children)
        {
            if (auto* found = FindNode(child.get(), name))
            {
                return found;
            }
        }
        return nullptr;
    }

    Vector3 ToVector3(const aiVector3D& value)
    {
        return Vector3(value.x, value.y, value.z);
    }

    Quaternion ToQuaternion(const aiQuaternion& value)
    {
        return Quaternion(value.x, value.y, value.z, value.w);
    }

    Vector3 SampleVectorKeys(
        unsigned int count,
        const aiVectorKey* keys,
        double timeTicks,
        const Vector3& fallback)
    {
        if (count == 0 || keys == nullptr)
        {
            return fallback;
        }
        if (count == 1 || timeTicks <= keys[0].mTime)
        {
            return ToVector3(keys[0].mValue);
        }
        if (timeTicks >= keys[count - 1].mTime)
        {
            return ToVector3(keys[count - 1].mValue);
        }

        for (unsigned int i = 0; i + 1 < count; ++i)
        {
            if (timeTicks <= keys[i + 1].mTime)
            {
                const double span = keys[i + 1].mTime - keys[i].mTime;
                const float amount = span > 0.0
                    ? static_cast<float>((timeTicks - keys[i].mTime) / span)
                    : 0.0f;
                return Vector3::Lerp(
                    ToVector3(keys[i].mValue),
                    ToVector3(keys[i + 1].mValue),
                    amount);
            }
        }
        return ToVector3(keys[count - 1].mValue);
    }

    Quaternion SampleQuaternionKeys(
        unsigned int count,
        const aiQuatKey* keys,
        double timeTicks,
        const Quaternion& fallback)
    {
        if (count == 0 || keys == nullptr)
        {
            return fallback;
        }
        if (count == 1 || timeTicks <= keys[0].mTime)
        {
            return ToQuaternion(keys[0].mValue);
        }
        if (timeTicks >= keys[count - 1].mTime)
        {
            return ToQuaternion(keys[count - 1].mValue);
        }

        for (unsigned int i = 0; i + 1 < count; ++i)
        {
            if (timeTicks <= keys[i + 1].mTime)
            {
                const double span = keys[i + 1].mTime - keys[i].mTime;
                const float amount = span > 0.0
                    ? static_cast<float>((timeTicks - keys[i].mTime) / span)
                    : 0.0f;
                return Quaternion::Slerp(
                    ToQuaternion(keys[i].mValue),
                    ToQuaternion(keys[i + 1].mValue),
                    amount);
            }
        }
        return ToQuaternion(keys[count - 1].mValue);
    }
}

void CAnimationMesh::SetCurrentAnimation(const aiAnimation* currentanimation)
{
    m_CurrentAnimation = currentanimation;
}

void CAnimationMesh::Draw()
{
    m_StaticMeshRenderer.DrawWithSubsetCallback(
        {},
        [this](std::size_t meshIndex)
        {
            return m_ArrowVisible || static_cast<int>(meshIndex) != m_ArrowMeshSubsetIndex;
        });
}

void CAnimationMesh::Draw(BoneCombMatrix& bonecombarray,const std::function<bool(std::size_t)>& shouldDraw)
{
    m_StaticMeshRenderer.DrawWithSubsetCallback([this, &bonecombarray](std::size_t meshIndex)
    {
        for (const auto& [name, bone] : m_BoneDictionary)
        {
            if (bone.idx < 0 || bone.idx >= MAX_BONE)
            {
                continue;
            }

            Matrix4x4 offsetMatrix = bone.OffsetMatrix;
            if (meshIndex < m_MeshBoneOffsets.size())
            {
                const auto offsetIt = m_MeshBoneOffsets[meshIndex].find(bone.idx);
                if (offsetIt != m_MeshBoneOffsets[meshIndex].end())
                {
                    offsetMatrix = offsetIt->second;
                }
            }
            const Matrix4x4 skinMatrix = offsetMatrix * bone.GlobalMatrix * m_InverseRootMatrix;
            bonecombarray.ConstantBufferMemory.BoneCombMtx[bone.idx] = skinMatrix.Transpose();
        }
        bonecombarray.Update();
        bonecombarray.SetGPU();
    }, [this,&shouldDraw](std::size_t meshIndex)
    {
        return (!shouldDraw || shouldDraw(meshIndex)) &&
            (m_ArrowVisible || static_cast<int>(meshIndex) != m_ArrowMeshSubsetIndex);
    });
}

void CAnimationMesh::Load(std::string filename, std::string texturedirectory)
{
    CStaticMesh::Load(filename, texturedirectory);

    m_BoneDictionary.clear();
    const auto assimpBoneDictionary = GM31::GE::myAssimp::GetBoneDictionary();
    for (const auto& [name, source] : assimpBoneDictionary)
    {
        BONE bone{};
        bone.meshname = source.meshname;
        bone.armaturename = source.armaturename;
        bone.bonename = source.bonename;
        bone.idx = source.idx;
        bone.OffsetMatrix = utility::aiMtxToDxMtx(source.OffsetMatrix);
        bone.BaseMatrix = utility::aiMtxToDxMtx(source.NodeMatrix);
        bone.AnimationMatrix = bone.BaseMatrix;
        bone.Matrix = Matrix4x4::Identity;
        for (const auto& sourceWeight : source.weights)
        {
            WEIGHT weight{};
            weight.bonename = sourceWeight.bonename;
            weight.meshname = sourceWeight.meshname;
            weight.vertexindex = sourceWeight.vertexindex;
            weight.weight = sourceWeight.weight;
            bone.weights.push_back(weight);
        }
        m_BoneDictionary.emplace(name, std::move(bone));
    }

    m_MeshBoneOffsets.clear();
    m_ArrowMeshSubsetIndex = -1;
    const auto assimpBonesPerMesh = GM31::GE::myAssimp::GetBonesPerMeshes();
    m_MeshBoneOffsets.resize(assimpBonesPerMesh.size());
    for (std::size_t meshIndex = 0; meshIndex < assimpBonesPerMesh.size(); ++meshIndex)
    {
        for (const auto& meshBone : assimpBonesPerMesh[meshIndex])
        {
            const auto boneIt = m_BoneDictionary.find(meshBone.bonename);
            if (boneIt != m_BoneDictionary.end() && !meshBone.weights.empty())
            {
                m_MeshBoneOffsets[meshIndex][boneIt->second.idx] =
                    utility::aiMtxToDxMtx(meshBone.OffsetMatrix);
            }
        }
    }

    const auto arrowBone = m_BoneDictionary.find("mixamorig:arrow");
    if (arrowBone != m_BoneDictionary.end())
    {
        const auto& vertices = GetVertices();
        const auto& subsets = GetSubsets();
        for (std::size_t subsetIndex = 0; subsetIndex < subsets.size(); ++subsetIndex)
        {
            if (subsetIndex >= m_MeshBoneOffsets.size() ||
                m_MeshBoneOffsets[subsetIndex].find(arrowBone->second.idx) ==
                    m_MeshBoneOffsets[subsetIndex].end())
            {
                continue;
            }

            const SUBSET& subset = subsets[subsetIndex];
            const std::size_t vertexEnd = (std::min)(
                vertices.size(),
                static_cast<std::size_t>(subset.VertexBase) + subset.VertexNum);
            for (std::size_t vertexIndex = subset.VertexBase; vertexIndex < vertexEnd; ++vertexIndex)
            {
                const VERTEX_3D& vertex = vertices[vertexIndex];
                for (int influence = 0; influence < 4; ++influence)
                {
                    if (vertex.BoneWeight[influence] > 0.0f &&
                        vertex.BoneName[influence] == "mixamorig:arrow")
                    {
                        m_ArrowMeshSubsetIndex = static_cast<int>(subsetIndex);
                        break;
                    }
                }
                if (m_ArrowMeshSubsetIndex >= 0)
                {
                    break;
                }
            }
            if (m_ArrowMeshSubsetIndex >= 0)
            {
                break;
            }
        }
    }

    m_AssimpNodeNameTree = GM31::GE::myAssimp::GetBoneNameTree();
    const auto rootBone = m_BoneDictionary.find(m_AssimpNodeNameTree.m_nodedata);
    if (rootBone != m_BoneDictionary.end())
    {
        m_InverseRootMatrix = rootBone->second.BaseMatrix.Invert();
    }
    m_StaticMeshRenderer.Init(*this);
}

void CAnimationMesh::UpdateBoneMatrix(
    CTreeNode<std::string>* ptree,
    Matrix4x4 parentMatrix)
{
    if (ptree == nullptr)
    {
        return;
    }

    Matrix4x4 childParentMatrix = parentMatrix;
    auto boneIt = m_BoneDictionary.find(ptree->m_nodedata);
    if (boneIt != m_BoneDictionary.end())
    {
        BONE& bone = boneIt->second;
        bone.GlobalMatrix = bone.AnimationMatrix * parentMatrix;
        bone.Matrix = bone.OffsetMatrix * bone.GlobalMatrix * m_InverseRootMatrix;
        childParentMatrix = bone.GlobalMatrix;
    }

    for (auto& child : ptree->m_children)
    {
        UpdateBoneMatrix(child.get(), childParentMatrix);
    }
}

void CAnimationMesh::BuildLocalPoseMap(
    const aiAnimation* animation,
    double timeSeconds,
    std::unordered_map<std::string, SRTQ>& localposemap,
    bool loop,
    bool removeHorizontalRootMotion)
{
    localposemap.clear();
    if (animation == nullptr)
    {
        return;
    }

    const double ticksPerSecond = animation->mTicksPerSecond > 0.0
        ? animation->mTicksPerSecond
        : 25.0;
    double timeTicks = (std::max)(0.0, timeSeconds) * ticksPerSecond;
    if (animation->mDuration > 0.0)
    {
        timeTicks = loop
            ? std::fmod(timeTicks, animation->mDuration)
            : (std::min)(timeTicks, animation->mDuration);
    }

    for (unsigned int channelIndex = 0; channelIndex < animation->mNumChannels; ++channelIndex)
    {
        const aiNodeAnim* channel = animation->mChannels[channelIndex];
        if (channel == nullptr)
        {
            continue;
        }

        const std::string nodeName = channel->mNodeName.C_Str();
        SRTQ pose{};

        pose.pos = SampleVectorKeys(
            channel->mNumPositionKeys,
            channel->mPositionKeys,
            timeTicks,
            pose.pos);
        pose.scale = SampleVectorKeys(
            channel->mNumScalingKeys,
            channel->mScalingKeys,
            timeTicks,
            pose.scale);
        pose.quat = SampleQuaternionKeys(
            channel->mNumRotationKeys,
            channel->mRotationKeys,
            timeTicks,
            pose.quat);

        // Mixamo's Hips node carries the character's forward travel in this
        // clip. Keep its first-frame X/Z offset while preserving vertical bob.
        if (removeHorizontalRootMotion && nodeName == "mixamorig:Hips" &&
            channel->mNumPositionKeys > 0 && channel->mPositionKeys != nullptr)
        {
            const Vector3 rootStart = ToVector3(channel->mPositionKeys[0].mValue);
            pose.pos.x = rootStart.x;
            pose.pos.z = rootStart.z;
        }
        localposemap.emplace(nodeName, pose);
    }
}

void CAnimationMesh::Update(
    BoneCombMatrix& bonecombarray,
    double timeSeconds,
    bool loop,
    bool removeHorizontalRootMotion)
{
    if (m_CurrentAnimation == nullptr)
    {
        return;
    }

    for (auto& [name, bone] : m_BoneDictionary)
    {
        bone.AnimationMatrix = bone.BaseMatrix;
    }

    std::unordered_map<std::string, SRTQ> localpose;
    BuildLocalPoseMap(m_CurrentAnimation, timeSeconds, localpose, loop, removeHorizontalRootMotion);
    for (const auto& [boneName, pose] : localpose)
    {
        auto boneIt = m_BoneDictionary.find(boneName);
        if (boneIt == m_BoneDictionary.end())
        {
            continue;
        }

        boneIt->second.AnimationMatrix =
            Matrix4x4::CreateScale(pose.scale) *
            Matrix4x4::CreateFromQuaternion(pose.quat) *
            Matrix4x4::CreateTranslation(pose.pos);
    }

    UpdateBoneMatrix(&m_AssimpNodeNameTree, Matrix4x4::Identity);
    ApplyBoneAttachments();
    WriteBoneCombMatrices(bonecombarray);
}

void CAnimationMesh::AttachBone(
    const std::string& bone,
    const std::string& parentBone,
    const Matrix4x4& localOffset)
{
    m_BoneAttachments[bone] = { parentBone, localOffset };
}

bool CAnimationMesh::GetBoneGlobalMatrix(
    const std::string& bone,
    Matrix4x4& outGlobalMatrix) const
{
    const auto it = m_BoneDictionary.find(bone);
    if (it == m_BoneDictionary.end())
    {
        return false;
    }
    outGlobalMatrix = it->second.GlobalMatrix;
    return true;
}

bool CAnimationMesh::GetBoneLocalBounds(
    const std::string& bone,
    Vector3& outMin,
    Vector3& outMax) const
{
    const auto boneIt = m_BoneDictionary.find(bone);
    if (boneIt == m_BoneDictionary.end())
    {
        return false;
    }

    bool foundVertex = false;
    const auto& vertices = GetVertices();
    const auto& subsets = GetSubsets();
    for (std::size_t meshIndex = 0; meshIndex < subsets.size(); ++meshIndex)
    {
        if (meshIndex >= m_MeshBoneOffsets.size())
        {
            continue;
        }
        const auto offsetIt = m_MeshBoneOffsets[meshIndex].find(boneIt->second.idx);
        if (offsetIt == m_MeshBoneOffsets[meshIndex].end())
        {
            continue;
        }

        const SUBSET& subset = subsets[meshIndex];
        const std::size_t end = (std::min)(
            vertices.size(),
            static_cast<std::size_t>(subset.VertexBase) + subset.VertexNum);
        for (std::size_t vertexIndex = subset.VertexBase; vertexIndex < end; ++vertexIndex)
        {
            const VERTEX_3D& vertex = vertices[vertexIndex];
            bool influencedByBone = false;
            for (int influence = 0; influence < 4; ++influence)
            {
                if (vertex.BoneWeight[influence] > 0.0f && vertex.BoneName[influence] == bone)
                {
                    influencedByBone = true;
                    break;
                }
            }
            if (!influencedByBone)
            {
                continue;
            }

            const Vector3 position = Vector3::Transform(vertex.Position, offsetIt->second);
            if (!foundVertex)
            {
                outMin = position;
                outMax = position;
                foundVertex = true;
            }
            else
            {
                outMin.x = (std::min)(outMin.x, position.x);
                outMin.y = (std::min)(outMin.y, position.y);
                outMin.z = (std::min)(outMin.z, position.z);
                outMax.x = (std::max)(outMax.x, position.x);
                outMax.y = (std::max)(outMax.y, position.y);
                outMax.z = (std::max)(outMax.z, position.z);
            }
        }
    }
    return foundVertex;
}

void CAnimationMesh::ApplyBoneAttachments()
{
    for (const auto& [boneName, attachment] : m_BoneAttachments)
    {
        auto boneIt = m_BoneDictionary.find(boneName);
        const auto parentIt = m_BoneDictionary.find(attachment.parentBone);
        CTreeNode<std::string>* node = FindNode(&m_AssimpNodeNameTree, boneName);
        if (boneIt == m_BoneDictionary.end() || parentIt == m_BoneDictionary.end() || node == nullptr)
        {
            continue;
        }

        boneIt->second.AnimationMatrix = attachment.localOffset;
        UpdateBoneMatrix(node, parentIt->second.GlobalMatrix);
    }
}

void CAnimationMesh::WriteBoneCombMatrices(BoneCombMatrix& bonecombarray)
{
    for (const auto& [name, bone] : m_BoneDictionary)
    {
        if (bone.idx >= 0 && bone.idx < MAX_BONE)
        {
            bonecombarray.ConstantBufferMemory.BoneCombMtx[bone.idx] = bone.Matrix.Transpose();
        }
    }
}
