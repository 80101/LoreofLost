/** @file
 * @brief （概要）モデルとアニメーションの共有素材。シーン固有の再生状態とは分けて保持する。
 */
#include "SharedCharacterAssets.h"
#include <memory>

namespace
{
    std::unique_ptr<SharedCharacterAssets> g_characterAssets;
}

SharedCharacterAssets& SharedCharacterAssets::Instance()
{
    if (!g_characterAssets) g_characterAssets = std::make_unique<SharedCharacterAssets>();
    return *g_characterAssets;
}

void SharedCharacterAssets::Release()
{
    g_characterAssets.reset();
}

CAnimationMeshBlender& SharedCharacterAssets::ArcherMesh()
{
    if (!m_meshLoaded)
    {
        m_archer.Load("assets/model/Archer/Erika Archer With Bow Arrow.fbx", "assets/model/Archer/");
        m_meshLoaded = !m_archer.GetVertices().empty();
    }
    return m_archer;
}

const aiAnimation* SharedCharacterAssets::Animation(const char* path)
{
    /** @details （詳細）Importerを保持したまま返すため、シーン破棄後もモーションが有効。 */
    if (const aiAnimation* animation = m_animations.GetAnimation(path)) return animation;
    const aiScene* scene = m_animations.LoadAnimation(path,path);
    return scene && scene->mNumAnimations ? m_animations.GetAnimation(path) : nullptr;
}
