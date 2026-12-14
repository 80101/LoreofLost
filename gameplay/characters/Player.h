/** @file
 * @brief （概要）プレイヤーの移動・追跡・通常攻撃の準備から発射要求までの状態管理。
 */
#pragma once

#include	<cstdint>
#include	"../objects/GameObject.h"
#include	"../../system/scene/IScene.h"
#include	"../../system/core/CommonTypes.h"	
#include	"Enemy.h"
#include "../objects/DamageTarget.h"
#include <vector>
#include "../battle/SpacingSuccessBonus.h"

class player : public gameobject {
	//	
	/* 旧移動パラメータの参照用記録。現在の移動には直下の公開値を使用する。
	static constexpr float VALUE_MOVE_MODEL = 2.0f;				// 移動量
	static constexpr float VALUE_ROTATE_MODEL = PI * 0.02f;		// 回転量
	static constexpr float RATE_ROTATE_MODEL = 0.4f;			// 回転割合	
	static constexpr float RATE_MOVE_MODEL = 0.2f;					// 移動減衰割合
	*/
	// debug用
public:
	/** @details （詳細）1.7と0.002は旧方式の1更新分の移動量・回転角、0.2は旧方式の補間率。対戦の移動速度は別の秒基準設定であり、ここを変更しても同じ役割にはならない。 */
	inline static float VALUE_MOVE_MODEL = 1.7f;				// 移動量
	inline static float VALUE_ROTATE_MODEL = PI * 0.002f;		// 回転量
	inline static float RATE_ROTATE_MODEL = 0.2f;				// 回転割合	
	inline static float RATE_MOVE_MODEL = 0.2f;					// 移動減衰割合

public:
	
	// 所属シーンは参照のみ保持する。シーンの所有権は取得しない。
	player(IScene* scene) :gameobject(scene) {}

	void update(uint64_t delta) override;
	void draw(uint64_t delta) override;
	void init() override;
	void dispose() override;

	Vector3 getVel() const {
		return m_move;
	}

	Vector3 getPos() const {
		return m_srt.pos;
	}

	void SetDestination(const Vector3& pos); // プレイヤーの右クリックによる移動
	void StopDestination(const Vector3& pos); // プレイヤー移動停止

	// 通常攻撃（右クリック）
	void StartAttack(DamageTarget* target); // 攻撃開始
	void ClearAttackTarget(); // 対象のみ解除し、発射済みの攻撃と後隙は維持
	bool IsTargetInAttackRange(const DamageTarget* target) const;
	uint64_t GetAttackSequence() const; // 攻撃開始ごとに増加する識別番号
	DamageTarget* GetAttackTarget() const;
	int GetAttackResourceGeneration() const { return m_attackResourceGeneration; }
	float GetAttackReleaseOffset() const { return m_attackReleaseOffset; }
	/** @brief （概要）通常攻撃の発射要求が保留されているかを返す。攻撃開始の可否は判定しない。
     * @details （詳細）発射側が要求を処理した後にClearAttackRequestで消費する。 */
    bool IsAttackRequest() const;
	void ClearAttackRequest();
	SpacingSuccessBonus& SuccessBonus() {return m_successBonus;} ///< @brief （概要）通常対戦だけで付与するボーナスの窓口。
	const SpacingSuccessBonus& SuccessBonus() const {return m_successBonus;}
	/** @brief （概要）矢が実際に生成された時だけ高速反撃の権利を消費する。 */
	void ConsumeSuccessAttack() {m_successBonus.Consume(m_attackRequestBonusGeneration);}
	/** @brief （概要）通常攻撃が準備中、または発射確定後の段階にあるかを返す。後隙は含まない。 */
    bool IsAttackWindup() const;
	bool IsAttackRecovery() const;
	bool IsMoving() const;
	/** @brief （概要）現在の攻撃段階の残り時間とクールダウンの大きい方を秒で返す。状態は変更しない。 */
    float GetAttackRecoveryTimeRemaining() const;
	/** @brief （概要）通常攻撃の次の開始までの待ち時間を返す。 */
	float GetSpacingAttackCooldown() const { return m_attackCooldownTimer; }
	/** @brief （概要）現在の通常攻撃開始時に確定した周期を返す。 */
	float GetSpacingAttackCycle() const { return m_currentAttackCooldown; }
	/** @brief （概要）XZ平面での通常攻撃射程をワールド単位で返す。 */
	float GetAttackRange() const;
	void StopAttack();            // 攻撃中止

	// 通常攻撃：アタックムーブ（Aキー＋左クリック）

	void SetPath(const std::vector<Vector3>& path); // 経路を受け取る

	void Damage(const int& damage);
	void ConfigureSpacingMatch(int hp, float attackRange, float attackCycle);
	void ResetSpacingMatch(const SRT& start, int hp, float attackRange, float attackCycle);
	void SetSpacingMovementSpeed(float speed);
	void SetSpacingAttackCycle(float attackCycle);
	void SetSpacingAttackPhaseRatios(float prepare, float commit, float recovery);
	float GetAttackDrawDuration() const { return m_activePrepareDuration + m_activeCommitDuration; }
	float GetAttackRecoilDuration() const { return m_activeRecoveryDuration; }
	bool IsAttackCommitted() const;
	float GetAttackDrawProgress() const;
	float GetAttackRecoilProgress() const;
	DamageTarget* GetAttackRequestTarget() const { return m_attackRequestTarget; }
	// A committed shot keeps its target even if the next attack/move order changes.
	DamageTarget* GetActiveAttackTargetForDisplay() const
	{
		return IsAttackCommitted() ? m_committedAttackTarget : m_attackTarget;
	}
	void SetSpacingAttackRange(float attackRange);
	void SetSpacingMaxHP(int hp);
	void SetSpacingActionLock(bool locked);
	void SetGameplayInputBlocked(bool blocked) { m_gameplayInputBlocked = blocked; }
	void SetFacingDirection(const Vector3& direction);

	// 死亡
	bool IsDead() const;

	// スタン
	void Stun(float time);
	bool IsStun() const;

	// 操作可能か
	bool CanControl() const;

	// リスポーン
	void Respawn(const Vector3& pos);

	void SetLocalBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs) { m_localBS = bs; }   // ローカルBS設定
	const GM31::GE::Collision::BoundingSphere&GetLocalBoundingSphere() const   { return m_localBS;}  // ローカルBS取得

	void SetWorldBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs) { m_worldBS = bs; }   // ワールドBS設定
	const GM31::GE::Collision::BoundingSphere&GetWorldBoundingSphere() const   { return m_worldBS; } // ワールドBS取得

	// 現在HP取得
	int GetHP() const
	{
		return m_hp;
	}

	// 最大HP取得
	int GetMaxHP() const
	{
		return m_maxHP;
	}
    /** @brief （概要）生存中のHPだけ回復し、最大HPを超えない。
     * @param amount （引数）回復するHP。0以下なら変更しない。死亡からの復活には使わない。 */
    void Heal(int amount) { if(m_hp>0 && amount>0) m_hp+=(std::min)(amount,(std::max)(0,m_maxHP-m_hp)); }

	// スタック数取得

private:
	int m_attackResourceGeneration = 0;
	float m_attackReleaseOffset = 0.0f;
	enum class AttackPhase { Ready, Windup, Committed, Recovery };

	Vector3 m_move{0,0,0};				// 移動量
	Vector3 m_destrot{0,0,0};			// 目標姿勢

	Vector3 m_destination; // 目標地点
	bool m_isMove = false; // 移動しているか 

	float m_attackRange = 150.0f;       // 射程範囲

	// 攻撃速度
	float m_initialAttackCooldown = 0.8f; // 初期クールダウン

	float m_currentAttackCooldown = m_initialAttackCooldown; // 今回の攻撃開始時に確定した後隙
	float m_attackCooldownTimer = 0.0f;    // 次の攻撃までの時間
	AttackPhase m_attackPhase = AttackPhase::Ready;
	float m_attackPhaseTimer = 0.0f;
	float m_attackPrepareDuration = 0.12f;
	float m_attackCommitDuration = 0.08f;
	float m_attackRecoveryDuration = 0.20f;
	float m_attackPrepareRatio = 0.30f;
	float m_attackCommitRatio = 0.20f;
	float m_attackRecoveryRatio = 0.50f;
	float m_activePrepareDuration = 0.12f;
	float m_activeCommitDuration = 0.08f;
	float m_activeRecoveryDuration = 0.20f;
	DamageTarget* m_attackRequestTarget = nullptr;
	DamageTarget* m_committedAttackTarget = nullptr;
	uint64_t m_attackSequence = 0;
	SpacingSuccessBonus m_successBonus;
	uint64_t m_attackBonusGeneration=0; ///< @brief （概要）攻撃開始時に固定した権利番号。キャンセルしても未消費。
	uint64_t m_attackRequestBonusGeneration=0; ///< @brief （概要）発射要求に紐付く権利。長い更新内で次の攻撃が始まっても取り違えない。

	// 攻撃速度スタック


	// 連続攻撃維持

	// 通常攻撃（右クリック）
	DamageTarget* m_attackTarget = nullptr;     // クリックしたターゲット
	bool  m_attackChasingTarget = false; // 攻撃のための移動中か
	bool  m_requestAttack = false;
	bool m_spacingActionLocked = false;
	bool m_gameplayInputBlocked = false;
	bool m_spacingMatchMode = false;
	float m_spacingMovementSpeed = 245.0f;

	// 通常攻撃：アタックムーブ（Aキー＋左クリック）

	// 経路探索
	std::vector<Vector3> m_path;
	int m_pathIndex = 0;

	int m_hp = 100; // HP
	int m_maxHP = 100;

	GM31::GE::Collision::BoundingSphere m_localBS; // ローカルBS
	GM31::GE::Collision::BoundingSphere m_worldBS; // ワールドBS

	// 死亡
	bool m_dead = false;

	// スタン
	bool m_stun = false;
	float m_stunTimer = 0.0f;
};
