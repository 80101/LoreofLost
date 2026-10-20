#pragma once
#include <memory>
#include <array>
#include <cstdint>
#include <string>
#include "../system/SceneClassFactory.h"
#include "../system/IScene.h"
#include "../system/C3DShape.h"
#include "../system/Camera.h"
#include "../system/collision.h"
#include "../gameobject/player.h"
#include "../gameobject/field.h"
#include "../gameobject/wall.h"
#include "../gameobject/enemy.h"
#include "../gameobject/projectile.h"
#include "../gameobject/rangeindicator.h"
#include "../gameobject/MoveIndicator.h"
#include "../gameobject/Tower.h"
#include "../gameobject/Nexus.h"
#include "../gameobject/RangedMinion.h"
#include "../gameobject/BossEnemy.h"
#include "../gameobject/EnemyProjectile.h"
#include "../gameobject/BossProjectile.h"
#include "../gameobject/HPBar.h"
#include "../gameobject/MouseCursor.h"
#include "../gameobject/MiniMap.h"
#include "../gameobject/HUD.h"
#include "../gameobject/HitStop.h"
#include "../gameobject/CameraShake.h"
#include "../gameobject/DamageNumber.h"
#include "../gameobject/ParticleManager.h"
#include "../system/MapCollision.h"
#include "../system/NavigationGrid.h"
#include "../system/AStar.h"
#include "../system/Sound.h"
#include "../system/CAnimationData.h"
#include "../system/CAnimationMeshBlender.h"
#include "../system/CAnimationObject.h"
#include "../system/CStaticMesh.h"
#include "../system/CStaticMeshRenderer.h"
#include "../system/transform.h"
#include "../system/CRenderTarget.h"
#include "../system/CPostProcess.h"
#include <vector>

class WallScene : public IScene 
{
public:
	static constexpr int ENEMYMAX = 50;
	static constexpr int MAX_MINIONS = 5;

	explicit WallScene();
	void update(uint64_t deltatime) override;
	void draw(uint64_t deltatime) override;
	void init() override;
	void dispose() override;

	player* getplayer() {
		return m_player.get();
	}

	void DebugPlayerSRT();
	void DebugStructures();

	Vector3 GetMouseWorldPos(); // マウス(スクリーン座標)からワールド座標を求める

	//void CreateProjectile(); // プレイヤー攻撃生成その１：プレイヤーの位置に生成、動かない
	void CreateProjectile(DamageTarget* target); // プレイヤー攻撃生成その２：敵をクリック出来てたら敵への追尾
	int CalculateAttackDamage(const float& distance, const float& attackRange); // 距離に応じてダメージ加算 / AttackImpactLevel決定
	void CreateEnemyProjectile(const Vector3& startPos, const Vector3& targetPos, float speed, bool stun); // 敵攻撃生成 プレイヤーの方向に発射 追尾はしない
	void CreateBossProjectile(const Vector3& startPos, const Vector3& targetPos, float speed, bool stun);  // ボス敵攻撃生成 プレイヤーの方向に発射 少し追
	void SpawnMinions(BossEnemy* boss); // ボスの回りにミニオン召喚 座標を決定
	void CreateRangedMinion(const Vector3& pos); // 指定の座標にミニオン召喚
	int GetAliveRangedMinionCount() const; // 生きてるミニオンを数える

	GM31::GE::Collision::Ray GetMouseRay(); // // スクリーン座標からワールド空間のレイを生成
	enemy* PickEnemy(); // 敵がマウスと重なってるか判定
	Structure* PickStructure(); // 建造物がマウスと重なってるか判定
	DamageTarget* PickTarget(); // 攻撃可能オブジェクトがマウスと重なってるか判定

	DamageTarget* FindAttackMoveTarget(); // アタックムーブ中の射程内の敵検索

	void MovePlayerWithPath(const Vector3& goal); // A*経路探索でプレイヤー移動
	std::vector<Vector3> SmoothPath(const std::vector<Vector3>& path, const float& radius); // 移動経路をスムーズに
	void MoveEnemyWithPath(enemy* e); // A*経路探索でエネミー移動

	Vector3 ResolveMoveGoal(const Vector3& clickPos); // ゴールノードが壁の中にある時

	bool IsTowerAlive() const; // タワーが残ってるか調べる

	void DebugDrawOption(); // imgui描画ON/OFF描画切り替え
	void DebugPlayerModelSettings();
	void ApplyArcherModelScale();
	bool LoadPlayerModelSettings();
	bool SavePlayerModelSettings() const;

	void DebugParticleRenderTarget(); // パーティクル用レンダーターゲットをImgUIに描画
	void DebugBloomRenderTarget(); // パーティクルにブルームを掛けたレンダーターゲットを描画

	// マウスカーソルを取得
	void SetMouseCursor(MouseCursor* cursor) override
	{
		m_mouseCursor = cursor;
	}

	// プレイヤー攻撃の強さ設定
	void SetAttackImpactLevel(const AttackImpactLevel& level)
	{
		m_attackImpactLevel = level;
	}

	// プレイヤー攻撃の強さ取得
	AttackImpactLevel GetAttackImpactLevel() const
	{
		return m_attackImpactLevel;
	}

private:
	Camera m_camera;										// 固定カメラ
	std::array<std::unique_ptr<Segment>,3> m_segments;		// ローカル軸表示用線分

	std::unique_ptr<field>m_background; // 背景

	CAnimationData m_archerAnimationData;
	CAnimationMeshBlender m_archerMesh;
	CAnimationObject m_archerAnimation;
	SRT m_archerSrt{};
	bool m_archerReady = false;
	const aiAnimation* m_archerIdleAnimation = nullptr;
	const aiAnimation* m_archerRunAnimation = nullptr;
	const aiAnimation* m_archerAttackAnimation = nullptr;
	const aiAnimation* m_archerRecoilAnimation = nullptr;
	enum class ArcherAnimationState { None, Idle, Run, Attack, Recoil };
	ArcherAnimationState m_archerAnimationState = ArcherAnimationState::None;
	uint64_t m_archerAttackSequence = 0;
	float m_archerGroundOffset = 0.0f;
	float m_archerModelBaseScale = 1.0f;
	float m_archerModelMinY = 0.0f;
	float m_archerScaleMultiplier = 1.0f;
	Vector3 m_playerProjectileSpawnOffset = Vector3::Zero;
	float m_attackSpawnTiming = 0.65f;
	std::string m_playerModelSettingsStatus;
	void UpdateArcherAnimation(float dt);
	void UpdatePlayerAttackMove();
	void OrderPlayerAttack(DamageTarget* target);

	std::unique_ptr<player>	m_player;						//	プレイヤ
	std::unique_ptr<Rangeindicator> m_rangeIndicator;       // 射程範囲オブジェクト
	std::unique_ptr<MoveIndicator> m_moveIndicator;         // クリック位置オブジェクト

	std::vector<std::unique_ptr<enemy>> m_enemies; // 敵

	std::vector<std::unique_ptr<projectile>> m_projectiles; // プレイヤーが飛ばす攻撃
	std::vector<std::unique_ptr<EnemyProjectile>> m_enemyProjectiles; // 敵が飛ばす攻撃

	std::vector < std::unique_ptr<Structure>> m_structures; // 建造物

	std::unique_ptr<HPBar> m_playerHPBar; // プレイヤーのHPバー

	GM31::GE::Collision::BoundingSphere m_rangedMinionLocalBS; // レンジミニオンのローカルBS

	MouseCursor* m_mouseCursor = nullptr; // マウスカーソル

	MiniMap m_minimap; // ミニマップ
	bool m_isMiniMapCameraDragging = false; // ミニマップをクリックしたか

	HUD m_HUD; // HUD


	// ダメージフィードバック
	HitStop m_hitStop;         // ヒットストップ
	CameraShake m_cameraShake; // カメラシェイク
	std::vector<std::unique_ptr<DamageNumber>> m_damageNumbers; // ダメージ数字


	ParticleManager m_particleManager; // パーティクル
	CRenderTarget m_particleRenderTarget; // パーティクル用レンダーターゲット
	CRenderTarget m_blurHorizontalRenderTarget; // ブラー横用
	CRenderTarget m_blurVerticalRenderTarget; // ブラー縦用
	CPostProcess m_postProcess; // パーティクルにブラーを掛けたあとに保存するレンダーターゲット

	CRenderTarget m_sceneRenderTarget; // シーン全体を保存するレンダーターゲット

	AttackImpactLevel m_attackImpactLevel = AttackImpactLevel::Small; // プレイヤー攻撃の強さ

	bool m_FirstUpdate = true; // ゲームの最初のアップデート

	bool m_attackMoveReady = true; // オートアタック可能

	bool m_showAttackRange = false; // 射程の表示

	bool m_hasAttackPath = false; // 攻撃のためにパスを作成したか
	Vector3 m_lastAttackTargetPos; // クリックした敵の位置

	enemy* m_hoverEnemy = nullptr; // マウスが敵と重なってるかを判定
	Structure* m_hoverStructure = nullptr; // マウスが建造物と重なってるかを判定

	MapCollision m_floorCollision;
	MapCollision m_wallCollision;

	NavigationGrid m_navigationGrid;
	AStar          m_playerAstar;
	AStar          m_enemyAster;
	std::vector<Vector3> m_smoothPath;
	
	Node* m_startNode = nullptr;
	Node* m_goalNode = nullptr;

	bool  m_playerIsRespawn = false; // リスポーンか
	float m_playerRespawnTime = 5.0f; // リスポーン待ち時間
	float m_playerRespawnTimer = 0.0f; // リスポーンタイマー
	Vector3 m_playerRespawnPos = Vector3(-440.0f, 0.0f, -590.0f); // リスポーン地点

	Sound m_sound; // サウンド


	// imgui描画切り替え
	bool m_drawFloorCollision = false; // 床コリジョンマップ
	bool m_drawWallCollision = false;  // 壁コリジョンマップ
	bool m_drawNavigationGrid = false;  // 地形グリッド
	bool m_drawPlayerNavigationGrid = false; // プレイヤーA*全般
	bool m_drawEnemyNavigationGrid = false;  // 敵A*
	bool m_drawPlayerBS = false;       // プレイヤーの当たり判定
	bool m_drawPlayerAttackBC = false;  // プレイヤーの攻撃の当たり判定
	bool m_drawEnemyBS = false;         // 敵の当たり判定
	bool m_drawStructureBS = false;     // 建造物の当たり判定
	bool m_drawMouseHit = false;        // マウスと地面の当たる場所
	bool m_drawRangedMinionRange = false; // 敵の射程
	bool m_drawEnemyView = false;       // 敵の視界範囲


	bool m_drawHitEnemyAttack = false; // 敵の攻撃がプレイヤーに当たった時

};

REGISTER_CLASS(WallScene)
