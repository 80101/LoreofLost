/** @file
 * @brief （概要）移動・陣地・攻撃・Q・間合い・資源取得の練習進行と案内表示。
 */
#include "../ui/CursorController.h"
#include "BattleScene.h"
#include "../system/scene/SceneManager.h"
#include "../settings/ControlMode.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
/** @brief （概要）練習UIの日本語リテラルをUTF-8として渡す。
 * @param text （引数）日本語リテラル。
 * @return （戻り値）ImGuiへ渡すUTF-8文字列。 */
const char* PracticeText(const char8_t* text){return reinterpret_cast<const char*>(text);}
}

void BattleScene::PrepareBattlePracticeStep()
{
    m_practicePrepared=m_practice.step;m_practiceSuccessPlayed=false;m_practiceShotTimer=2.f;
    m_player->StopAttack();m_player->StopDestination(m_player->getPos());
    m_attackMoveActive=m_attackMoveArmed=m_pendingMoveAfterCommit=m_hasAttackPath=false;
    m_projectiles.clear();m_enemyProjectiles.clear();m_pokeShots.clear();m_qOutcomes.Clear();
    m_projectileTrailRenderer.Clear();m_playerPoke={};m_enemyPoke={};m_resource.Reset();
    m_matchWinner=0;
    /** @details （詳細）再練習・課題変更時に陣地の猶予と被害間隔を初期化する。HPは直下のResetSpacingMatchで全回復する。 */
    m_playerTerritoryTimer=m_enemyTerritoryTimer=0;
    m_playerTerritoryClock=TerritoryClock{};m_enemyTerritoryClock=TerritoryClock{};
    if(m_practice.step==BattlePracticeState::Step::Complete)return;
    m_playerResources=m_enemyResources=0;
    /** @details （詳細）現在選択中のステージ中央の歩行可能点へ配置し、モデルの床からの高さを保つ。保存された開始位置は変更しない。 */
    const float centerX=(m_mapMinX+m_mapMaxX)*.5f,centerZ=(m_mapMinZ+m_mapMaxZ)*.5f;
    const float gap=(std::max)(30.f,(std::min)(m_spacingSettings.attackRange*.85f,m_spacingSettings.qRange*.65f));
    const auto place=[&](const SRT& source,float x,float z){
        SRT result=source;result.pos=ResolveMoveGoal(Vector3(x,0,z));
        const float offset=source.pos.y-m_floorCollision.GetGroundHeight(source.pos.x,source.pos.z);
        result.pos.y=m_floorCollision.GetGroundHeight(result.pos.x,result.pos.z)+offset;return result;
    };
    /** @brief （概要）配置変更と同じフレームで、クリック用のワールド球をモデルの位置・倍率へ合わせる。
     * @param actor （引数）プレイヤーまたは練習相手。 */
    const auto synchronizeSphere=[](auto* actor){
        auto sphere=actor->GetLocalBoundingSphere();const SRT transform=actor->getSRT();
        sphere.center=Vector3::Transform(sphere.center,transform.GetMatrix());
        sphere.radius*=(std::max)({transform.scale.x,transform.scale.y,transform.scale.z});actor->SetWorldBoundingSphere(sphere);
    };
    SRT playerStart=place(m_playerStartSrt,centerX-gap*.5f,centerZ);
    if(m_practice.step==BattlePracticeState::Step::Territory){
        /** @details （詳細）中立地帯の有無にかかわらず、敵陣境界の外から始める。配置は練習中だけ使い、保存しない。 */
        const float x=std::clamp(m_activeArenaMap.Right()-45.f,m_mapMinX+20.f,m_mapMaxX-20.f);
        playerStart=place(m_playerStartSrt,x,centerZ);
    }
    m_player->ResetSpacingMatch(playerStart,m_spacingSettings.hp,m_spacingSettings.attackRange,m_spacingSettings.attackCycle);
    synchronizeSphere(m_player.get());
    if(m_playerHPBar){m_playerHPBar->SetMaxHP(m_spacingSettings.hp);m_playerHPBar->SetHP(m_player->GetHP());m_playerHPBar->ResetVisual();}
    for(auto& enemy:m_enemies)if(auto* boss=dynamic_cast<BossEnemy*>(enemy.get())){
        boss->ResetSpacingMatch(place(m_enemyStartSrt,centerX+gap*.5f,centerZ),m_spacingSettings.hp,m_spacingSettings.attackRange,m_spacingSettings.enemyAttackCycle);
        synchronizeSphere(boss);
        boss->GetHPBar()->ResetVisual();break;
    }
    m_practiceMoveGoal=ResolveMoveGoal(playerStart.pos+Vector3(0,0,(std::max)(45.f,gap*.65f)));
    m_practiceMoveGoal.y=m_floorCollision.GetGroundHeight(m_practiceMoveGoal.x,m_practiceMoveGoal.z);
    if(m_practice.step==BattlePracticeState::Step::Resource){
        Vector3 point=ResolveMoveGoal(Vector3(centerX,0,centerZ+gap*.3f));
        point.y=m_floorCollision.GetGroundHeight(point.x,point.z)+30.f;m_resource.Place(point);m_resource.Spawn();m_resourceVisualAge=0;
    }
    if(m_archerReady&&m_archerIdleAnimation){
        m_archerAnimation.PlayAnimation(m_archerIdleAnimation,true,1.f);m_enemyArcherAnimation.PlayAnimation(m_archerIdleAnimation,true,1.f);
        m_archerAnimationState=m_enemyArcherAnimationState=ArcherAnimationState::Idle;m_archerAttackSequence=m_enemyArcherAttackSequence=0;
    }
    const float zoom=(std::max)(m_spacingSettings.minimumCameraZoom,m_camera.GetZoomRate());
    m_camera.SetPosition(Vector3(playerStart.pos.x,400.f*zoom,playerStart.pos.z-250.f*zoom));
    m_camera.SetLookat(Vector3(playerStart.pos.x,0,playerStart.pos.z));
}

void BattleScene::UpdateBattlePractice(float dt)
{
    m_practice.Advance(dt);
    if(m_practicePrepared!=m_practice.step)PrepareBattlePracticeStep();
    if(m_practice.successRemaining>0&&!m_practiceSuccessPlayed){m_practiceSuccessPlayed=true;m_sound.Play(SOUND_LABEL_HIT,1.65f,.25f);}
    if(m_practice.step==BattlePracticeState::Step::Move){
        Vector3 distance=m_player->getPos()-m_practiceMoveGoal;distance.y=0;
        if(distance.LengthSquared()<18.f*18.f)m_practice.ReachedGoal();
    }
    if(m_practice.step==BattlePracticeState::Step::Territory){
        /** @details （詳細）本番の陣地ダメージと同じ厳密なX境界で採点する。早く戻って被害を避けても成功とする。 */
        m_practice.ObserveTerritory(m_player->getPos().x>m_activeArenaMap.Right());
        const float x=std::clamp(m_activeArenaMap.Right()+(m_practice.enteredEnemyTerritory ? -45.f : 45.f),m_mapMinX+20.f,m_mapMaxX-20.f);
        m_practiceMoveGoal=ResolveMoveGoal(Vector3(x,0,(m_mapMinZ+m_mapMaxZ)*.5f));
        m_practiceMoveGoal.y=m_floorCollision.GetGroundHeight(m_practiceMoveGoal.x,m_practiceMoveGoal.z);
    }
    if(m_practice.step!=BattlePracticeState::Step::Spacing || m_practice.successRemaining>0 || m_practice.counterRemaining>0)return;
    m_practiceShotTimer=(std::max)(0.f,m_practiceShotTimer-dt);
    if(m_practiceShotTimer>0||m_enemyPoke.windingUp||m_enemyPoke.recoveryTimer>0)return;
    for(const auto& shot:m_pokeShots)if(!shot.fromPlayer)return;
    for(auto& enemy:m_enemies)if(auto* boss=dynamic_cast<BossEnemy*>(enemy.get())){
        Vector3 direction=m_player->getPos()-boss->getPos();direction.y=0;
        const float reach=(std::min)(m_spacingSettings.qRange*.85f,m_spacingSettings.attackRange*1.6f);
        if(direction.LengthSquared()>reach*reach || direction.LengthSquared()<1.f)return;
        direction.Normalize();m_practiceShotTarget=m_player->getPos();
        /** @details （詳細）方向を開始時に固定し、1秒の予告を見て移動する余地を作る。弾と命中判定は本番のQ処理を使う。 */
        m_enemyPoke.windingUp=true;m_enemyPoke.windupFresh=false;m_enemyPoke.activeRecovery=GetQRecoveryDuration();
        /** @details （詳細）敵用の基準ため時間を使うが、回避練習では最低1秒の予告を確保する。 */
        m_enemyPoke.windupTimer=m_enemyPoke.windupDuration=(std::max)(1.f,GetQWindupDuration(true));
        m_enemyPoke.releaseTiming=std::clamp(m_spacingSettings.qReleaseTiming,0.f,1.f);
        m_enemyPoke.direction=direction;
        m_enemyPoke.start=boss->getPos()+Vector3::Transform(m_spacingSettings.enemyQSpawnOffset,Matrix4x4::CreateRotationY(std::atan2(-direction.x,-direction.z)));
        ++m_enemyPoke.castId;m_enemyPoke.cooldownTimer=m_enemyPoke.cooldownDuration=3.5f;
        SRT transform=boss->getSRT();transform.rot.y=std::atan2(-direction.x,-direction.z);boss->setSRT(transform);
        m_practiceShotTimer=3.5f;break;
    }
}

void BattleScene::DrawBattlePractice()
{
    if(!m_matchStarted)return;
    using Step=BattlePracticeState::Step;
    const bool easy=ControlMode::Get()==ControlMode::Mode::Easy;
    const char* title="",*line1="",*line2=PracticeText(u8"練習中は敗北しません。Escでメニュー・一時停止。");
    char territoryText[256]{};
    switch(m_practice.step){
    case Step::Move:title=PracticeText(u8"1 / 6　移動");line1=PracticeText(u8"金色の目印の地面を右クリックして移動しましょう。");break;
    case Step::Territory:title=PracticeText(u8"2 / 6　陣地を知る");
        line1=PracticeText(m_practice.successRemaining>0 ? u8"帰還成功！ 次の課題でHPが全回復します。" :
            m_practice.enteredEnemyTerritory ? u8"敵陣に入りました。赤い境界の外の目印へ戻りましょう。" :
            u8"青は自陣、赤は敵陣の境界です。赤い石を越えて目印へ進みましょう。");
        if(m_practice.successRemaining>0)line2=PracticeText(u8"自陣でも敵の攻撃は当たります。敵も自陣への長居でダメージを受けます。");
        else {
            /** @details （詳細）説明の秒数は実際の猶予設定から作る。練習中も本番のダメージ間隔を使う。 */
            std::snprintf(territoryText,sizeof(territoryText),PracticeText(u8"敵陣に%.1f秒いると継続ダメージ。早く戻っても成功。HPは1残ります。"),
                (std::max)(0.f,m_spacingSettings.territoryGraceSeconds));line2=territoryText;
        }break;
    case Step::AutoAttack:title=PracticeText(u8"3 / 6　通常攻撃");line1=PracticeText(u8"練習相手を右クリックし、通常攻撃を1回当てましょう。");line2=PracticeText(easy ? u8"左クリックの攻撃移動も使えます。射程に入ると攻撃します。" : u8"A → 左クリックの攻撃移動も使えます。射程内で攻撃します。");break;
    case Step::Q:title=PracticeText(u8"4 / 6　Qスキル");line1=PracticeText(u8"Qを押して相手を狙い、離して命中させましょう。");line2=PracticeText(u8"青い照準が発射方向です。外しても再使用できれば再挑戦できます。");break;
    case Step::Spacing:title=PracticeText(u8"5 / 6　避けて反撃");
        line1=PracticeText(m_practice.counterRemaining>0 ? u8"回避成功！ 今の隙に通常攻撃を当てましょう。" : u8"相手に近づき、オレンジ色の予告線から横へ移動して避けましょう。");
        line2=PracticeText(u8"発射方向は途中で変わりません。避けてから射程に入り反撃します。");break;
    case Step::Resource:title=PracticeText(u8"6 / 6　資源取得");line1=PracticeText(u8"紫の資源を右クリックして攻撃し、1個獲得しましょう。");line2=PracticeText(u8"本番は相手のHPを0にするか、資源を先に5個集めると勝利です。");break;
    case Step::Complete:title=PracticeText(u8"練習完了！");line1=PracticeText(u8"間合いを保ち、相手の隙に攻めましょう。");line2=PracticeText(u8"本番では敵陣に長くいると継続ダメージ。Escでメニューを開けます。");break;
    default:return;
    }
    if(m_practice.step==Step::Move || m_practice.step==Step::Territory){
        auto* vp=ImGui::GetMainViewport();
        const Matrix4x4 matrix=m_camera.GetViewMatrix()*m_camera.GetProjMatrix();
        const Vector4 clip=Vector4::Transform(Vector4(m_practiceMoveGoal.x,m_practiceMoveGoal.y+3,m_practiceMoveGoal.z,1),matrix);
        if(vp&&clip.w>0&&clip.z>=0&&clip.z<=clip.w){
            const ImVec2 point(vp->Pos.x+(clip.x/clip.w+1)*vp->Size.x*.5f,vp->Pos.y+(1-clip.y/clip.w)*vp->Size.y*.5f);
            const float scale=(std::min)(vp->Size.x/1280.f,vp->Size.y/720.f);
            auto* draw=ImGui::GetForegroundDrawList(vp);draw->AddCircle(point,18*scale,IM_COL32(255,216,118,255),32,3*scale);
            draw->AddCircleFilled(point,5*scale,IM_COL32(255,235,166,230));
        }
    }
    const int action=m_gameMenuUi.DrawPractice(title,line1,line2,m_practice.successRemaining>0,m_practice.step==Step::Complete);
    /** @brief （概要）スキップ・完了後の移動では、この描画フレームから両方のカーソルを隠す。
     * @details （詳細）カーソル画像のないフレームをPresentしてから次の更新でロードする。通常カーソルはタイトル側の初回Present後に復帰する。 */
    if(action==1){m_practiceExit=true;CursorController::SetCursorsHidden(true);}
    if(action==2)m_practiceRetry=true;
}
