/** @file
 * @brief （概要）比較・検証用の候補行動選択と制御。
 */
#pragma once
#include "AiSituationEvaluator.h"
#include "AiPersonalitySelector.h"

/** @brief （概要）共通評価で選んだ目的を、ゲーム側への操作指示へ変換する。
 * @details （詳細）採点・アニメーション・当たり判定は担当しない。確定動作の保護と再判断のタイミングを管理する。
 */
class AiCandidateController
{
public:
	/** @brief （概要）ゲーム側で確認した動作状態。準備中だけは危険時に取り消せる。 */
	struct Motion
	{
		bool preparing = false, committed = false, qBusy = false; ///< @brief （概要）通常攻撃前・攻撃確定・Qのため／硬直。
		bool canAuto = false, canQ = false; ///< @brief （概要）実際の攻撃処理が新しい攻撃を受け付けるか。
	};
	/** @brief （概要）このフレームにゲーム側へ渡す指示。発射そのものは既存の攻撃処理で行う。 */
	struct Command
	{
		Vector3 destination = Vector3::Zero, direction = Vector3::Zero; ///< @brief （概要）移動先と、Q開始時に固定する射撃方向。
		int candidateIndex = -1, resourceGeneration = -1; ///< @brief （概要）維持している候補と、その対象資源の番号。
		bool attackPlayer = false, attackResource = false, startQ = false; ///< @brief （概要）一つの候補から発行する排他的な攻撃指示。
		bool cancelPreparation = false, protectedMotion = false, reevaluated = false; ///< @brief （概要）準備の中止・確定動作の保護・再判断の有無。
		const char* reason = ""; ///< @brief （概要）診断画面へ表示する判断理由。文字列リテラルを参照する。
	};
	/** @brief （概要）再戦・制御方式の変更時に判断履歴だけを消す。HPや攻撃待ち時間は変更しない。 */
	void Reset();
	/** @brief （概要）設定変更後の次の安全なタイミングで再判断する。確定動作や準備の保護は解除しない。 */
	void RequestReconsideration() { m_remaining = 0; }
	/** @brief （概要）次の通常判断までの残り秒数を診断表示へ渡す。
	 * @return （戻り値）緊急時や確定動作中は0。それ以外は候補維持の残り秒数。
	 */
	float GetDecisionRemaining() const { return m_remaining; }
	/** @brief （概要）候補を実行するか維持するか、緊急回避するかを決める。
	 * @param input （引数）観測遅延を適用した判断材料と現在の資源の有効性。
	 * @param candidates （引数）歩行可能性を検査した候補。
	 * @param evaluation （引数）個性倍率を使わない共通評価。
	 * @param motion （引数）実際の動作段階と攻撃の受付状態。
	 * @param emergencyGoal （引数）壁・陣地・相手射程を考慮した緊急避難先。
	 * @param dt （引数）経過秒数。
	 * @param holdSeconds （引数）通常の候補を維持する秒数。危険や対象消失は維持を打ち切る。
	 * @param personality （引数）個性の選択結果。nullptrなら従来の共通評価だけで選ぶ。
	 * @return （戻り値）既存の移動・攻撃・Q処理へ渡す操作指示。
	 */
	Command Update(const AiDecisionDiagnostics::Input& input,
		const AiDecisionDiagnostics::Candidates& candidates, const AiSituationEvaluator::Result& evaluation,
		const Motion& motion, const Vector3& emergencyGoal, float dt, float holdSeconds,
		const AiPersonalitySelector::Result* personality = nullptr);

private:
	int m_selected = -1, m_generation = -1, m_hp = -1; ///< @brief （概要）維持中の候補・資源番号・前回の自分のHP。
	float m_remaining = 0; ///< @brief （概要）通常判断までの残り時間。
	bool m_wasBusy = false, m_wasEmergency = false, m_wasLethal = false; ///< @brief （概要）動作終了や危険の変化を検出する前回値。
};
