/** @file
 * @brief （概要）モデルとアニメーションの共有素材。シーン固有の再生状態とは分けて保持する。
 */
#pragma once

#include "../animation/CAnimationData.h"
#include "../animation/CAnimationMeshBlender.h"
#include <string>

/** @brief （概要）シーン切り替え後も弓使いのモデルとモーション素材を保持する。
 * @details （詳細）描画用モデルは姿勢を更新するため、メインスレッドで一体ずつ使用する。
 * 再生時刻と補間の状態は各CAnimationObjectが個別に持つ。 */
class SharedCharacterAssets final
{
public:
    /** @brief （概要）共有素材の管理者を取得し、まだなければ作成する。 */
    static SharedCharacterAssets& Instance();
    /** @brief （概要）参照するシーンを破棄した後、描画装置の終了前に素材を解放する。 */
    static void Release();
    /** @brief （概要）弓使いモデルを初回だけ読み込み、共有する描画用モデルを返す。 */
    CAnimationMeshBlender& ArcherMesh();
    /** @brief （概要）モーションをファイルパス単位で読み込み、同じ素材を再利用する。
     * @param path （引数） モーションのファイルパス。
     * @return （戻り値）再生するモーション。読み込み失敗時はnullptr。
     * @details （詳細）返すポインタは共有素材が所有する。Release後は使用できない。 */
    const aiAnimation* Animation(const char* path);

private:
    CAnimationData m_animations; ///< @brief （概要）Assimpの読み込み元を保持し、モーション参照を有効に保つ。
    CAnimationMeshBlender m_archer; ///< @brief （概要）シーン間で順番に使用するモデルと描画資源。
    bool m_meshLoaded = false; ///< @brief （概要）モデルを読み込み済みか。
};
