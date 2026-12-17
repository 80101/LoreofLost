/** @file
 * @brief （概要）旧フィールドのネクサス建造物の初期化と描画。対戦の勝敗判定とは別。
 */
#include "Nexus.h"
#include "../../system/scene/SceneManager.h"

Nexus::Nexus(IScene* scene) : Structure(scene)
{

}

void Nexus::init()
{
    Structure::init();


    m_srt.pos = Vector3(0.0f, 0.0f, 0.0f);
    m_srt.rot = Vector3(0.0f, 0.0f, 0.0f);
    m_srt.scale = Vector3(1.0f, 1.0f, 1.0f);

    // HP設定
    m_maxHP = 850;
    m_hp = m_maxHP;

    // HPバーに反映
    GetHPBar()->SetMaxHP(m_maxHP);
    GetHPBar()->SetHP(m_hp);
}

void Nexus::update(uint64_t delta)
{
    m_srt.rot.y -= 0.01f;

    Structure::update(delta);

    Vector3 hpBarPos = m_srt.pos;

    // 建造物の頭上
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
