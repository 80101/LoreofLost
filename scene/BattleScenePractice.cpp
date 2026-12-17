/** @file
 * @brief （概要）移動・壁・陣地・攻撃・Q・間合い・回復花・資源取得の練習進行と案内表示。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../ui/CursorController.h"
#include "BattleScene.h"
#include "../system/scene/SceneManager.h"
#include "../settings/ControlMode.h"
#include "../ui/common/ForestUi.h"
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
    /** @details （詳細）課題の2秒は敵Qの最初の予告までの待ち時間、座標の0.5はステージ中央の計算。
     * 移動目標の45・陣地境界からの45・床端からの20・壁の前後65・花から70・後退40はワールド距離の配置余白。
     * gapの最小30と射程倍率0.85・0.65は基本攻撃・Qを練習できる初期間隔の調整値。保存された配置は変更しない。 */
    m_practicePrepared=m_practice.step;m_practicePreparedSuccesses=m_practice.successes;m_practiceSuccessPlayed=false;m_practiceShotTimer=2.f;
    m_practiceGoalAge=0;m_practiceGroundRevision=~uint64_t(0);
    m_practicePanelLayout.Reset();m_practiceGoalBoundsValid=false;
    m_player->StopAttack();m_player->StopDestination(m_player->getPos());
    m_attackMoveActive=m_attackMoveArmed=m_pendingMoveAfterCommit=m_hasAttackPath=false;
    m_projectiles.clear();m_enemyProjectiles.clear();m_pokeShots.clear();m_qOutcomes.Clear();
    m_projectileTrailRenderer.Clear();m_playerPoke={};m_enemyPoke={};m_resource.Reset();
    /** @details （詳細）課題をまたいだ反撃特典・スロー・取得光・経路表示を残さない。配置変更前に対象付きの矢をすべて破棄する。 */
    m_player->SuccessBonus().Reset();m_spacingSuccess.Reset();m_healingFeedback.clear();
    m_feedbackSprites.clear();m_hitFeedback={};m_resourceFeedback={};m_smoothPath.clear();
    m_damageNumbers.clear();m_particleManager.Clear();m_hitStop.Reset();m_cameraShake.Reset();m_camera.ClearShake();
    m_qUnavailableFeedback=m_qMissFeedback=0;
    m_garden.ConfigureGrowth(BattlePracticeState::FlowerGrowSeconds,BattlePracticeState::FlowerGrowSeconds);
    m_garden.SetPracticeFlowers(m_practice.step==BattlePracticeState::Step::Flower);
    m_matchWinner=0;
    /** @details （詳細）再練習・課題変更時に陣地の猶予と被害間隔を初期化する。HPはResetSpacingMatchで復元し、回復花課題だけ直後に50減らして回復を練習する。 */
    m_playerTerritoryTimer=m_enemyTerritoryTimer=0;
    m_playerTerritoryClock=TerritoryClock{};m_enemyTerritoryClock=TerritoryClock{};
    if(m_practice.step==BattlePracticeState::Step::Complete)return;
    m_playerResources=m_enemyResources=0;
    /** @details （詳細）現在選択中のステージ中央の歩行可能点へ配置し、モデルの床からの高さを保つ。保存された開始位置は変更しない。 */
    const float centerX=(m_mapMinX+m_mapMaxX)*.5f,centerZ=(m_mapMinZ+m_mapMaxZ)*.5f;
    /** @details （詳細）通常間合い課題の0.94は射程端の6%内側から開始する割合。40単位の後退で離脱しやすくする。 */
    const float gap=m_practice.step==BattlePracticeState::Step::NormalSpacing ? m_spacingSettings.attackRange*.94f :
        (std::max)(30.f,(std::min)(m_spacingSettings.attackRange*.85f,m_spacingSettings.qRange*.65f));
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
    if(m_practice.step==BattlePracticeState::Step::Wall){
        /** @details （詳細）壁の奥行き28に身体の余裕を加え、壁を挟んだZ方向に配置する。中央への直進は通れず、両端への迂回が必要。 */
        const auto wall=m_garden.PracticeWallCenter();playerStart=place(m_playerStartSrt,wall.x,wall.z-65.f);
    }
    if(m_practice.step==BattlePracticeState::Step::Flower){
        const auto flower=m_garden.Flowers()[0].ground;playerStart=place(m_playerStartSrt,flower.x-70.f,flower.z);
    }
    const int maximum=m_practice.PlayerMaxHP(m_spacingSettings.hp);
    m_player->ResetSpacingMatch(playerStart,maximum,m_spacingSettings.attackRange,m_spacingSettings.attackCycle);
    if(m_practice.step==BattlePracticeState::Step::Flower)m_player->Damage(HealingFlowerRules::kHealAmount);
    synchronizeSphere(m_player.get());
    if(m_playerHPBar){m_playerHPBar->SetMaxHP(maximum);m_playerHPBar->SetHP(m_player->GetHP());m_playerHPBar->ResetVisual();}
    for(auto& enemy:m_enemies)if(auto* boss=dynamic_cast<BossEnemy*>(enemy.get())){
        boss->ResetSpacingMatch(place(m_enemyStartSrt,centerX+gap*.5f,centerZ),m_spacingSettings.hp,m_spacingSettings.attackRange,m_spacingSettings.enemyAttackCycle);
        synchronizeSphere(boss);
        boss->GetHPBar()->ResetVisual();break;
    }
    m_practiceMoveGoal=ResolveMoveGoal(playerStart.pos+Vector3(0,0,(std::max)(45.f,gap*.65f)));
    m_practiceMoveGoal.y=m_floorCollision.GetGroundHeight(m_practiceMoveGoal.x,m_practiceMoveGoal.z);
    if(m_practice.step==BattlePracticeState::Step::Wall){
        const auto wall=m_garden.PracticeWallCenter();m_practiceMoveGoal=ResolveMoveGoal(wall+Vector3(0,0,65.f));
    }
    if(m_practice.step==BattlePracticeState::Step::Flower)m_practiceMoveGoal=m_garden.Flowers()[0].ground;
    if(m_practice.step==BattlePracticeState::Step::NormalSpacing)
        m_practiceMoveGoal=ResolveMoveGoal(playerStart.pos-Vector3(40.f,0,0));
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
    m_practiceGoalAge+=(std::max)(0.f,dt);
    /** @details （詳細）繰り返しの初期化は成功表示の後、入力・戦闘より前に行う。弾・HP・位置・特典は戻し、1回目の成功記録だけ残す。 */
    if(m_practicePrepared!=m_practice.step || (m_practice.successRemaining==0&&m_practicePreparedSuccesses!=m_practice.successes))
        PrepareBattlePracticeStep();
    if(m_practice.successRemaining>0&&!m_practiceSuccessPlayed){m_practiceSuccessPlayed=true;m_sound.Play(SOUND_LABEL_HIT,1.65f,.25f);}
    if(m_practice.step==BattlePracticeState::Step::Move||m_practice.step==BattlePracticeState::Step::Wall){
        Vector3 distance=m_player->getPos()-m_practiceMoveGoal;distance.y=0;
        if(distance.LengthSquared()<BattlePracticeState::MoveGoalRadius*BattlePracticeState::MoveGoalRadius)m_practice.ReachedGoal();
    }
    if(m_practice.step==BattlePracticeState::Step::Territory){
        /** @details （詳細）本番の陣地ダメージと同じ厳密なX境界で採点する。早く戻って被害を避けても成功とする。 */
        m_practice.ObserveTerritory(m_player->getPos().x>m_activeArenaMap.Right());
        const float x=std::clamp(m_activeArenaMap.Right()+(m_practice.enteredEnemyTerritory ? -45.f : 45.f),m_mapMinX+20.f,m_mapMaxX-20.f);
        m_practiceMoveGoal=ResolveMoveGoal(Vector3(x,0,(m_mapMinZ+m_mapMaxZ)*.5f));
        m_practiceMoveGoal.y=m_floorCollision.GetGroundHeight(m_practiceMoveGoal.x,m_practiceMoveGoal.z);
    }
    /** @details （詳細）Q回避課題だけ予告付きQを出す。最低1秒の予告、次の試行まで3.5秒、
     * 狙い位置の先80までの飛距離余白、回避成立に必要な20の移動距離は練習用の条件。距離はワールド単位。 */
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

/** @brief （概要）移動・陣地課題の目的地点を床へ投影し、課題成功まで案内を出し続ける。
 * @param label （引数）現在の課題と進行方向を示す文字。
 * @details （詳細）リングは画像の余白を含む半径ではなく、主輪郭のUV半径約0.40に到達半径を合わせる。
 * 床高さは8×8の格子へキャッシュし、毎フレームはカメラ行列による投影だけを行う。
 * 移動課題ではリング半径を到達判定と共用する。陣地課題のリングは方向の目印で、成功は従来の境界通過で判定する。
 * 文字と矢印は入力を受けない描画だけにし、右クリック移動を妨げない。 */
void BattleScene::DrawPracticeMoveGoal(const char* label)
{
    auto* vp=ImGui::GetMainViewport();
    if(!vp || vp->Size.x<=0 || vp->Size.y<=0)return;
    constexpr int divisions=8,stride=divisions+1;
    constexpr float ringDiameterUv=0.80f;
    const float extent=BattlePracticeState::MoveGoalRadius/ringDiameterUv;
    if(m_practiceGroundRevision!=m_floorCollision.GetRevision() ||
        (m_practiceCachedGoal-m_practiceMoveGoal).LengthSquared()>0.000001f){
        for(int z=0;z<=divisions;++z)for(int x=0;x<=divisions;++x){
            Vector3 point=m_practiceMoveGoal+Vector3((x*2.f/divisions-1)*extent,0,(z*2.f/divisions-1)*extent);
            float height=m_practiceMoveGoal.y;
            if(!m_floorCollision.GetGroundHeight(point.x,point.z,height)||!std::isfinite(height))height=m_practiceMoveGoal.y;
            point.y=height+0.2f;m_practiceGoalGround[z*stride+x]=point;
        }
        m_practiceCachedGoal=m_practiceMoveGoal;m_practiceGroundRevision=m_floorCollision.GetRevision();
    }
    const Matrix4x4 matrix=m_camera.GetViewMatrix()*m_camera.GetProjMatrix();
    const auto project=[&](const Vector3& world,ImVec2& result){
        const Vector4 clip=Vector4::Transform(Vector4(world.x,world.y,world.z,1),matrix);
        if(clip.w<=0.00001f||clip.z<0||clip.z>clip.w)return false;
        result={vp->Pos.x+(clip.x/clip.w+1)*vp->Size.x*.5f,vp->Pos.y+(1-clip.y/clip.w)*vp->Size.y*.5f};
        return std::isfinite(result.x)&&std::isfinite(result.y);
    };
    const float scale=(std::min)(vp->Size.x/1280.f,vp->Size.y/720.f);
    /** @details （詳細）描画と同じ投影位置から占有範囲を集め、説明パネルだけを退避させる。
     * 画面外部分は切り取り、見えていないリングが全候補を塞ぐことを防ぐ。 */
    const auto occupy=[&](float left,float top,float right,float bottom){
        TutorialPanelLayout::Rect rect{(std::max)(0.f,left-vp->Pos.x),(std::max)(0.f,top-vp->Pos.y),
            (std::min)(vp->Size.x,right-vp->Pos.x),(std::min)(vp->Size.y,bottom-vp->Pos.y)};
        if(rect.right<=rect.left||rect.bottom<=rect.top)return;
        if(!m_practiceGoalBoundsValid){m_practiceGoalBounds=rect;m_practiceGoalBoundsValid=true;}
        else {m_practiceGoalBounds.left=(std::min)(m_practiceGoalBounds.left,rect.left);
            m_practiceGoalBounds.top=(std::min)(m_practiceGoalBounds.top,rect.top);
            m_practiceGoalBounds.right=(std::max)(m_practiceGoalBounds.right,rect.right);
            m_practiceGoalBounds.bottom=(std::max)(m_practiceGoalBounds.bottom,rect.bottom);}
    };
    auto* draw=ImGui::GetForegroundDrawList(vp);
    draw->PushClipRect(vp->Pos,{vp->Pos.x+vp->Size.x,vp->Pos.y+vp->Size.y},true);
    const int alpha=static_cast<int>(220+30*std::sin(m_practiceGoalAge*2.5f));
    if(auto* texture=m_practiceGoalTextures[0].GetShaderResourceView()){
        std::array<ImVec2,81> points{};std::array<bool,81> visible{};
        for(size_t i=0;i<points.size();++i)visible[i]=project(m_practiceGoalGround[i],points[i]);
        float left=vp->Pos.x+vp->Size.x,top=vp->Pos.y+vp->Size.y,right=vp->Pos.x,bottom=vp->Pos.y;bool any=false;
        for(size_t i=0;i<points.size();++i)if(visible[i]){any=true;left=(std::min)(left,points[i].x);top=(std::min)(top,points[i].y);
            right=(std::max)(right,points[i].x);bottom=(std::max)(bottom,points[i].y);}
        if(any)occupy(left,top,right,bottom);
        for(int z=0;z<divisions;++z)for(int x=0;x<divisions;++x){
            const int a=z*stride+x,b=a+1,c=b+stride,d=a+stride;
            if(!visible[a]||!visible[b]||!visible[c]||!visible[d])continue;
            const float u=x/static_cast<float>(divisions),v=z/static_cast<float>(divisions),step=1.f/divisions;
            draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture),points[a],points[b],points[c],points[d],
                {u,v},{u+step,v},{u+step,v+step},{u,v+step},IM_COL32(255,255,255,alpha));
        }
    }
    ImVec2 point;
    const bool projected=project(m_practiceMoveGoal,point);
    const float marginX=110*scale,marginTop=124*scale,marginBottom=30*scale;
    const bool inside=projected && point.x>=vp->Pos.x+marginX && point.x<=vp->Pos.x+vp->Size.x-marginX &&
        point.y>=vp->Pos.y+marginTop && point.y<=vp->Pos.y+vp->Size.y-marginBottom;
    float arrowAngle=0;
    if(!inside){
        /** @details （詳細）画面外でも案内を消さず、方向を画面端で示す。裏側はクリップ座標の符号から方向を得る。 */
        const Vector4 clip=Vector4::Transform(Vector4(m_practiceMoveGoal.x,m_practiceMoveGoal.y,m_practiceMoveGoal.z,1),matrix);
        float dx=clip.x*vp->Size.x,dy=-clip.y*vp->Size.y;
        if(std::abs(dx)+std::abs(dy)<0.0001f)dy=-1;
        const float sx=(std::max)(1.f,vp->Size.x*.5f-marginX),sy=(std::max)(1.f,vp->Size.y*.5f-marginTop);
        const float factor=1.f/(std::max)(std::abs(dx)/sx,std::abs(dy)/sy);
        point={vp->Pos.x+vp->Size.x*.5f+dx*factor,vp->Pos.y+vp->Size.y*.5f+dy*factor};
        arrowAngle=std::atan2(dy,dx)-3.14159265f*.5f;
    }
    const float bob=std::sin(m_practiceGoalAge*3.f)*3*scale;
    const ImVec2 arrowCenter(point.x,point.y-38*scale+bob);
    occupy(arrowCenter.x-36*scale,arrowCenter.y-36*scale,arrowCenter.x+36*scale,arrowCenter.y+36*scale);
    if(auto* texture=m_practiceGoalTextures[1].GetShaderResourceView()){
        const float c=std::cos(arrowAngle),s=std::sin(arrowAngle);
        const auto corner=[&](float x,float y){return ImVec2(arrowCenter.x+(x*c-y*s)*scale,arrowCenter.y+(x*s+y*c)*scale);};
        draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture),corner(-22,-26),corner(22,-26),corner(22,26),corner(-22,26),
            {0,0},{1,0},{1,1},{0,1});
    }
    const ImVec2 low(point.x-100*scale,point.y-112*scale),high(point.x+100*scale,point.y-72*scale);
    occupy(low.x,low.y,high.x,high.y);
    ForestUi::Image(m_practiceGoalTextures[2],low,high,{80.f/2172,190.f/724},{2090.f/2172,530.f/724},IM_COL32_WHITE,draw);
    ForestUi::Text(label,{point.x,point.y-92*scale},20*scale,IM_COL32(255,232,166,255),180*scale,draw);
    draw->PopClipRect();
}

void BattleScene::DrawBattlePractice()
{
    if(!m_matchStarted)return;
    using Step=BattlePracticeState::Step;
    const bool easy=ControlMode::Get()==ControlMode::Mode::Easy;
    const char* title="",*line1="",*line2=PracticeText(u8"練習中は敗北しません。Escでメニュー・一時停止。");
    char territoryText[256]{},bonusText[256]{};
    switch(m_practice.step){
    case Step::Move:title=PracticeText(u8"1 / 9　移動");line1=PracticeText(u8"金色の目印の地面を右クリックして移動しましょう。");break;
    case Step::Wall:title=PracticeText(u8"2 / 9　壁を回り込む");
        line1=PracticeText(u8"壁の向こうの金色の目印を右クリックしましょう。自動で回り込みます。");
        line2=PracticeText(u8"壁は移動を遮りますが、矢やQは通ります。通路では相手のQに注意。");break;
    case Step::Territory:title=PracticeText(u8"3 / 9　陣地を知る");
        line1=PracticeText(m_practice.successRemaining>0 ? u8"帰還成功！ 次の課題でHPが全回復します。" :
            m_practice.enteredEnemyTerritory ? u8"敵陣に入りました。赤い境界の外の目印へ戻りましょう。" :
            u8"青は自陣、赤は敵陣の境界です。赤い石を越えて目印へ進みましょう。");
        if(m_practice.successRemaining>0)line2=PracticeText(u8"自陣でも敵の攻撃は当たります。敵も自陣への長居でダメージを受けます。");
        else {
            /** @details （詳細）説明の秒数は実際の猶予設定から作る。練習中も本番のダメージ間隔を使う。 */
            std::snprintf(territoryText,sizeof(territoryText),PracticeText(u8"敵陣に%.1f秒いると継続ダメージ。早く戻っても成功。HPは1残ります。"),
                (std::max)(0.f,m_spacingSettings.territoryGraceSeconds));line2=territoryText;
        }break;
    case Step::AutoAttack:title=PracticeText(u8"4 / 9　通常攻撃");line1=PracticeText(u8"練習相手を右クリックし、通常攻撃を1回当てましょう。");line2=PracticeText(easy ? u8"左クリックの攻撃移動も使えます。射程に入ると攻撃します。" : u8"A → 左クリックの攻撃移動も使えます。射程内で攻撃します。");break;
    case Step::Q:title=PracticeText(u8"5 / 9　Qスキル");line1=PracticeText(u8"Qを押して相手を狙い、離して命中させましょう。");line2=PracticeText(u8"青い照準が発射方向です。外しても再使用できれば再挑戦できます。");break;
    case Step::Spacing:title=PracticeText(u8"6 / 9　避けて反撃");
        line1=PracticeText(m_practice.counterRemaining>0 ? u8"回避成功！ 今の隙に通常攻撃を当てましょう。" : u8"相手に近づき、オレンジ色の予告線から横へ移動して避けましょう。");
        line2=PracticeText(u8"発射方向は途中で変わりません。避けてから射程に入り反撃します。");break;
    case Step::NormalSpacing:title=PracticeText(u8"7 / 9　通常攻撃を誘って反撃");
        line1=PracticeText(m_practice.counterRemaining>0 ? u8"スペーシング成功！ 通常攻撃で反撃しましょう。" :
            u8"相手が弓を引いたら、左の金色の目印へ移動して射程から出ましょう。");
        if(m_practice.counterRemaining>0||m_practice.successRemaining>0){
            /** @details （詳細）効果の有効秒数は実際と同じ検証済み設定から表示する。OFF・0秒・速度1倍の効果を説明で約束しない。 */
            const auto bonus=m_spacingSettings.spacingBonus.Validated();
            const bool invulnerable=bonus.invulnerabilityEnabled&&bonus.invulnerabilitySeconds>0;
            const bool fast=bonus.fastAttackEnabled&&bonus.attackSeconds>0&&bonus.attackMultiplier>1;
            if(invulnerable&&fast)
                std::snprintf(bonusText,sizeof(bonusText),PracticeText(u8"成功後%.2f秒無敵／%.1f秒以内に始める次の通常攻撃が速くなります。"),bonus.invulnerabilitySeconds,bonus.attackSeconds);
            else if(invulnerable)
                std::snprintf(bonusText,sizeof(bonusText),PracticeText(u8"成功後%.2f秒は相手の攻撃を防ぎます。7秒以内に通常攻撃で反撃。"),bonus.invulnerabilitySeconds);
            else if(fast)
                std::snprintf(bonusText,sizeof(bonusText),PracticeText(u8"成功から%.1f秒以内に始める次の通常攻撃が速くなります。"),bonus.attackSeconds);
            else std::snprintf(bonusText,sizeof(bonusText),"%s",PracticeText(u8"相手の準備中に射程から離れられました。7秒以内に通常矢を当てましょう。"));
            line2=bonusText;
        }else line2=PracticeText(u8"失敗しても敗北しません。相手の射程に入り直せば何度でも練習できます。");break;
    case Step::Flower:title=PracticeText(u8"8 / 9　花でHPを回復");
        line1=PracticeText(m_garden.Flowers()[0].IsDead() ? u8"金色の目印のつぼみが、光とともに咲くのを待ちましょう。" :
            u8"満開の花を右クリックし、通常攻撃で取得してHPを50回復しましょう。");
        line2=PracticeText(u8"Qでは取得できません。花は敵も取得でき、紫の勝利資源とは別のものです。");break;
    case Step::Resource:title=PracticeText(u8"9 / 9　資源取得");line1=PracticeText(u8"紫の資源を右クリックして攻撃し、1個獲得しましょう。");line2=PracticeText(u8"本番は相手のHPを0にするか、資源を先に5個集めると勝利です。");break;
    case Step::Complete:title=PracticeText(u8"練習完了！");line1=PracticeText(u8"間合いを保ち、相手の隙に攻めましょう。");line2=PracticeText(u8"本番では敵陣に長くいると継続ダメージ。Escでメニューを開けます。");break;
    default:return;
    }
    char progressTitle[256]{},successTitle[256]{};
    const char* successHeading=nullptr;
    if(m_practice.RequiredSuccesses()==2){
        /** @details （詳細）成功表示と挑戦中の見出しを分け、1回目で課題が終わったという誤解を防ぐ。 */
        std::snprintf(progressTitle,sizeof(progressTitle),PracticeText(u8"%s　成功 %d／2"),title,m_practice.successes);title=progressTitle;
        if(m_practice.successRemaining>0){
            std::snprintf(successTitle,sizeof(successTitle),PracticeText(m_practice.successes<2 ?
                u8"成功 %d／2　もう一度やってみよう" : u8"成功 %d／2　次の練習へ"),m_practice.successes);
            successHeading=successTitle;
            if(m_practice.successes<2){line1=PracticeText(u8"同じ位置から、もう一度避けて通常攻撃で反撃しましょう。");
                /** @details （詳細）通常間合い課題は成功待ち中も特典説明を残し、反撃直後に読む時間を確保する。 */
                if(m_practice.step!=Step::NormalSpacing)line2=PracticeText(u8"1回目の成功は記録済みです。失敗しても回数は戻りません。");}
        }
    }
    m_practiceGoalBoundsValid=false;
    if(m_practice.successRemaining==0){
        if(m_practice.step==Step::Move)DrawPracticeMoveGoal(PracticeText(u8"ここへ移動"));
        if(m_practice.step==Step::Wall)DrawPracticeMoveGoal(PracticeText(u8"壁の向こうへ"));
        if(m_practice.step==Step::NormalSpacing&&m_practice.counterRemaining==0)DrawPracticeMoveGoal(PracticeText(u8"引いたら離れる"));
        if(m_practice.step==Step::Flower)DrawPracticeMoveGoal(PracticeText(u8"満開の花を攻撃"));
        /** @details （詳細）陣地のリングは進む方向の目印。成功条件は従来のX境界の侵入・帰還で、円への到達には変更しない。 */
        if(m_practice.step==Step::Territory)DrawPracticeMoveGoal(PracticeText(m_practice.enteredEnemyTerritory ?
            u8"境界の外へ戻る" : u8"敵陣へ移動"));
    }
    auto* viewport=ImGui::GetMainViewport();
    if(!viewport)return;
    const float scale=(std::min)(viewport->Size.x/1280.f,viewport->Size.y/720.f);
    const auto mouse=ImGui::GetIO().MousePos;
    const bool operating=m_practicePanelLayout.Current().Contains(mouse.x-viewport->Pos.x,mouse.y-viewport->Pos.y) &&
        (ImGui::IsMouseDown(ImGuiMouseButton_Left)||ImGui::IsMouseDown(ImGuiMouseButton_Right));
    const auto panel=m_practicePanelLayout.Update(viewport->Size.x,viewport->Size.y,scale,m_practiceGoalBounds,
        m_practiceGoalBoundsValid,m_practiceGoalAge,m_gameMenu.Paused()||operating);
    const int action=m_gameMenuUi.DrawPractice(title,line1,line2,m_practice.successRemaining>0,m_practice.step==Step::Complete,
        {viewport->Pos.x+panel.left,viewport->Pos.y+panel.top},successHeading);
    /** @brief （概要）スキップ・完了後の移動では、この描画フレームから両方のカーソルを隠す。
     * @details （詳細）カーソル画像のないフレームをPresentしてから次の更新でロードする。通常カーソルはタイトル側の初回Present後に復帰する。 */
    if(action==1){m_practiceExit=true;CursorController::SetCursorsHidden(true);}
    if(action==2)m_practiceRetry=true;
}
