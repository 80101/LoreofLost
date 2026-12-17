/** @file
 * @brief （概要）Assimpで読み込んだアニメーションを名前で管理し、再生側へ参照を渡す。
 */
#include <iostream>
#include <assimp/config.h>
#include "CAnimationData.h"

const aiScene* CAnimationData::LoadAnimation(const std::string& filename, const std::string& name)
{
    auto importer = std::make_unique<Assimp::Importer>();
    importer->SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
    const aiScene* scene = importer->ReadFile(filename, aiProcess_ConvertToLeftHanded);
    if (scene == nullptr)
    {
        std::cerr << "Animation load error: " << filename << " " << importer->GetErrorString() << std::endl;
        return nullptr;
    }

    m_Animation[name] = scene;
    m_Importers[name] = std::move(importer);
    return scene;
}

const aiAnimation* CAnimationData::GetAnimation(const std::string& name, unsigned int index) const
{
    const auto sceneIt = m_Animation.find(name);
    if (sceneIt == m_Animation.end() || sceneIt->second == nullptr || index >= sceneIt->second->mNumAnimations)
    {
        return nullptr;
    }
    return sceneIt->second->mAnimations[index];
}
