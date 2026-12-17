/** @file
 * @brief （概要）フィールドの進行から現在の目標と対象を選び、表示・調整・保存へ接続する。
 */
#include "../../scene/FieldScene.h"
#include "../../gameplay/session/GameSession.h"
#include "../../Application.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>

void FieldScene::UpdateObjectiveHud(float dt)
{
    using Goal=FieldObjectiveHud::Goal;
    const auto& campaign=GameSession::Campaign();
    const Goal goal=FieldObjectiveHud::SelectGoal(campaign);
    Vector3 anchor{};
    /** @details （詳細）守備敵は移動中の現在位置を追い、建造物はその上端を指す。HPバーと重ならないよう、バーより上を投影する。 */
    if (goal==Goal::TowerGuardian || goal==Goal::NexusGuardian)
    {
        const size_t index=goal==Goal::TowerGuardian ? 0 : 1;
        anchor=m_guardians[index]+Vector3(0,m_bodyHeight+m_characterBarHeight+m_characterBarSizeY*0.5f,0);
    }
    else if (goal==Goal::Tower || goal==Goal::Nexus)
    {
        const size_t index=goal==Goal::Tower ? 0 : 1;
        const float modelHeight=index==0 ? kTowerModelHeight : kNexusModelHeight;
        anchor=m_structures[index]+Vector3(0,modelHeight+m_structureBarHeight+m_structureBarSizeY*0.5f,0);
    }
    const bool visible=m_mapReady && m_firstImpactTime<0 && m_encounterHold<0 && m_encounterFade<0 &&
        m_returnFade<=0 && !campaign.encounterPending;
    m_objectiveHud.Update(dt,goal,anchor,m_camera.GetViewMatrix()*m_camera.GetProjMatrix(),
        Vector2(static_cast<float>(Application::GetWidth()),static_cast<float>(Application::GetHeight())),visible);
}

void FieldScene::DrawObjectiveHud()
{
    Vector2 miniMin{},miniMax{};
    if (m_showMiniMap) GetMiniMapRect(miniMin,miniMax);
    /** @details （詳細）すでに読み込んでいるミニマップの金枠を使い、HUD用に同じ素材を再ロードしない。 */
    m_objectiveHud.Draw(m_miniMapTextures[1].GetShaderResourceView(),m_objectiveArrowTexture.GetShaderResourceView(),miniMin,miniMax);
}
