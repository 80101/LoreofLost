/** @file
 * @brief （概要）改良型AIの追加評価。通常判断と緊急対応の接続は呼び出し側が担当する。
 */
#pragma once

#include "AiUtility.h"

/**
 * @brief （概要）改良型AIに、攻撃交換と資源争奪の状況評価を加える。
 * @details （詳細）既存AIの点数には触れず、改良型が使う追加評価だけを計算する。
 */
class AiTacticalEvaluator
{
public:
	/** @brief （概要）改良型AIが短期的な損得を見積もるための情報。 */
	struct Context
	{
		float enemyMoveSpeed = 1.0f; ///< @brief （概要）AIの移動速度。
		float playerMoveSpeed = 1.0f; ///< @brief （概要）プレイヤーの移動速度。
		float projectileSpeed = 1.0f; ///< @brief （概要）通常攻撃の弾速。
		float enemyPrepareSeconds = 0.0f; ///< @brief （概要）AIの通常攻撃が発射確定するまでの時間。
		float playerPrepareSeconds = 0.0f; ///< @brief （概要）プレイヤーの通常攻撃が発射確定するまでの時間。
		bool playerTargetsResource = false; ///< @brief （概要）プレイヤーが資源への攻撃を指示している。
		bool territoryPenaltyEnabled = false; ///< @brief （概要）敵陣へ入った時のダメージが有効。
	};

	/**
	 * @brief （概要）改良型AIの評価点へ戦術的な加点・減点を適用する。
	 * @param[in] utility （入力）基本評価に使った状況。
	 * @param[in] tactical （入力）攻撃時間や資源狙いなどの追加情報。
	 * @param[in,out] result （入出力）候補点数。各候補へ追加点を加え、最高点を選び直す。
	 * @param[in] weights （入力）改良型AIに設定された候補別の倍率。
	 */
	static void Apply(const AiUtility::Context& utility, const Context& tactical,
		AiUtility::Result& result, const AiUtility::Weights& weights);
};
