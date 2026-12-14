/** @file
 * @brief （概要）敵の移動・経路追従・通常攻撃と被ダメージの基底動作。
 */
#pragma once

#include	<cstdint>
#include	"../objects/GameObject.h"
#include	"../../system/scene/IScene.h"
#include	"../../system/core/CommonTypes.h"	
#include "../../system/collision/Collision.h"
#include "../objects/DamageTarget.h"
#include "../../ui/world/HPBar.h"

class player;

enum class EnemyState
{
	Idle,
	Chase,
	Attack,
	Return,
};

class enemy : public gameobject, public DamageTarget {
	static constexpr float VALUE_MOVE_MODEL = 2.0f;				// 移動量
	static constexpr float VALUE_ROTATE_MODEL = PI * 0.02f;		// 回転量
	static constexpr float RATE_ROTATE_MODEL = 0.4f;			// 回転割合	
	static constexpr float RATE_MOVE_MODEL = 0.2f;					// 移動減衰割合
public:
	
	// 所属シーンは参照のみ保持する。シーンの所有権は取得しない。
	enemy(IScene* scene) :gameobject(scene), m_hpBar(scene) {}

	virtual void update(uint64_t delta) override;
	virtual void draw(uint64_t delta) override;
	virtual void init() override;
	void ResetMatchState(const SRT& start);
	virtual void dispose() override;

	const GM31::GE::Collision::BoundingSphere& GetWorldBoundingSphere() const override; // 本来のBSを取得
	GM31::GE::Collision::BoundingSphere GetPickBoundingSphere() const; // 　マウスとの重なり判定用BSを取得

	void Damage(int damage) override;
	void Kill(); // 削除フラグをtrue
	bool IsDead() const override; // 削除フラグ取得

	void SetLocalBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs); // ローカルBSを設定
	const GM31::GE::Collision::BoundingSphere& GetLocalBoundingSphere() const;  // ローカルBSを取得
	void SetWorldBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs); // ワールドBSを取得

	Vector3 getPos() const override {
		return m_srt.pos;
	}

	SRT getSRT() const override;

	// HP取得
	int GetHP() const
	{
		return m_hp;
	}

	int GetMaxHP() const
	{
		return m_maxHP; 
	}
    /** @brief （概要）生存中だけ指定HPを回復し、最大HPで止める。
     * @param amount （引数）回復HP。負値や死亡には適用しない。 */
    void Heal(int amount) { if(m_hp>0 && amount>0) {m_hp+=(std::min)(amount,(std::max)(0,m_maxHP-m_hp));m_hpBar.SetHP(m_hp);} }

	// HPバーへの参照取得
	HPBar* GetHPBar()
	{
		return &m_hpBar;
	}

	// モデルの名前取得
	virtual const char* GetModelName() const
	{
		return "car001.x";
	}

	// プレイヤーを設定
	void SetPlayer(player* player)
	{
		m_player = player;
	}

	// 移動経路を設定
	void SetPath(const std::vector<Vector3>& path);

	// 経路の再設定か
	bool NeedRepath() const
	{
		return m_repathTimer <= 0.0f;
	}

	// 再設定までの時間設定
	void ResetRepathTimer()
	{
		m_repathTimer = m_repathInterval;
	}

	// 視界範囲を取得
	float GetViewRange() const
	{
		return m_viewRange;
	}

	// 経路を取得（経路描画）
	const std::vector<Vector3>& GetPath() const
	{
		return m_path;
	}

	// 持ち場設定
	void SetHomePosition(const Vector3& pos)
	{
		m_homePosition = pos;
	}

	// 持ち場取得
	const Vector3& GetHomePosition() const
	{
		return m_homePosition;
	}

	// 状態取得
	EnemyState GetState() const
	{
		return m_state;
	}

	// 射程取得
	float GetAttackRange() const
	{
		return m_attackRange;
	}

	// 再配置中か
	virtual bool IsRepositioning() const
	{
		return false;
	}

	// 再配置経路を最後まで辿ったか
	bool HasPath() const
	{
		return !m_path.empty();
	}

	// Attack中でも移動可能か
	virtual bool CanMoveWhileAttacking() const
	{
		return false;
	}

	virtual bool IsAttackRecoveryActive() const
	{
		return false;
	}

	virtual bool IsMovementLocked() const
	{
		return false;
	}

	// 視界外でも追跡を続ける状態か 
	virtual bool IsEnragedChasing() const 
	{ 
		return false; 
	}

	// プレイヤーのHPが低いとき追撃を続けるか
	virtual bool IsExecuteChasing() const
	{
		return false;
	}

	// 帰還開始時に呼ばれる
	virtual void OnStartReturn()
	{

	}

	// 帰還完了時に呼ばれる
	virtual void OnEndReturn()
	{

	}

	// 強制帰還中か
	virtual bool IsForcedReturn() const
	{
		return false;
	}

	// 白いアウトライン開始
	void StartHitFlash()
	{
		m_hitFlashActive = true;
		m_hitFlashTimer = 0.0f;
	}
	// 白いアウトラインが出てるか
	bool IsHitFlashActive() const
	{
		return m_hitFlashActive;
	}
	// 白いアウトラインの幅取得
	float GetHitFlashOutlineWidth() const
	{
		return m_hitFlashOutlineWidth;
	}

	// マウスカーソルの重なりを設定
	void SetMouseHover(bool value)
	{
		m_mouseHover = value;
	}
	// マウスカーソルが重なってるか
	bool IsMouseHover() const
	{
		return m_mouseHover;
	}
	// マウスカーソルが重なった時のアウトラインの幅取得
	float GetMouseHoverOutlineWidth() const
	{
		return m_mouseHoverOutlineWidth;
	}

	// クリックされたら開始
	void StartSelected()
	{
		m_selected = true;
		m_selectedTimer = 0.0f;
	}
	// クリックされてるか
	void UpdateSelectedOutline(float dt)
	{
		if (!m_selected) return;
		m_selectedTimer += dt;
		if (m_selectedTimer >= m_selectedDuration) m_selected = false;
	}
	bool IsSelected() const
	{
		return m_selected;
	}
	// クリックされた時のアウトラインの幅取得
	float GetSelectedOutlineWidth() const
	{
		return m_selectedOutlineWidth;
	}
	// 現在のアウトラインの太さを取得 徐々に細くする
	float GetCurrentSelectedOutlineWidth() const;

	// 攻撃を受けた時のノックバック演出
	void StartHitReaction(const Vector3& attackDirection, const float& ReactionDistance);

private:
	Vector3 m_move{0,0,0};				// 移動量
	Vector3 m_destrot{0,0,0};			// 目標姿勢

	GM31::GE::Collision::BoundingSphere m_localBS; // ローカルのBS
	GM31::GE::Collision::BoundingSphere m_worldBS; // ワールドのBS

	// HPバー
	HPBar m_hpBar;

protected:
	// HP
	int m_hp = 100;
	int m_maxHP = 100;

	player* m_player = nullptr;

	float m_viewRange = 150.0f;
	float m_moveSpeed = 1.5f;
	float m_attackRange = 100.0f;

	EnemyState m_state = EnemyState::Idle; 

	// ChaseからAttackへ切り替えるまでの反応時間
	// 0.3秒間、攻撃射程内にいるとAttackへ遷移する
	float m_attackReactionTimer = 0.0f;

	// ReturnからChaseへ切り替えるまでの反応時間
	float m_returnReactionTimer = 0.0f;

	// 見失ってから待つ時間
	float m_lostTargetTime = 3.0f;
	// タイマー
	float m_lostTargetTimer = 0.0f;

	// 経路探索
	std::vector<Vector3> m_path;
	int m_pathIndex = 0;

	// 再経路探索までの時間
	float m_repathTimer = 0.0f;
	float m_repathInterval = 1.0f;

	// 持ち場
	Vector3 m_homePosition;

	// 持ち場から離れたら帰還
	float m_returnDistance = 200.0f;

	// 攻撃ヒット時の白いアウトライン用
	bool m_hitFlashActive = false;
	float m_hitFlashTimer = 0.0f; // 経過時間
	float m_hitFlashDuration = 0.19f; // 時間
	float m_hitFlashOutlineWidth = 0.8f; // ラインの太さ

	// 攻撃を受けた時のノックバック演出
	bool m_hitReactionActive = false;
	float m_hitReactionTimer = 0.0f;
	float m_hitReactionDuration = 0.12f;
	float m_hitReactionDistance = 3.0f;

	Vector3 m_hitReactionStartPos{ 0, 0, 0 };
	Vector3 m_hitReactionDirection{ 0, 0, 0 };

	// マウスカーソルが重なってる時の赤いアウトライン用
	bool m_mouseHover = false;
	float m_mouseHoverOutlineWidth = 0.8f; // ラインの太さ

	// 直にクリックされた時の太い赤いアウトライン用
	bool m_selected = false;
	float m_selectedTimer = 0.0f; // 経過時間
	float m_selectedDuration = 0.45f; // 時間
	float m_selectedOutlineWidth = 3.5f; // クリック直後の太さ

	// 攻撃へ移るまでの反応時間を取得
	// 通常の敵は0秒、ボスは派生クラスで上書きする
	virtual float GetAttackReactionDelay() const
	{
		return 0.0f;
	}

	// 帰還中にプレイヤーを発見してから、再追跡するまでの反応時間
	// 通常の敵は0秒、ボスは派生クラスで上書きする
	virtual float GetReturnReactionDelay() const
	{
		return 0.0f;
	}
};
