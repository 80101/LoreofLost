/** @file
 * @brief （概要）関節付きメッシュの二つのアニメーションと姿勢を混合する再生処理。
 */
#pragma once

#include	"CAnimationMesh.h"
#include    "../math/Transform.h"

class CAnimationMeshBlender : public CAnimationMesh
{
public:
    void AttachBone(const std::string& bone, const std::string& parentBone, const Matrix4x4& localOffset)
    {
        CAnimationMesh::AttachBone(bone, parentBone, localOffset);
    }
    bool GetBoneGlobalMatrix(const std::string& bone, Matrix4x4& outGlobalMatrix) const
    {
        return CAnimationMesh::GetBoneGlobalMatrix(bone, outGlobalMatrix);
    }
    bool GetBoneLocalBounds(const std::string& bone, Vector3& outMin, Vector3& outMax) const
    {
        return CAnimationMesh::GetBoneLocalBounds(bone, outMin, outMax);
    }


    // モーションブレンドステート
    struct blendanimstate {
        const aiAnimation* animatiodata = nullptr;  // アニメーションデータ
        double             timeSec = 0.0;           // このアニメーションの再生位置
        float              speed = 1.0f;            // スピード
        bool               loop = true;             // ループ再生するか否か
    };

    void SetFromAnimation(
        const aiAnimation* animatiodata,
        bool loop=true,
        float = 1.0f);

    void SetToAnimation(
        const aiAnimation* animatiodata,
        bool loop = true, 
        float = 1.0f);

    void UpdateBlended(
        BoneCombMatrix& outBoneComb, 
        double timeSeconds);

    void SetBlendrate(float rate) {
        m_blendrate = rate;
    }

    void CaptureLocalPose(std::unordered_map<std::string, SRTQ>& pose) const;
    void UpdateFromPose(BoneCombMatrix& output,
        const std::unordered_map<std::string, SRTQ>& fromPose,
        const aiAnimation* target, double targetTime, bool loop,
        bool removeRootMotion, float weight);
private:

    // ローカルポーズのブレンド
    void BlendLocalPose(
        const std::unordered_map<std::string, SRTQ>& localposefrom,
        const std::unordered_map<std::string, SRTQ>& localposeto,
        float rate,
        std::unordered_map<std::string, SRTQ>& blendedlocalpose);

	// cross fade用
	float	m_blendrate = 1.0f;    // ブレンド割合 from * (1-m_blendarate) + to*m_blendarate

	// ブレンドするアニメーションの設定
    blendanimstate    m_fromblendstate;
    blendanimstate    m_toblendstate;

};
