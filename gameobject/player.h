#pragma once

#include	<cstdint>
#include	"gameobject.h"
#include	"../system/IScene.h"
#include	"../system/commontypes.h"	
#include	"enemy.h"
#include "DamageTarget.h"
#include <vector>
#include "AttackSpeedEffect.h"

class player : public gameobject {
	//	
	/* 本来のコード
	static constexpr float VALUE_MOVE_MODEL = 2.0f;				// 移動量
	static constexpr float VALUE_ROTATE_MODEL = PI * 0.02f;		// 回転量
	static constexpr float RATE_ROTATE_MODEL = 0.4f;			// 回転割合	
	static constexpr float RATE_MOVE_MODEL = 0.2f;					// 移動減衰割合
	*/
	// debug用
public:
	inline static float VALUE_MOVE_MODEL = 1.7f;				// 移動量
	inline static float VALUE_ROTATE_MODEL = PI * 0.002f;		// 回転量
	inline static float RATE_ROTATE_MODEL = 0.2f;				// 回転割合	
	inline static float RATE_MOVE_MODEL = 0.2f;					// 移動減衰割合

public:
	
	// ISceneのポインタを受け取るコンストラクタを追加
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
	DamageTarget* GetAttackTarget() const;  // ターゲット取得
	bool IsAttackRequest() const; // 攻撃可能状態判定取得
	void ClearAttackRequest();
	void TriggerAttack(float remainingWindupSeconds = 0.0f);
	void CompleteAttackWindup();
	bool IsAttackWindup() const;
	bool IsAttackRecovery() const;
	bool IsMoving() const;
	float GetAttackAnimationSpeed() const;
	float GetAttackRecoveryTimeRemaining() const;    // 攻撃終了後呼び出し 攻撃可能状態をfalse
	float GetAttackRange() const; // 射程範囲取得
	void StopAttack();            // 攻撃中止

	// 通常攻撃：アタックムーブ（Aキー＋左クリック）
	void StartAttackMove(const Vector3& pos); // アタックムーブ開始
	bool IsAttackMoveMode() const;            // アタックムーブフラグ取得
	Vector3 GetAttackMoveDestination() const; // Aキー＋左クリックした地点した座標取得
	void CancelAttackMoveOrder(); // 移動指示のみ解除し、現在の攻撃は維持
	void ForcedStopAttackMove();              // 強制的にアタックムーブを全て止める

	void AddRange(const float& range); // レンジ加算

	void SetPath(const std::vector<Vector3>& path); // 経路を受け取る

	void Damage(const int& damage); // ダメージ受ける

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

	// スタック数取得
	int GetAttackSpeedStack() const
	{
		return m_attackSpeedStack;
	}

	// スタックが一つでもあるか
	bool IsAttackSpeedUp() const
	{
		return m_attackSpeedStack > 0;
	}

private:
	enum class AttackPhase { Ready, Windup, Recovery };

	Vector3 m_move{0,0,0};				// 移動量
	Vector3 m_destrot{0,0,0};			// 目標姿勢

	Vector3 m_destination; // 目標地点
	bool m_isMove = false; // 移動しているか 

	float m_attackRange = 150.0f;       // 射程範囲

	// 攻撃速度
	float m_attackCooldown = 0.0f;        // 現在の攻撃間隔
	float m_initialAttackCooldown = 0.8f; // 初期クールダウン
	float m_maxAttackCooldown = 0.5f;      // 最大攻撃速度時の攻撃間隔

	float m_currentAttackCooldown = m_initialAttackCooldown; // 今回の攻撃開始時に確定した後隙
	float m_attackCooldownTimer = 0.0f;    // 次の攻撃までの時間
	AttackPhase m_attackPhase = AttackPhase::Ready;
	float m_attackPhaseTimer = 0.0f;
	uint64_t m_attackSequence = 0;
	bool m_attackIssuedDuringWindup = false;

	// 攻撃速度スタック
	int m_attackSpeedStack = 0;
	static constexpr int MAX_ATTACKSPEED_STACK = 5;


	// 連続攻撃維持
	float m_attackSpeedTimer = 0.0f;      // 攻撃速度アップ状態の残り時間
	float m_attackSpeedDuration = 2.0f;   // この時間以内に攻撃すれば継続

	AttackSpeedEffect m_attackSpeedEffect;

	// 通常攻撃（右クリック）
	DamageTarget* m_attackTarget = nullptr;     // クリックしたターゲット
	bool  m_attackChasingTarget = false; // 攻撃のための移動中か
	bool  m_requestAttack = false;       // 攻撃可能状態

	// 通常攻撃：アタックムーブ（Aキー＋左クリック）
	bool m_attackMoveMode = false; // アタックムーブ中
	Vector3 m_attackMoveDestination; // Aキー＋左クリックした地点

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
