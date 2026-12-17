/** @file
 * @brief （概要）旧フィールドの遠距離雑魚敵。敵の生成・移動・攻撃の既存処理を保持する。
 */
#include "RangedMinion.h"
#include	"../../system/core/RandomEngine.h"
#include "../../gameplay/characters/Player.h"

RangedMinion::RangedMinion(IScene* scene) : enemy(scene)
{
}

void RangedMinion::init()
{
    enemy::init();

    m_maxHP = 300;
    m_hp = m_maxHP;

    // HPBarをレンジミニオンのHPに合わせる
    GetHPBar()->SetMaxHP(m_maxHP);
    GetHPBar()->SetHP(m_hp);

    m_attackRange = 100.0f;

    RandomEngine rnd;

    float angle = static_cast<float>(rnd.uniformReal(0.0, PI * 2.0));

    float radius = 50.0f;
    m_goalOffset.x += cosf(angle) * radius;
    m_goalOffset.z += sinf(angle) * radius;
}

void RangedMinion::update(uint64_t delta)
{
    // 基本の敵処理（移動・回避など）
    enemy::update(delta);

    // 死んでいたら何もしない
    if (IsDead())
    {
        return;
    }

    if (m_player == nullptr)
    {
        return;
    }

    // 攻撃タイマー更新
    float dt = delta / 1000000.0f;
    if (m_attackTimer > 0.0f)
    {
        m_attackTimer -= dt;
    }

    // Attack状態以外は何もしない
    if (m_state != EnemyState::Attack)
    {
        return;
    }

    // クールタイム中
    if (m_attackTimer > 0.0f)
    {
        return;
    }

    // 攻撃要求
    m_attackRequest = true;
    m_attackTimer = m_attackInterval;
}