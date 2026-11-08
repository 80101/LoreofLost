/** @file AiStateMachine.cpp （ファイル）緊急条件と通常行動の遷移を実装する。 */
#include "AiStateMachine.h"

namespace
{
	using Context = AiStateMachine::Context;
	using RuleId = AiStateMachine::RuleId;
	using State = AiStateMachine::State;

	/** @brief （概要）Qの予告線が迫り、今すぐ回避する必要があるかを判定する。 */
	bool QThreat(const Context& c) { return c.pokeThreatensEnemy && !c.territoryDanger; }

	/** @brief （概要）陣地ダメージが迫り、今すぐ帰還する必要があるかを判定する。 */
	bool TerritoryDanger(const Context& c) { return c.territoryDanger; }

	/**
	 * @brief （概要）一つの緊急遷移条件。
	 * @details （詳細）条件が成立したら、Utility AIの点数に関係なく遷移先を採用する。
	 */
	struct TransitionRule
	{
		bool (*condition)(const Context&); ///< @brief （概要）成立したらtrueを返す関数。
		State next; ///< @brief （概要）緊急時の遷移先。
		RuleId reason; ///< @brief （概要）遷移理由のID。
	};

	/**
	 * @brief （概要）緊急遷移を優先順位順に並べた表。
	 * @details （詳細）上から最初に成立した条件を採用する。
	 * 陣地ダメージが迫る時はQ回避より帰還を優先する。
	 */
	constexpr TransitionRule kEmergencyTransitions[] =
	{
		{ QThreat, State::Dodge, RuleId::QThreat },
		{ TerritoryDanger, State::Retreat, RuleId::TerritoryDanger }
	};
}

/**
 * @brief （概要）緊急条件を調べ、なければUtility AIの選択を採用する。
 * @param[in] context （入力）観測した緊急条件。
 * @param[in] utilityChoice （入力）通常行動で最も点数が高かった状態。
 * @return （戻り値）次の状態と、その状態を選んだ理由。
 */
AiStateMachine::Decision AiStateMachine::Evaluate(const Context& context, State utilityChoice) const
{
	// 緊急条件を優先順位順に確認する。成立した時点で通常行動の評価結果より優先して返す。
	for (const TransitionRule& transition : kEmergencyTransitions)
	{
		if (transition.condition(context))
			return { transition.next, transition.reason, false };
	}
	// 緊急条件が一つも成立しなかった場合は、Utility AIが選んだ最高得点の行動へ遷移する。
	return { utilityChoice, RuleId::UtilityChoice, utilityChoice == State::Poke };
}
