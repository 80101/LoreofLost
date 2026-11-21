/** @file
 * @brief （概要）AIの行動状態と判断の切替。
 */
#pragma once

/**
 * @brief （概要）敵AIの行動状態と緊急遷移を管理するクラス。
 * @details （詳細）緊急条件をContextにまとめて受け取り、必要なら通常行動より優先する。
 * 通常行動はAiUtilityが採点し、選んだ候補をこのクラスへ渡す。
 * 通常攻撃の準備・発射・硬直など、攻撃モーションの進行状態はこのクラスでは管理しない。
 */
class AiStateMachine
{
public:
	/**
	 * @brief （概要）敵AIが現在目指している行動を表す状態。
	 * @details （詳細）ここでの状態は行動の目的。攻撃モーションの進行段階とは別のもの。
	 */
	enum class State
	{
		Attack,   ///< @brief （概要）プレイヤーを攻撃する。
		Retreat,  ///< @brief （概要）危険を避けるため自陣側へ戻る。
		Resource, ///< @brief （概要）資源の取得、または出現位置の確保を目指す。
		Defend,   ///< @brief （概要）自陣付近で相手を迎え撃つ。
		Poke,     ///< @brief （概要）Qの牽制攻撃を行う。
		ContestResource, ///< @brief （概要）資源の近くで待ち、相手の取得を妨害する。
		Dodge     ///< @brief （概要）プレイヤーのQを避ける。
	};

	/**
	 * @brief （概要）緊急遷移の判断に必要な状況。
	 * @details （詳細）通常時の候補比較はAiUtilityが行い、ここでは緊急条件を扱う。
	 */
	struct Context
	{
		bool territoryDanger = false; ///< @brief （概要）敵陣の滞在ダメージが帰還時間より先に迫っている。
		bool pokeThreatensEnemy = false; ///< @brief （概要）プレイヤーの予告中QがAIに当たりそう。
	};

	/**
	 * @brief （概要）状態を選んだ理由を表すID。
	 * @details （詳細）WallSceneはこのIDを画面表示用の日本語メッセージに変換する。
	 */
	enum class RuleId
	{
		QThreat, ///< @brief （概要）プレイヤーのQを回避する条件。
		TerritoryDanger, ///< @brief （概要）陣地ダメージを避けて帰還する条件。
		UtilityChoice ///< @brief （概要）緊急条件がなく、Utility AIが選んだ状態を採用する。
	};

	/**
	 * @brief （概要）状態機械が決めた今回の判断結果。
	 */
	struct Decision
	{
		State state = State::Defend; ///< @brief （概要）次に使う行動状態。
		RuleId rule = RuleId::UtilityChoice; ///< @brief （概要）状態を選んだ条件のID。
		bool startPoke = false; ///< @brief （概要）この判断と同時にQを開始する場合true。
	};

	/**
	 * @brief （概要）緊急条件と通常行動候補から、次のAI状態を決める。
	 * @param[in] context （入力）現在の緊急条件。
	 * @param[in] utilityChoice （入力）Utility AIが最も高く評価した通常行動。
	 * @return （戻り値）選ばれた状態、選択理由、Qを開始するかどうか。
	 * @details （詳細）緊急遷移は通常行動の点数より優先する。
	 */
	Decision Evaluate(const Context& context, State utilityChoice) const;

	/** @brief （概要）現在の行動状態を返す。 @return （戻り値）現在の状態。 */
	State GetState() const { return m_state; }
	/** @brief （概要）現在の行動状態を設定する。 @param[in] state （入力）設定する状態。 */
	void SetState(State state) { m_state = state; }

private:
	State m_state = State::Defend; ///< @brief （概要）AIが現在目指している行動状態。
};
