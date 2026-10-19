#include <algorithm>
#include "CAnimationObject.h"

void CAnimationObject::Init()
{
    m_CurrentTimeSeconds = 0.0;
    m_BoneCombMatrix.Create();
}

void CAnimationObject::Update(float dt)
{
    if (m_AnimMesh == nullptr)
    {
        return;
    }

    m_CurrentTimeSeconds += (std::max)(0.0f, dt);
    m_AnimMesh->Update(m_BoneCombMatrix, m_CurrentTimeSeconds);
}

void CAnimationObject::BlendUpdate(float dt)
{
    if (m_AnimMesh == nullptr)
    {
        return;
    }

    m_CurrentTimeSeconds += (std::max)(0.0f, dt);
    m_AnimMesh->UpdateBlended(m_BoneCombMatrix, m_CurrentTimeSeconds);
}

void CAnimationObject::Draw()
{
    if (m_AnimMesh == nullptr)
    {
        return;
    }

    m_AnimMesh->Draw(m_BoneCombMatrix);
}
