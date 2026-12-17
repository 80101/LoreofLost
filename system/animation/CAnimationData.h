/** @file
 * @brief （概要）Assimpで読み込んだアニメーションを名前で管理し、再生側へ参照を渡す。
 */
#pragma once

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/cimport.h>
#include <memory>
#include <string>
#include <unordered_map>
#include "../core/NonCopyable.h"

class CAnimationData : NonCopyable
{
    std::unordered_map<std::string, const aiScene*> m_Animation;
    std::unordered_map<std::string, std::unique_ptr<Assimp::Importer>> m_Importers;

public:
    const aiScene* LoadAnimation(const std::string& filename, const std::string& name);
    const aiAnimation* GetAnimation(const std::string& name, unsigned int index = 0) const;

    const aiScene* GetAiScene(const std::string& name) const
    {
        const auto it = m_Animation.find(name);
        return it == m_Animation.end() ? nullptr : it->second;
    }
};