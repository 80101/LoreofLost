/** @file
 * @brief （概要）シーンをまたいで保持する対戦相手・結果・練習・探索進行。
 */
#pragma once
#include "FieldCampaignState.h"
/** @brief （概要）シーンをまたいで共有する値と練習履歴の所有者。
 * @details （詳細）シーンやGPU素材を所有せず、シーン変更や破棄によって値を初期化しない。 */
class GameSession {
public:
	/** @brief （概要）戦闘オブジェクトを破棄した後もリザルトで表示する確定済みの対戦結果。 */
	struct BattleResult
	{
		int enemyType=0; ///< @brief （概要）実際に戦った個性。0は追撃、1は資源、2は迎撃。
		bool playerWon=false; ///< @brief （概要）プレイヤーが勝利したか。
		bool resourceVictory=false; ///< @brief （概要）資源5個による決着か。
		int playerHp=0,enemyHp=0,maxHp=500; ///< @brief （概要）決着時の両者のHPと最大HP。
		int playerResources=0,enemyResources=0; ///< @brief （概要）決着時の資源数。
		int playerDamage=0,enemyDamage=0; ///< @brief （概要）対戦中に与えたダメージ。
	};
	/** @brief （概要）リザルトへの受け渡しに使う値だけの記録を返す。 */
	static BattleResult& Result() { static BattleResult result; return result; }
	/** @brief （概要）対戦相手の選択だけを保持し、保存済みのAI倍率とは独立させる。 */
	struct BattleOpponent
	{
		int type=-1; ///< @brief （概要）抽選済みの個性。負値なら従来の対戦設定を使用する。
		bool openSelection=false; ///< @brief （概要）リザルトからタイトルの敵選択を直接開く予約。
	};
	/** @brief （概要）同じ敵との再戦にも利用する対戦相手の記録を取得する。 */
	static BattleOpponent& Opponent() { static BattleOpponent opponent; return opponent; }
	/** @brief （概要）練習の起動予約と初回案内の選択済み状態。本番の個性・倍率は変更しない。 */
	struct PracticeSession {bool requested=false,offered=false;};
	/** @brief （概要）初回案内の保存値を一度だけ読み込む。
	 * @return （戻り値）練習予約と初回案内の状態。 */
	static PracticeSession& Practice();
	/** @brief （概要）初回の練習案内を選択済みとして保存する。再練習の入口は残す。 */
	static void MarkPracticeOffered();
	/** @brief （概要）シーンを作り直しても残る探索の進行状態を取得する。 */
	static FieldCampaignState& Campaign() { static FieldCampaignState state; return state; }
};
