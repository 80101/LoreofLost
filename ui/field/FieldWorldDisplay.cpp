/** @file
 * @brief （概要）背景・地形・モデル・頭上HP・矢と射程の描画。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "../../gameplay/field/FieldConstants.h"
#include "../../gameplay/session/GameSession.h"
#include "../../system/rendering/Renderer.h"
#include "../../system/rendering/CShader.h"
#include "../../system/resources/MeshManager.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>
using namespace FieldDetail;

/** @brief （概要）背景・モデル・HP・矢・射程・確認用表示を既存の順に描く。 */
void FieldScene::draw(uint64_t delta)
{
    m_camera.Draw();
    if (m_mapReady)
    {
        /** @details （詳細）背景の森を先に描き、地形の後で外周の霧だけを重ねる。人物やUIはその上に描く。 */
        m_backdrop.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix(), false, m_backdropSettings);
        Renderer::SetWorldMatrix(&m_mapWorld);
        ShaderManager::Get<CShader>("FieldMap")->SetGPU();
        m_mapRenderer.Draw();
        m_backdrop.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix(), true, m_backdropSettings);
    }
    /** @brief （概要）ホバーとクリックの残り時間から赤い縁の幅を求める。 */
    const auto outlineWidth = [this](int target, bool skinned)
    {
        const bool selected = target == m_selectedTarget && m_selectedOutlineRemaining > 0.0f;
        if (!selected && target != m_hoverTarget) return 0.0f;
        if (!selected) return kHoverOutlineWidth;
        const float remaining = (std::clamp)(m_selectedOutlineRemaining/kSelectedOutlineSeconds,0.0f,1.0f);
        /** @details （詳細）スキンモデルは1対1と同じく膨張幅を抑え、赤い塊に見えるのを防ぐ。 */
        const float expansion = (kSelectedOutlineWidth-kHoverOutlineWidth)*remaining*remaining;
        return kHoverOutlineWidth+expansion*(skinned ? 0.25f : 1.0f);
    };
    auto drawArcher = [this,&outlineWidth](int index, const Vector3& position, float yaw)
    {
        if (!m_archerReady) return;
        SRT pose{};
        pose.scale = Vector3(m_archerScale);
        pose.pos = position + Vector3(0,m_archerGroundOffset,0);
        pose.rot.y = yaw;
        Matrix4x4 world = pose.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        ShaderManager::Get<CShader>("FieldSkin")->SetGPU();
        m_archerMesh.SetArrowVisible(m_attacks[index].phase == AttackPhase::Prepare ||
            m_attacks[index].phase == AttackPhase::Commit);
        m_characters[index].RefreshPose();
        const float width = index > 0 ? outlineWidth(index-1,true) : 0.0f;
        if (width > 0.0f)
        {
            /** @details （詳細）1対1と同じ裏面描画で、守護敵の輪郭だけを赤く膨張させる。 */
            Renderer::SetDepthEnable(true);
            Renderer::SetOutline(width,1.0f,0.0f,0.0f,1.0f);
            Renderer::SetCullMode(D3D11_CULL_FRONT);
            ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
            m_characters[index].Draw();
        }
        Renderer::SetCullMode(D3D11_CULL_BACK);
        ShaderManager::Get<CShader>("FieldSkin")->SetGPU();
        m_characters[index].Draw();
    };
    drawArcher(0, m_player, m_playerYaw);
    const auto& state = GameSession::Campaign();
    for (int i=0; i<2; ++i)
    {
        if (!state.guardianDefeated[i])
            drawArcher(i+1, m_guardians[i], m_guardianYaw[i]);
        if (state.structureHp[i] > 0)
        {
            /** @details （詳細）塔とネクサスは個別の原点・高さを補正して床に置く。 */
            SRT pose{};
            pose.scale = Vector3(m_structureScale[i]);
            pose.pos = m_structures[i] + Vector3(0,m_structureYOffset[i],0);
            Matrix4x4 world = pose.GetMatrix();
            Renderer::SetWorldMatrix(&world);
            const float width = outlineWidth(i+2,false);
            if (width > 0.0f)
            {
                /** @details （詳細）タワーとネクサスも、クリック可能な時だけ同じ赤い縁を描く。 */
                Renderer::SetDepthEnable(true);
                Renderer::SetOutline(width,1.0f,0.0f,0.0f,1.0f);
                Renderer::SetCullMode(D3D11_CULL_FRONT);
                ShaderManager::Get<CShader>("OutlineShader")->SetGPU();
                m_structureRenderers[i].Draw();
            }
            Renderer::SetCullMode(D3D11_CULL_BACK);
            ShaderManager::Get<CShader>("FieldMap")->SetGPU();
            m_structureRenderers[i].Draw();
        }
    }
    /** @details （詳細）頭上のバーは現在のカメラへ向け、先制命中の確定値と建造物の残りHPを反映する。 */
    for (std::size_t i=0; i<m_healthBars.size(); ++i)
    {
        HPBar* bar=m_healthBars[i].get();
        if (!bar) continue;
        if (i>0 && i<3 && state.guardianDefeated[i-1]) continue;
        const int hp=i==0 ? (state.encounterPending ? state.encounter.playerHp : state.playerHp) :
            i<3 ? m_guardianPreviewHp[i-1] : state.structureHp[i-3];
        const Vector3 base=i==0 ? m_player : i<3 ? m_guardians[i-1] : m_structures[i-3];
        const float height=i<3 ? m_bodyHeight+m_characterBarHeight :
            (i==3 ? kTowerModelHeight : kNexusModelHeight)+m_structureBarHeight;
        bar->SetHP(hp);
        /** @details （詳細）毎回描画前に反映し、位置調整でマップの再読み込みを発生させない。 */
        bar->SetOffset(m_gaugeOffsets[i].y, m_gaugeOffsets[i].x);
        bar->SetGaugeScale(m_gaugeScales[i].x, m_gaugeScales[i].y);
        bar->SetSize(i>=3 ? m_structureBarWidth : m_characterBarWidth,
            i>=3 ? m_structureBarSizeY : m_characterBarSizeY);
        bar->SetPosition(base+Vector3(0,height,0));
        bar->SetViewMatrix(m_camera.GetViewMatrix());
        bar->draw(delta);
    }
    /** @details （詳細）対戦と同じ矢モデルと陣営別着色・軌道を描画する。 */
    m_arrowTrail.Draw();
    for (const auto& shot : m_shots)
    {
        SRT arrow{};
        arrow.pos = shot.position;
        arrow.scale = Vector3(3.0f);
        arrow.rot.y = std::atan2(-shot.direction.x,-shot.direction.z)-PI*0.5f;
        Matrix4x4 world = arrow.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        m_arrowTrail.SetArrowTint(shot.fromPlayer);
        m_arrowRenderer.Draw();
    }
    m_clickIndicator.draw(delta);
    /** @details （詳細）Aキーで対象を選ぶ間、対戦と同じ画像を実際の射程で表示する。 */
    if (m_attackMoveArmed)
    {
        SRT range = m_rangeIndicator.getSRT();
        range.pos = m_player + Vector3(0, 1.0f, 0);
        range.scale = Vector3(m_playerAttackRange, 1.0f, m_playerAttackRange);
        m_rangeIndicator.setSRT(range);
        m_rangeIndicator.draw(delta);
    }
    DrawFieldDiagnostics();

}


