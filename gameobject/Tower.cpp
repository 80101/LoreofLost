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

    // HPÝ’è
    m_maxHP = 550;
    m_hp = m_maxHP;

    // HPƒo[‚É”½‰f
    GetHPBar()->SetMaxHP(m_maxHP);
    GetHPBar()->SetHP(m_hp);
}

void Tower::update(uint64_t delta)
{
    Structure::update(delta);

    Vector3 hpBarPos = m_srt.pos;

    // Œš‘¢•¨‚Ì“ªã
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