/** @file
 * @brief （概要）敵の回復花取得を、既存の判断・経路・通常攻撃へ接続する。
 */
#include "../../scene/BattleScene.h"
#include "BattleGeometry.h"
#include <algorithm>
#include <cfloat>

bool BattleScene::UpdateEnemyHealingPlan(BossEnemy& boss,float seconds)
{
    boss.SetHealingFlowerTarget(nullptr);
    /** @details （詳細）50HP以上減っている場合だけ花へ向かう。満タンでの独占や、練習・Q詠唱中の行動変更を避ける。 */
    if(!m_garden.Enabled() || m_practice.Active() || boss.GetMaxHP()-boss.GetHP()<HealingFlowerRules::kHealAmount ||
        m_enemyPoke.windingUp || m_enemyPoke.recoveryTimer>0 || (m_enemyResources>=4 && !m_resource.IsDead()))
    {m_enemyFlowerGoal=nullptr;m_flowerAiTimer=0;return false;}
    if(m_enemyFlowerGoal && m_enemyFlowerGoal->IsDead()){m_enemyFlowerGoal=nullptr;m_flowerAiTimer=0;}
    m_flowerAiTimer=(std::max)(0.f,m_flowerAiTimer-seconds);
    if(m_flowerAiTimer<=0)
    {
        /** @details （詳細）候補は2株だけ。0.4秒ごとに到達性を確認し、歩行更新の既存の再探索間隔は維持する。 */
        m_flowerAiTimer=.4f;m_enemyFlowerGoal=nullptr;
        float best=FLT_MAX;
        Node* start=m_navigationGrid.FindAdjacentWalkableNode(m_navigationGrid.GetNodeFromWorld(boss.getPos()));
        for(auto& flower:m_garden.Flowers())
        {
            /** @details （詳細）自分に不利な陣地へ回復だけを目的に入らない。260は無制限の遠征を避けるワールド距離。 */
            if(flower.IsDead() || flower.ground.x<m_activeArenaMap.Left())continue;
            const float distance=BattleGeometry::DistanceXZ(boss.getPos(),flower.ground);
            if(distance>260.f || distance>=best)continue;
            Node* goal=m_navigationGrid.GetNodeFromWorld(flower.ground);
            if(!start || !goal || !goal->walkable)continue;
            if(!m_enemyAster.FindPathEnemy(m_navigationGrid,start,goal,2500.f))continue;
            best=distance;m_enemyFlowerGoal=&flower;
        }
    }
    if(!m_enemyFlowerGoal)return false;
    boss.SetHealingFlowerTarget(m_enemyFlowerGoal);
    m_aiDestination=m_enemyFlowerGoal->ground;
    if(BattleGeometry::DistanceXZ(boss.getPos(),m_aiDestination)<=m_spacingSettings.attackRange)
    {m_aiDestination=boss.getPos();boss.SetPath({});}
    boss.SetPrototypePlan(m_aiDestination,false);
    m_aiReason="回復花へ移動・通常攻撃でHP回復";
    return true;
}
