/** @file
 * @brief （概要）個体ごとの再生時刻・関節行列を保持し、共有メッシュを使ってアニメーションを更新・描画する。
 */
#include <algorithm>
#include "CAnimationObject.h"

void CAnimationObject::Init()
{
    m_CurrentTimeSeconds = 0.0;
    m_Finished = false;
    m_BoneCombMatrix.Create();
    m_TransitionPose.clear();
    m_TransitionDuration = m_TransitionElapsed = 0.0f;
}

void CAnimationObject::PlayAnimation(
    const aiAnimation* animation,
    bool loop,
    float playbackSpeed,
    bool removeHorizontalRootMotion,
    float transitionSeconds)
{
    if (animation == nullptr || m_AnimMesh == nullptr)
    {
        return;
    }

    if (transitionSeconds > 0.0f && m_CurrentAnimation != nullptr)
    {
        // Restore this character's pose before reading the shared mesh.
        RefreshPose();
        m_AnimMesh->CaptureLocalPose(m_TransitionPose);
        m_TransitionDuration = transitionSeconds;
    }
    else
    {
        m_TransitionPose.clear();
        m_TransitionDuration = 0.0f;
    }
    m_TransitionElapsed = 0.0f;
    m_CurrentAnimation = animation;
    m_CurrentTimeSeconds = 0.0;
    m_PlaybackSpeed = (std::max)(0.0f, playbackSpeed);
    m_Loop = loop;
    m_RemoveHorizontalRootMotion = removeHorizontalRootMotion;
    m_Finished = false;
    RefreshPose();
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

    if (m_CurrentAnimation == nullptr)
    {
        return;
    }

    m_TransitionElapsed = (std::min)(m_TransitionDuration,
        m_TransitionElapsed + (std::max)(0.0f, dt));
    if (!m_Finished)
        m_CurrentTimeSeconds += static_cast<double>((std::max)(0.0f, dt) * m_PlaybackSpeed);
    const float duration = GetDurationSeconds();
    if (!m_Loop && duration > 0.0f && m_CurrentTimeSeconds >= duration)
    {
        m_CurrentTimeSeconds = duration;
        m_Finished = true;
    }
    RefreshPose();
}

void CAnimationObject::RefreshPose()
{
    if (m_AnimMesh == nullptr || m_CurrentAnimation == nullptr)
    {
        return;
    }

    if (IsTransitioning())
    {
        const float t = m_TransitionElapsed / m_TransitionDuration;
        const float weight = t * t * (3.0f - 2.0f * t);
        m_AnimMesh->UpdateFromPose(m_BoneCombMatrix, m_TransitionPose,
            m_CurrentAnimation, m_CurrentTimeSeconds, m_Loop, m_RemoveHorizontalRootMotion, weight);
        return;
    }
    m_AnimMesh->SetCurrentAnimation(m_CurrentAnimation);
    m_AnimMesh->Update(
        m_BoneCombMatrix,
        m_CurrentTimeSeconds,
        m_Loop,
        m_RemoveHorizontalRootMotion);
}

void CAnimationObject::SetNormalizedTime(float progress, float transitionDeltaSeconds)
{
    m_TransitionElapsed = (std::min)(m_TransitionDuration,
        m_TransitionElapsed + (std::max)(0.0f, transitionDeltaSeconds));
    const float fraction = std::clamp(progress, 0.0f, 1.0f);
    m_CurrentTimeSeconds = GetDurationSeconds() * fraction;
    m_Finished = !m_Loop && fraction >= 1.0f;
    RefreshPose();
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

void CAnimationObject::Draw(const std::function<bool(std::size_t)>& shouldDraw)
{
    if (m_AnimMesh == nullptr)
    {
        return;
    }

    m_AnimMesh->Draw(m_BoneCombMatrix,shouldDraw);
}
