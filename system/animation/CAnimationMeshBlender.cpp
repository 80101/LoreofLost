/** @file
 * @brief （概要）関節付きメッシュの二つのアニメーションと姿勢を混合する再生処理。
 */
#include	<iostream>
#include	"CAnimationMeshBlender.h"
#include    "../math/Transform.h"

void CAnimationMeshBlender::SetFromAnimation(
	const aiAnimation* animatiodata,
	bool loop, 
	float speed) 
{
	m_fromblendstate.animatiodata = animatiodata;
	m_fromblendstate.loop = loop;
	m_fromblendstate.speed = speed;
}

void CAnimationMeshBlender::SetToAnimation(
	const aiAnimation* animatiodata,
	bool loop, 
	float speed) 
{
	m_toblendstate.animatiodata = animatiodata;
	m_toblendstate.loop = loop;
	m_toblendstate.speed = speed;
}

// ローカルポーズのブレンド
void CAnimationMeshBlender::BlendLocalPose(
    const std::unordered_map<std::string, SRTQ>& localposefrom,
    const std::unordered_map<std::string, SRTQ>& localposeto,
    float rate,
    std::unordered_map<std::string, SRTQ>& blendedlocalpose) {

    blendedlocalpose.clear();
    blendedlocalpose.reserve(std::max(localposefrom.size(), localposeto.size()));

    // 1) まず toPose のキーを基準にブレンド（最終姿勢に存在するボーンを優先）
    for (const auto& [bone, toSrtq] : localposeto) {
        auto itFrom = localposefrom.find(bone);
        const SRTQ& fromSrtq = (itFrom != localposefrom.end()) ? itFrom->second : SRTQ();

        SRTQ blended{};
        blended.pos = Vector3::Lerp(fromSrtq.pos, toSrtq.pos, rate);
        blended.scale = Vector3::Lerp(fromSrtq.scale, toSrtq.scale, rate);
        blended.quat = Quaternion::Slerp(fromSrtq.quat, toSrtq.quat, rate); 

        blendedlocalpose.emplace(bone, blended);
    }

    // 2) from にのみ存在するキーも取りこぼさない（to に無いなら to=Identity とみなす）
    for (const auto& [bone, fromSrtq] : localposefrom) {
        if (blendedlocalpose.find(bone) != blendedlocalpose.end()) continue; // 既に処理済み
        const SRTQ& toSrtq = SRTQ();

        SRTQ blended{};
        blended.pos = Vector3::Lerp(fromSrtq.pos, toSrtq.pos, rate);
        blended.scale = Vector3::Lerp(fromSrtq.scale, toSrtq.scale, rate);
        blended.quat = Quaternion::Slerp(fromSrtq.quat, toSrtq.quat, rate);

        blendedlocalpose.emplace(bone, blended);
    }
}

void CAnimationMeshBlender::UpdateBlended(BoneCombMatrix& bonecombarray, double timeSeconds)
{
    for (auto& [name, bone] : m_BoneDictionary) {
        bone.AnimationMatrix = bone.BaseMatrix;
    }

    // 1) Aローカル姿勢マップを構築
    std::unordered_map<std::string, SRTQ> localposefrom;
    std::unordered_map<std::string, SRTQ> localposeto;

    if (m_fromblendstate.animatiodata != nullptr) {
        BuildLocalPoseMap(m_fromblendstate.animatiodata, timeSeconds, localposefrom);
    }

    if (m_toblendstate.animatiodata != nullptr) {
        BuildLocalPoseMap(m_toblendstate.animatiodata, timeSeconds, localposeto);
    }

    // ブレンドしたローカルポーズを生成
    std::unordered_map<std::string, SRTQ> blendedlocalpose;
    BlendLocalPose(localposefrom, localposeto, m_blendrate, blendedlocalpose);

    // 2)　グローバルポーズを生成する
    for (auto& [bonename, srtq] : blendedlocalpose) {
        // ノード名からボーン辞書を使ってassimpのボーン情報を取得
        auto boneIt = m_BoneDictionary.find(bonename);
        if (boneIt == m_BoneDictionary.end()) continue;
        BONE* bone = &boneIt->second;

        Matrix4x4 scalemtx = Matrix4x4::CreateScale(srtq.scale);
        Matrix4x4 rotmtx = Matrix4x4::CreateFromQuaternion(srtq.quat);
        Matrix4x4 transmtx = Matrix4x4::CreateTranslation(srtq.pos);

        bone->AnimationMatrix = scalemtx * rotmtx * transmtx;
    }

    // ボーンコンビネーション行列をすべて再帰を使用して更新する
    UpdateBoneMatrix(&m_AssimpNodeNameTree, Matrix4x4::Identity);
    ApplyBoneAttachments();
    WriteBoneCombMatrices(bonecombarray);
}

void CAnimationMeshBlender::CaptureLocalPose(std::unordered_map<std::string, SRTQ>& pose) const
{
    pose.clear();
    for (const auto& [name, bone] : m_BoneDictionary)
    {
        SRTQ local;
        Matrix4x4 matrix = bone.AnimationMatrix;
        matrix.Decompose(local.scale, local.quat, local.pos);
        pose.emplace(name, local);
    }
}

void CAnimationMeshBlender::UpdateFromPose(BoneCombMatrix& output,
    const std::unordered_map<std::string, SRTQ>& fromPose,
    const aiAnimation* target, double targetTime, bool loop,
    bool removeRootMotion, float weight)
{
    SetCurrentAnimation(target);
    CAnimationMesh::Update(output, targetTime, loop, removeRootMotion);
    for (auto& [name, bone] : m_BoneDictionary)
    {
        auto it = fromPose.find(name);
        if (it == fromPose.end()) continue;
        SRTQ to;
        bone.AnimationMatrix.Decompose(to.scale, to.quat, to.pos);
        const SRTQ& from = it->second;
        bone.AnimationMatrix =
            Matrix4x4::CreateScale(Vector3::Lerp(from.scale, to.scale, weight)) *
            Matrix4x4::CreateFromQuaternion(Quaternion::Slerp(from.quat, to.quat, weight)) *
            Matrix4x4::CreateTranslation(Vector3::Lerp(from.pos, to.pos, weight));
    }
    UpdateBoneMatrix(&m_AssimpNodeNameTree, Matrix4x4::Identity);
    ApplyBoneAttachments();
    WriteBoneCombMatrices(output);
}