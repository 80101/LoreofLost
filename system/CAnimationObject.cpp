#include <algorithm>
#include "CAnimationObject.h"

void CAnimationObject::Init()
{
    m_CurrentTimeSeconds = 0.0;
    m_Finished = false;
    m_BoneCombMatrix.Create();
}

void CAnimationObject::PlayAnimation(
    const aiAnimation* animation,
    bool loop,
    float playbackSpeed,
    bool removeHorizontalRootMotion)
{
    if (animation == nullptr || m_AnimMesh == nullptr)
    {
        return;
    }

    m_CurrentAnimation = animation;
    m_CurrentTimeSeconds = 0.0;
    m_PlaybackSpeed = (std::max)(0.0f, playbackSpeed);
    m_Loop = loop;
    m_RemoveHorizontalRootMotion = removeHorizontalRootMotion;
    m_Finished = false;
    m_AnimMesh->SetCurrentAnimation(animation);
    m_AnimMesh->Update(m_BoneCombMatrix, 0.0, m_Loop, m_RemoveHorizontalRootMotion);
}

float CAnimationObject::GetDurationSeconds() const
{
    if (m_CurrentAnimation == nullptr)
    {
        return 0.0f;
    }

    const double ticksPerSecond = m_CurrentAnimation->mTicksPerSecond > 0.0
        ? m_CurrentAnimation->mTicksPerSecond
        : 25.0;
    return static_cast<float>(m_CurrentAnimation->mDuration / ticksPerSecond);
}

void CAnimationObject::Update(float dt)
{
    if (m_AnimMesh == nullptr)
    {
        return;
    }

    if (m_CurrentAnimation == nullptr || m_Finished)
    {
        return;
    }

    m_CurrentTimeSeconds += static_cast<double>((std::max)(0.0f, dt) * m_PlaybackSpeed);
    const float duration = GetDurationSeconds();
    if (!m_Loop && duration > 0.0f && m_CurrentTimeSeconds >= duration)
    {
        m_CurrentTimeSeconds = duration;
        m_Finished = true;
    }
    m_AnimMesh->Update(
        m_BoneCombMatrix,
        m_CurrentTimeSeconds,
        m_Loop,
        m_RemoveHorizontalRootMotion);
}

void CAnimationObject::RefreshPose()
{
    if (m_AnimMesh == nullptr || m_CurrentAnimation == nullptr)
    {
        return;
    }

    m_AnimMesh->SetCurrentAnimation(m_CurrentAnimation);
    m_AnimMesh->Update(
        m_BoneCombMatrix,
        m_CurrentTimeSeconds,
        m_Loop,
        m_RemoveHorizontalRootMotion);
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
