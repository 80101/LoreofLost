/** @file
 * @brief （概要）個体ごとの再生時刻・関節行列を保持し、共有メッシュを使ってアニメーションを更新・描画する。
 */
#pragma once

#include "../core/CommonTypes.h"
#include "BoneCombMatrix.h"
#include "CAnimationMeshBlender.h"

class CAnimationObject
{
    BoneCombMatrix m_BoneCombMatrix{};
    CAnimationMeshBlender* m_AnimMesh = nullptr;
    double m_CurrentTimeSeconds = 0.0;
    const aiAnimation* m_CurrentAnimation = nullptr;
    float m_PlaybackSpeed = 1.0f;
    bool m_Loop = true;
    bool m_RemoveHorizontalRootMotion = false;
    bool m_Finished = false;
    std::unordered_map<std::string, SRTQ> m_TransitionPose;
    float m_TransitionDuration = 0.0f;
    float m_TransitionElapsed = 0.0f;

public:
    void Init();
    void Update(float dt);
    // Re-evaluate this animation's pose without advancing its clock. Useful
    // when multiple characters share one skinned mesh instance.
    void RefreshPose();
    void SetNormalizedTime(float progress, float transitionDeltaSeconds = 0.0f);
    void BlendUpdate(float dt);
    /** @brief （概要）現在の姿勢で指定部分を描く。時刻や攻撃状態は進めない。
     * @param shouldDraw （引数）描くサブセット番号の選択関数。省略時の表示は従来と同じ。 */
    void Draw(const std::function<bool(std::size_t)>& shouldDraw = {});
    void PlayAnimation(
        const aiAnimation* animation,
        bool loop = true,
        float playbackSpeed = 1.0f,
        bool removeHorizontalRootMotion = false,
        float transitionSeconds = 0.0f);
    bool IsTransitioning() const { return m_TransitionElapsed < m_TransitionDuration; }
    float GetTransitionTimeRemaining() const
    {
        return IsTransitioning() ? m_TransitionDuration - m_TransitionElapsed : 0.0f;
    }
    bool IsFinished() const { return m_Finished; }
    float GetCurrentTimeSeconds() const { return static_cast<float>(m_CurrentTimeSeconds); }
    float GetPlaybackSpeed() const { return m_PlaybackSpeed; }
    float GetDurationSeconds() const;
    void SetAnimationMesh(CAnimationMeshBlender* animmesh) { m_AnimMesh = animmesh; }
};
