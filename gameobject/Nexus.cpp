#include "Nexus.h"
#include "../system/scenemanager.h"

Nexus::Nexus(IScene* scene) : Structure(scene)
{

}

void Nexus::init()
{
    Structure::init();


    m_srt.pos = Vector3(0.0f, 0.0f, 0.0f);
    m_srt.rot = Vector3(0.0f, 0.0f, 0.0f);
    m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);

    // HPÝ’è
    m_maxHP = 850;
    m_hp = m_maxHP;

    // HPƒo[‚É”½‰f
    GetHPBar()->SetMaxHP(m_maxHP);
    GetHPBar()->SetHP(m_hp);
}

void Nexus::update(uint64_t delta)
{
    m_srt.rot.y -= 0.01f;

    Structure::update(delta);

    Vector3 hpBarPos = m_srt.pos;

    // Œš‘¢•¨‚Ì“ªã
    hpBarPos.y += 70.0f;

    GetHPBar()->SetPosition(hpBarPos);
}

void Nexus::draw(uint64_t delta)
{
    Structure::draw(delta);
}

void Nexus::dispose()
{
    Structure::dispose();
}

void Nexus::OnDestroy()
{
    SceneManager::GetMouseCursor()->SetCursorType(MouseCursor::CursorType::Normal);
    SceneManager::SetCurrentScene("ResultScene");
}
