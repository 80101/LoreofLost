#include "BossEnemy.h"
#include "player.h"
#include	"../system/Randomengine.h"

BossEnemy::BossEnemy(IScene* scene) : enemy(scene)
{
}

void BossEnemy::init()
{
	enemy::init();

	m_maxHP = 1000;
	m_hp = m_maxHP;

	m_attackRange = 130.0f;

	m_viewRange = 160.0f;

	m_moveSpeed = 2.0f;

	// 視界外になってから追跡を続ける時間
	m_lostTargetTime = 0.5f;

	// 持ち場から離れたら帰還
	m_returnDistance = 20.0f;

	// HPBarをBossのHPに合わせる
	GetHPBar()->SetMaxHP(m_maxHP);
	GetHPBar()->SetHP(m_hp);
}

void BossEnemy::update(uint64_t delta)
{
	float dt = delta / 1000000.0f;

	// 死亡中
	if (m_dead)
	{
		m_respawnTimer -= dt;

		if (m_respawnTimer <= 0.0f)
		{
			m_dead = false;
			m_hp = m_maxHP;

			setPosition(m_spawnPosition);

			m_attackTimer = 0.0f;

			m_state = EnemyState::Idle;
		}

		return;
	}

	// ムキになって追跡する時間を減らす 
	if (m_enragedChaseTimer > 0.0f) 
	{ 
		m_enragedChaseTimer -= dt; 

		if (m_enragedChaseTimer < 0.0f) 
		{ 
			m_enragedChaseTimer = 0.0f; 
		} 
	}

	// プレイヤーが瀕死になった後の追撃時間を減らす
	if (m_executeChaseTimer > 0.0f)
	{
		m_executeChaseTimer -= dt;

		if (m_executeChaseTimer < 0.0f)
		{
			m_executeChaseTimer = 0.0f;
		}
	}

	// プレイヤーが視界内にいて、HPが半分以下なら追撃開始
	if (!m_executeChaseStarted &&
		m_player != nullptr)
	{
		Vector3 playerPos = m_player->getPos();
		Vector3 bossPos = getPos();

		Vector3 dir = playerPos - bossPos;
		float distance = dir.Length();

		if (distance <= m_viewRange &&
			m_player->GetHP() <= m_player->GetMaxHP() * 0.5f)
		{
			m_executeChaseStarted = true;
			m_executeChaseTimer = m_executeChaseTime;
		}
	}

	// 自分のHPが20%未満になったら帰還開始
	if (m_hp < m_maxHP * 0.2f &&
		m_state != EnemyState::Return)
	{
		m_forcedReturn = true;

		m_state = EnemyState::Return;
		m_repathTimer = 0.0f;

		OnStartReturn();
	}


	// enemy共通処理
	enemy::update(delta);

	// 帰還中ならHP回復
	if (m_state == EnemyState::Return)
	{
		m_healAccumulator += m_healHP * dt;

		int healAmount = static_cast<int>(m_healAccumulator);

		if (healAmount > 0)
		{
			m_hp += healAmount;
			m_healAccumulator -= healAmount;
		}

		if (m_hp > m_maxHP)
		{
			m_hp = m_maxHP;
		}

		// HPBarに反映
		GetHPBar()->SetHP(m_hp);
	}

	// ミニオン召喚
	if (m_firstSpawn)
	{
		m_firstSpawnTimer -= dt;

		if (m_firstSpawnTimer <= 0.0f)
		{
			m_spawnMinionRequest = true;

			m_firstSpawn = false;

			m_spawnMinionTimer =
				m_spawnMinionInterval;
		}
	}
	else
	{
		m_spawnMinionTimer -= dt;

		if (m_spawnMinionTimer <= 0.0f)
		{
			m_spawnMinionRequest = true;

			m_spawnMinionTimer = m_spawnMinionInterval;
		}
	}

	// 攻撃
	if (m_state == EnemyState::Attack)
	{
		// 攻撃タイマーは常に減らす
		if (m_attackTimer > 0.0f)
		{
			m_attackTimer -= dt;

			if (m_attackTimer < 0.0f)
			{
				m_attackTimer = 0.0f;
			}
		}

		// 射程内なら攻撃判定
		//if (m_state == EnemyState::Attack)
		//{
			Vector3 playerPos = m_player->getPos();
			Vector3 bossPos = getPos();

			Vector3 toPlayer = playerPos - bossPos;
			toPlayer.y = 0.0f;

			float distance = toPlayer.Length();

			// タイマーが0かつ射程内なら即攻撃
			if (m_attackTimer <= 0.0f &&
				distance <= m_attackRange)
			{
				m_attackRequest = true;

				// 攻撃したときだけタイマーをリセット
				m_attackTimer = m_attackInterval;
			}
		//}
	}

	if (m_state == EnemyState::Chase)
	{
		// 攻撃タイマーは常に減らす
		if (m_attackTimer > 0.0f)
		{
			m_attackTimer -= dt;

			if (m_attackTimer < 0.0f)
			{
				m_attackTimer = 0.0f;
			}
		}
	}
}

void BossEnemy::Damage(int damage)
{
	if (m_dead) 
	{
		return; 
	} 
	
	m_hp -= damage; 

	// ダメージを受けたので「ムキになって追う」 
	RandomEngine rnd; 

	m_enragedChaseTimer = static_cast<float>( rnd.uniformReal( m_enragedChaseMin, m_enragedChaseMax ) ); 

	if (m_hp <= 0) 
	{ 
		m_hp = 0;

		m_dead = true; 

		m_respawnTimer = m_respawnTime; 
	} 

	// HPBarに反映 
	GetHPBar()->SetHP(m_hp); 
}