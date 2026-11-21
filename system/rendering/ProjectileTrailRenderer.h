/** @file
 * @brief （概要）飛翔体の軌跡を描くバッファと描画処理。
 */
#pragma once

#include <cstdint>
#include <deque>
#include <vector>
#include <wrl/client.h>
#include "../core/CommonTypes.h"
#include "Renderer.h"

/** @brief （概要）通常攻撃の矢の陣営色と、飛行後に残る軌道を描画する。
 *  @details （詳細）矢の移動や当たり判定には触れず、描画用の短い位置履歴だけを保持する。
 */
class ProjectileTrailRenderer
{
public:
	/** @brief （概要）矢専用シェーダーと色設定用バッファを準備する。
	 *  @return （戻り値）描画準備に成功した場合はtrue。
	 */
	bool Initialize();

	/** @brief （概要）前フレームからの時間だけ、軌道の古さを進める。
	 *  @param deltaSeconds （引数）経過した秒数。
	 */
	void Advance(float deltaSeconds);

	/** @brief （概要）矢の通過位置を軌道の履歴へ追加する。
	 *  @param order （引数）試合中に矢ごとに割り当てられる識別番号。
	 *  @param previous （引数）移動前の位置。
	 *  @param current （引数）移動後の位置。
	 *  @param fromPlayer （引数）プレイヤーが撃った矢ならtrue。
	 */
	void Track(uint64_t order, const Vector3& previous, const Vector3& current, bool fromPlayer);

	/** @brief （概要）保持中の軌道を半透明の帯として描画する。 */
	void Draw();

	/** @brief （概要）通常攻撃の矢を陣営色で描くシェーダーを設定する。
	 *  @param fromPlayer （引数）プレイヤー側の矢ならtrue。
	 */
	void SetArrowTint(bool fromPlayer);

	/** @brief （概要）指定した陣営色の光を矢の周囲へ描く状態にする。
	 *  @param fromPlayer （引数）プレイヤー側の矢ならtrue。
	 *  @param opacity （引数）加算する光の強さを0～1で指定する。
	 */
	void SetArrowGlow(bool fromPlayer, float opacity);

	/** @brief （概要）Qの矢を氷色または炎色で描く設定にする。
	 *  @param fromPlayer （引数）プレイヤー側のQならtrue。
	 */
	void SetQArrowTint(bool fromPlayer);

	/** @brief （概要）Qの矢の周囲へ氷または炎の色の光を描く設定にする。
	 *  @param fromPlayer （引数）プレイヤー側のQならtrue。
	 *  @param opacity （引数）光の強さを0～1で指定する。
	 */
	void SetQArrowGlow(bool fromPlayer, float opacity);

	/** @brief （概要）再戦時に前の試合の軌道を消す。 */
	void Clear();

private:
	struct TrailPoint
	{
		/** @brief （概要）矢が通過したワールド座標。 */
		Vector3 position = Vector3::Zero;
		/** @brief （概要）この位置を記録してから経過した秒数。 */
		float age = 0.0f;
	};
	struct Trail
	{
		/** @brief （概要）この軌道を作る矢の識別番号。 */
		uint64_t order = 0;
		/** @brief （概要）青と赤のどちらの色を使うかを表す陣営情報。 */
		bool fromPlayer = true;
		/** @brief （概要）矢が通過した位置を古い順に保持する。 */
		std::deque<TrailPoint> points;
		float sampleElapsed=0; ///< @brief （概要）固定間隔の次の記録までに蓄積した秒数。
		bool hasHead=false; ///< @brief （概要）最後の点が、そのフレームだけの矢先端か。
	};

	/** @brief （概要）矢の色と発光設定をピクセルシェーダーへ渡す。
	 *  @param fromPlayer （引数）プレイヤー側の矢ならtrue。
	 *  @param glow （引数）発光色だけで描く場合はtrue。
	 *  @param opacity （引数）発光部分の透明度。
	 */
	void UploadTint(bool fromPlayer, bool qArrow, bool glow, float opacity);

	/** @brief （概要）矢の色をピクセルシェーダーへ渡す定数バッファ。 */
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_tintBuffer;
	/** @brief （概要）現在表示している矢の軌道一覧。 */
	std::vector<Trail> m_trails;
	/** @brief （概要）シェーダーと色バッファの準備が完了したか。 */
	bool m_initialized = false;
	/** @brief （概要）各軌道点を表示する時間。 */
	static constexpr float kTrailLifetime = 0.16f;
	/** @brief （概要）矢1本につき記録する軌道位置の上限。 */
	static constexpr std::size_t kMaxTrailPoints = 16;
	static constexpr float kSampleInterval=1.0f/65.0f; ///< @brief （概要）軌道はFPSによらず同じ時間間隔で記録する。
	float m_frameSeconds=0; ///< @brief （概要）Advanceで受け取った経過時間。軌道記録の時間基準。
};
