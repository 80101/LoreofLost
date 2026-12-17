/** @file
 * @brief （概要）旧フィールドのタワー建造物。新しい対戦ステージの壁とは別。
 */
#include "Tower.h"

Tower::Tower(IScene* scene) : Structure(scene)
{

}

void Tower::init()
{
    Structure::init();


    m_srt.pos = Vector3(0.0f, 0.0f, 0.0f);
    m_srt.rot = Vector3(0.0f, 0.0f, 0.0f);
    m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);

    // HP設定
    m_maxHP = 550;
    m_hp = m_maxHP;

    // HPバーに反映
    GetHPBar()->SetMaxHP(m_maxHP);
    GetHPBar()->SetHP(m_hp);
}

void Tower::update(uint64_t delta)
{
    Structure::update(delta);

    Vector3 hpBarPos = m_srt.pos;

    // 建造物の頭上
    hpBarPos.y += 120.0f;

    GetHPBar()->SetPosition(hpBarPos);
}

void Tower::draw(uint64_t delta)
{
    Structure::draw(delta);
}

void Tower::dispose()
{
    Structure::dispose();
}

void Tower::OnDestroy()
{

}