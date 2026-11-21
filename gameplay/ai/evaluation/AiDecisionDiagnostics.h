/** @file
 * @brief （概要）AI判断時の入力・候補評価・選択理由を記録する診断データ。
 */
#pragma once
#include "../AiUtility.h"
#include "../../../settings/ArenaMapSettings.h"
#include "../../../system/core/CommonTypes.h"
#include <array>
#include <cstdint>

/** @brief （概要）現行AIと並行して判断材料・行動候補を観察する。採点や操作指示は行わない。 */
namespace AiDecisionDiagnostics
{
	/** @brief （概要）次の採点工程へ渡す、目的と手段を区別した具体的な候補。 */
	enum class Action { AutoResource, ApproachResource, QResource, QBoth, AttackPlayer, GuardResource, Retreat, QPlayer, Count };
	/** @brief （概要）すぐ開始可能・移動や待機が必要・成立しない、の区別。 */
	enum class Status { Ready, Waiting, Rejected };
	/** @brief （概要）実行できない、または開始を待つ理由。 */
	enum Reason : uint32_t
	{
		None = 0, NoResource = 1 << 0, Preview = 1 << 1, StaleResource = 1 << 2,
		OutOfRange = 1 << 3, AlreadyInRange = 1 << 4, Cooldown = 1 << 5,
		ActionLocked = 1 << 6, NoBothLine = 1 << 7, InvalidGoal = 1 << 8, Dead = 1 << 9
	};
	/** @brief （概要）同じ瞬間の判断材料。相手情報はWallSceneで観測遅延を反映してから渡す。 */
	struct Input
	{
		AiUtility::Context observed; ///< @brief （概要）現行AIにも渡す共通の観測情報。
		ArenaMapSettings map; ///< @brief （概要）この試合で確定した陣地境界。
		Vector3 self = Vector3::Zero, player = Vector3::Zero, resource = Vector3::Zero; ///< @brief （概要）AIの現在位置と観測した相手・資源位置。
		Vector3 qResourceDirection = Vector3::UnitX, qBothDirection = Vector3::UnitX; ///< @brief （概要）判定確認済みのQ射線。
		float time = 0, observationAge = 0, resourceSpawnSeconds = 0; ///< @brief （概要）試合時刻・観測の古さ・資源出現までの秒数。
		float autoReleaseSeconds = 0, playerReleaseSeconds = 0, autoSpeed = 1; ///< @brief （概要）発射までの準備＋確定時間と通常矢の速度。
		float qWindupSeconds = 0, qRecoverySeconds = 0, qCooldownSeconds = 0, qSpeed = 1; ///< @brief （概要）実際のQ設定に従う各時間と弾速。
		float playerQCooldownSeconds = 0, playerQWindupSeconds = 0; ///< @brief （概要）観測遅延を適用した相手のQ待ち時間とため残り時間。
		float qResourceFlightDistance = 0, qBothFlightDistance = 0; ///< @brief （概要）各射線で資源へ最初に接触するまでの距離。
		float lockRemainingSeconds = 0; ///< @brief （概要）現在進行中の動作が入力を解放するまでの推定時間。
		float bodyRadius = 1, minZ = -210, maxZ = 210; ///< @brief （概要）目的地のマップ内判定に使う体半径と奥行き。
		float territorySecondsLeft = -1; ///< @brief （概要）陣地ダメージまでの残秒。-1は危険陣地外。
		float territoryGraceSeconds = 3, territoryIntervalSeconds = 1; ///< @brief （概要）新たに侵入した場合の猶予と継続ダメージの間隔。
		float playerAttackCycle = 1, qReuseSeconds = 4; ///< @brief （概要）反撃回数とQ消費の見積もりに使う実際の周期。
		int autoDamage = 1, qDamage = 1, territoryDamage = 1; ///< @brief （概要）行動の利益・損失をHP単位で見積もるダメージ。
		bool territoryPenaltyEnabled = false; ///< @brief （概要）この試合で陣地ダメージを使うか。
		int observedGeneration = 0, currentGeneration = 0; ///< @brief （概要）観測時・現在の資源識別番号。
		bool currentResourceActive = false, locked = false, territoryDanger = false, qThreat = false; ///< @brief （概要）実行対象の有効性・動作固定・緊急条件。
		bool qPlayerLine = false; ///< @brief （概要）観測した相手にQが接触する射線があるか。
	};
	/** @brief （概要）候補を実行するとした場合の目標。工程1～3ではこの内容を実行へ渡さない。 */
	struct Candidate
	{
		Action action = Action::Retreat; ///< @brief （概要）候補の種類。取得候補の対象は資源、攻撃候補の対象は相手。
		Status status = Status::Ready; ///< @brief （概要）現在の物理条件による成立状態。AIの好みは含まない。
		uint32_t reasons = None; ///< @brief （概要）候補外または待機となる理由を複数保持する。
		Vector3 destination = Vector3::Zero, direction = Vector3::Zero; ///< @brief （概要）仮の移動先または射撃方向。
		int resourceGeneration = -1; ///< @brief （概要）対象資源の識別番号。無関係な候補は-1。
		float approachSeconds = 0, waitSeconds = 0, releaseSeconds = 0, flightSeconds = 0; ///< @brief （概要）所要時間の内訳。移動と待ち時間は重ねて進む見積もり。
		float completionSeconds = 0, exposureSeconds = 0; ///< @brief （概要）完了までの見積もりと反撃を受け得る時間。
		bool resourceTarget = false, bothTargets = false, retaliationRisk = false; ///< @brief （概要）対象の種類と簡易的な反撃警告。
		bool goalWalkable = true, directPath = true; ///< @brief （概要）WallSceneで確認する目的地と直線経路。迂回経路は未評価。
	};
	using Candidates = std::array<Candidate, static_cast<std::size_t>(Action::Count)>;

	/** @brief （概要）倍率に依存せず、成立条件と所要時間を整理する。
	 * @param input （引数）一つの観測時点に固定した判断材料。
	 * @return （戻り値）具体的な八候補。点数や新しい勝者は決めない。
	 */
	Candidates Build(const Input& input);
	/** @brief （概要）診断表示専用の五つの固定場面を作る。
	 * @param index （引数）0～4の場面番号。
	 * @return （戻り値）ゲーム本体の位置・設定を書き換えない固定入力。
	 */
	Input Scenario(int index);
	/** @brief （概要）表示する行動名。 @param action （引数）候補種別。 @return （戻り値）日本語の行動名。 */
	const char* Name(Action action);
	/** @brief （概要）理由を表示用に変換する。 @param reason （引数）単一の理由。 @return （戻り値）日本語の説明。 */
	const char* ReasonText(Reason reason);
	/** @brief （概要）現行AIだけが候補を除外した理由を説明する。
	 * @param state （引数）現行AIが候補外にした状態。
	 * @param input （引数）現行AIが実際に採点した入力。
	 * @return （戻り値）物理条件・性格別の固定条件による除外理由。
	 */
	const char* LegacyReason(AiStateMachine::State state, const Input& input);
}
