/** @file
 * @brief （概要）一時停止・開始待ち・更新順・決着・再戦の進行。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../session/GameSession.h"
#include "../../ui/UiRuntime.h"
#include "../../ui/CursorController.h"

#include "../../scene/BattleScene.h"
#include "BattleGeometry.h"
#include "../../system/input/InputManager.h"
#include "../../system/scene/SceneManager.h"
#include "../../system/audio/BgmManager.h"
#include "../../settings/GlobalAudioSettings.h"
#include "../../settings/ControlMode.h"
#include "../../system/imgui/imgui.h"
#include "../../Application.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
using BattleGeometry::transformBSphere;

/** @brief （概要）入力・AI・移動・発射・命中・勝敗を従来の更新順で進める。 */
void BattleScene::update(uint64_t deltatime)
{
	/** @details （詳細）描画中に破棄せず、次の更新で練習から敵選択へ戻る。練習のHPや弾は持ち越さない。 */
	if(m_practiceExit){GameSession::Practice().requested=false;GameSession::Opponent().openSelection=true;GameSession::Campaign()={};SceneManager::SetCurrentScene("TitleScene");return;}
	if(m_practiceRetry){m_practiceRetry=false;m_practice.Start();m_practicePrepared=BattlePracticeState::Step::Inactive;}
	/** @details （詳細）命中・取得・秒読み・勝敗音に同じ1対1用SE倍率を適用する。BGMは別管理する。 */
	m_sound.SetMasterVolume(m_spacingSettings.seVolume);
	/** @details （詳細）対戦時間を進める前に停止する。メニュー・BGMの共有管理だけは別途更新される。 */
	if(m_menuReturnTitle){GlobalAudio::Save();SaveSpacingSettings();GameSession::Campaign()={};GameSession::Opponent().openSelection=false;SceneManager::SetCurrentScene("TitleScene");return;}
	if(!m_spacingMatchEnded && !ImGui::GetIO().WantTextInput && GetForegroundWindow()==Application::GetWindow() && CInputManager::GetInstance().IsKeyTriggered(DIK_ESCAPE)){
		m_gameMenu.Escape();if(!m_gameMenu.Paused())GlobalAudio::Save();
	}
	if(m_gameMenu.Paused()){
		if(!m_menuPauseApplied){m_playerPoke.aiming=false;m_attackMoveArmed=false;m_sound.SetPaused(true);CursorController::SetGameMenuOpen(true);m_menuPauseApplied=true;}
		return;
	}
	if(m_menuPauseApplied){m_sound.SetPaused(false);CursorController::SetGameMenuOpen(false);m_menuPauseApplied=false;return;}
	/** @details （詳細）開戦後の0.45秒は操作・AIを止めず、プレートの退場だけを進める。 */
	if (m_matchStarted && m_campaignIntroPhase==CampaignIntroPhase::Countdown)
		m_countdown.Advance(static_cast<double>(deltatime)/1000000.0);
	UpdateCombatFeedback(static_cast<float>(deltatime)/1000000.0f);
	/** @details （詳細）演出制限は実時間で進める。後段の戦闘・移動・AI・弾だけに同じ積分済み時間を渡し、入力とカメラは実時間を保つ。 */
	const uint64_t realDelta=deltatime;
	if(m_player)m_player->SuccessBonus().Configure(m_spacingSettings.spacingBonus,m_practice.SpacingEffectsAllowed());
	m_spacingSuccess.Configure(m_spacingSettings.spacingSuccess);
	if (!m_spacingSettings.spacingSuccess.enabled || !m_spacingSettings.spacingSuccess.soundEnabled)
		m_sound.Stop(SOUND_LABEL_SPACING_SUCCESS);
	if (!m_practice.SpacingEffectsAllowed()) m_spacingSuccess.Reset();
	const float simulationSeconds=m_spacingSuccess.Advance(static_cast<float>(realDelta)/1000000.f);
    /** @brief （概要）早期returnする歓迎・結果画面も含め、HP演出を更新終了時に一度進める。
     * @details （詳細）ダメージ確定後の値を使用し、描画を省略・複数回実行しても演出時間を変えない。 */
    const auto finishBars=[this,deltatime](void*)
    {
        /** @details （詳細）歓迎画面や早期returnも含めBGMを通知する。開戦後0.65秒は効果音を優先する。 */
        BgmManager::SetPhase(m_spacingMatchEnded ? BgmState::Phase::Ending :
            (m_matchStarted ? BgmState::Phase::Battle :
            (m_campaignIntroPhase==CampaignIntroPhase::Countdown ? BgmState::Phase::Countdown : BgmState::Phase::Silent)));
        if(m_playerHPBar) m_playerHPBar->update(deltatime);
        for(auto& enemy:m_enemies) if(enemy && enemy->GetHPBar()) enemy->GetHPBar()->update(deltatime);
        for(auto& structure:m_structures) if(structure && structure->GetHPBar()) structure->GetHPBar()->update(deltatime);
    };
    std::unique_ptr<void,decltype(finishBars)> barUpdate(this,finishBars);
	if (!m_matchStarted)
	{
		if (GameSession::Campaign().encounterPending || GameSession::Campaign().directBattle)
		{
			/** @details （詳細）最初の黒画面が描かれるまで待ち、読み込みを含む最初の経過時間を捨てる。 */
			if (m_campaignIntroPhase == CampaignIntroPhase::WaitForDraw)
			{
				if (m_campaignIntroDrawn) { m_campaignIntroPhase=CampaignIntroPhase::FadeIn; m_campaignIntroTime=0.0f; }
				return;
			}
			if (m_campaignIntroPhase == CampaignIntroPhase::Clear)
			{
				if (!m_campaignClearPresented) return;
				/** @brief （概要）勝利条件ウィンドウの操作待ちを挟まず、自動で開始カウントへ進む。
				 * @details （詳細）直前のPresent確認は維持し、暗転が完全に明けた画面を1フレーム提示してから「3」を出す。練習案内は開戦後に別途表示する。 */
				m_campaignIntroPhase=CampaignIntroPhase::Countdown;
				m_campaignIntroTime=0.0f;
				m_countdown.Reset();
				PlayBattleCountdownCue();
				return;
			}
			const float step=(std::min)(0.05f,static_cast<float>(deltatime)/1000000.0f);
			/** @details （詳細）直前の0.05秒は導入演出が1更新で飛びすぎないための経過時間上限、0.35秒は暗転から明転までの時間。試合の攻撃周期や探索予算の制限ではない。 */
			m_campaignIntroTime+=step;
			if (m_campaignIntroPhase == CampaignIntroPhase::FadeIn && m_campaignIntroTime >= 0.35f)
			{
				m_campaignIntroPhase=CampaignIntroPhase::Clear;
				m_campaignIntroTime=0.0f;
			}
			else if (m_campaignIntroPhase == CampaignIntroPhase::Countdown)
			{
				m_countdown.Advance(static_cast<double>(deltatime)/1000000.0);
				PlayBattleCountdownCue();
				if (m_countdown.Started())
				{
					/** @details （詳細）「開戦」の描画と同じ更新で入力・AIへ進み、退場待ちによる操作遅延を作らない。 */
					m_matchStarted=true;
					m_matchOverlayTime=0.0f;
				}
			}
		}
		else
		{
			m_matchOverlayTime += static_cast<float>(deltatime) / 1000000.0f;
			if (CInputManager::GetInstance().IsKeyTriggered(DIK_RETURN))
			{
				m_matchStarted=true;
				m_matchOverlayTime=0.0f;
			}
		}
		if (!m_matchStarted) return;
	}
	if(m_practice.Active()){
		UpdateBattlePractice(static_cast<float>(deltatime)/1000000.f);
		if(m_practice.step==BattlePracticeState::Step::Complete)return;
	}
	if (m_spacingMatchEnded && (GameSession::Campaign().encounterPending || GameSession::Campaign().directBattle))
	{
		UpdateMatchEnding(deltatime);
		return;
	}
	const bool menuInputBlocked=m_gameMenu.BlockInput(CInputManager::GetInstance().IsMousePressed(CInputManager::MOUSE_LEFT) ||
		CInputManager::GetInstance().IsMousePressed(CInputManager::MOUSE_RIGHT) || CInputManager::GetInstance().IsKeyPressed(DIK_Q));
	const bool uiCapturingInput = UiRuntime::WantCaptureMouse() || ImGui::GetIO().WantTextInput || menuInputBlocked || m_gameMenuUi.PointerOverMenuButton();
	if (!m_practice.Active() && (!m_spacingMatchEnded || m_matchResultReady) && (!uiCapturingInput || m_spacingMatchEnded) &&
		CInputManager::GetInstance().IsKeyTriggered(DIK_R))
	{
		if (GameSession::Campaign().encounterPending && m_matchResultReady)
		{
			auto& campaign = GameSession::Campaign();
			if (m_matchWinner == 1) campaign.WinBattle(m_player->GetHP());
			else campaign.LoseBattle(m_spacingSettings.hp);
			SceneManager::SetCurrentScene("FieldScene");
			return;
		}
		RequestRematch();
		return;
	}
	if (m_spacingMatchEnded)
	{
		UpdateMatchEnding(deltatime);
		return;
	}
	/** @details （詳細）攻撃指示を示す塗りの寿命は実時間で進め、繰り返し攻撃では再点灯しない。 */
	if (simulationSeconds<static_cast<float>(realDelta)/1000000.f)
		deltatime=static_cast<uint64_t>(std::llround(simulationSeconds*1000000.0));
	m_playerRangeFlash=(std::max)(0.0f,m_playerRangeFlash-static_cast<float>(realDelta)/1000000.0f);
	/** @details （詳細）照準中だけ1.8秒周期で光を進める。FPSに依存せず、照準を閉じると根元へ戻す。 */
	m_qAimFlowPhase=(m_playerPoke.aiming || m_playerPoke.windingUp) ?
		std::fmod(m_qAimFlowPhase+static_cast<float>(deltatime)*m_spacingSettings.qAimFlowSpeed/1800000.0f,1.0f) : 0.0f;
	/** @details （詳細）FPSによらず一定の秒数で回す。非表示中も位相を保持し、ON/OFFで角度を飛ばさない。 */
	for (std::size_t side=0;side<m_rangeRotationAngles.size();++side)
	{
		const auto& rotation=m_spacingSettings.rangeRotation[side];
		if (rotation.enabled)
			m_rangeRotationAngles[side]=std::fmod(m_rangeRotationAngles[side]+(rotation.clockwise ? -1.0f : 1.0f)*
				2.0f*PI*static_cast<float>(deltatime)/1000000.0f/rotation.seconds,2.0f*PI);
	}

    m_combatStep = static_cast<float>(deltatime) / 1000000.0f;
    m_combatEvents.clear();
    m_playerFrameStart = m_player->getPos();
    for (const auto& e : m_enemies)
        if (dynamic_cast<BossEnemy*>(e.get())) { m_enemyFrameStart = e->getPos(); break; }
	// 前フレームのカメラシェイクを解除
	m_camera.ClearShake();

	m_hitStop.Update(deltatime); // ヒットストップ
	m_cameraShake.Update(deltatime); // カメラシェイク
	for (auto& damageNumber : m_damageNumbers) // ダメージ数字
	{
		damageNumber->Update(deltatime);
	}
	m_particleManager.Update(
		static_cast<float>(deltatime) / 1000000.0f
	);

	m_damageNumbers.erase( // ダメージ数字を消す
		std::remove_if(
			m_damageNumbers.begin(),
			m_damageNumbers.end(),
			[](const std::unique_ptr<DamageNumber>& number)
			{
				return number->IsDead();
			}),
		m_damageNumbers.end());

	//----------------------------------
	//  入力処理
	//----------------------------------
	DamageTarget* hoveredTarget = UpdateBattleHover(realDelta, uiCapturingInput);

	//----------------------------------
	// 操作
	//----------------------------------

	/** @details （詳細）地形編集・身体サイズ変更は入力処理前に反映し、古い通行保証を使わない。通常は版と半径の比較だけで終わる。 */
	if(m_useWallClickCache)PrepareWallClickCache();
	/** @details （詳細）簡単操作は常に自分を中心にし、通常操作だけ画面端移動とSpace追従を使う。 */
	const bool easyControls=ControlMode::Get()==ControlMode::Mode::Easy;
	UpdateBattleCameraInput(realDelta, uiCapturingInput, easyControls);

	//=======================================================================================
	// ヒットストップ中は更新止める
	//=======================================================================================
	if (!m_hitStop.IsActive())
	{
		ProcessBattleCommands(uiCapturingInput, easyControls, hoveredTarget);
        m_projectileTrailRenderer.AdvanceQSoftLight(static_cast<float>(deltatime)/1000000.f);
		UpdateSpacingMatch(static_cast<float>(deltatime) / 1000000.0f);
		// Q・敵陣ダメージによる決着も、通常攻撃と同じ終了演出へ入る。

		UpdateBattleActors(deltatime, uiCapturingInput);

		//----------------------------------
		//  プレイヤー/敵　攻撃更新
		//----------------------------------
		UpdateBattleAttackRequests(deltatime);

	}

	//----------------------------------
	//  当たり判定
	//----------------------------------
    if (!m_hitStop.IsActive()) ResolveCombatFrame(m_combatStep);
	/** @brief （概要）命中や決着で矢が消える前に、最終フレームの移動も軌道へ記録する。 */
	const float projectileTrailDelta = static_cast<float>(deltatime) / 1000000.0f;
	m_projectileTrailRenderer.Advance(projectileTrailDelta);
	for (const auto& arrow : m_projectiles)
	{
		m_projectileTrailRenderer.Track(arrow->order, arrow->GetPreviousPosition(),
			arrow->getSRT().pos, arrow->IsFromPlayer());
	}
    if (TryEndMatch()) return;

	//  カメラ更新
	//----------------------------------
	UpdateBattleCameraAfterMovement(uiCapturingInput, easyControls);

	//----------------------------------
	//  削除
	//----------------------------------
	CleanupBattleObjects();

}

/** @brief （概要）開始・終了の画面が提示されたことを、次の更新へ渡す。 */
void BattleScene::OnFramePresented()
{
	if(m_gameMenu.Paused())return;
	/** @details （詳細）描画の呼び出しだけで進めず、黒画面・暗転解除画面のPresentを待つ。 */
	if (!m_matchStarted)
	{
		if (m_campaignIntroPhase==CampaignIntroPhase::WaitForDraw) m_campaignIntroDrawn=true;
		if (m_campaignIntroPhase==CampaignIntroPhase::Clear) m_campaignClearPresented=true;
	}
	if (m_spacingMatchEnded && GameSession::Campaign().directBattle) m_battleEnding.Presented(m_battleEndingBlackDrawn);
}

/** @brief （概要）HPと資源による勝敗を判定し、決着処理を開始する。 */
bool BattleScene::TryEndMatch()
{
	if(m_practice.Active())return false;
	if (m_spacingMatchEnded) return true;
	if (!m_player) return false;
	if (m_matchWinner == 0) return false;

	// 勝敗確定と結果画面を分離する。以降は戦闘・AI・入力を更新せず演出だけ進める。
	m_spacingMatchEnded = true;
    m_healingFeedback.clear();
	m_guardSoundGate.Reset();
	m_sound.Stop(SOUND_LABEL_GUARD_ARROW);m_sound.Stop(SOUND_LABEL_GUARD_Q);
	m_player->SuccessBonus().Reset();
	m_spacingSuccess.Reset();
	m_sound.Stop(SOUND_LABEL_SPACING_SUCCESS);
	m_matchResultReady = false;
	m_playerRangeFlash=0;
	m_matchOverlayTime = 0.0f;
	m_battleEnding.Reset(); m_battleEndingBlackDrawn=false;
	m_battleEnding.Configure(m_spacingSettings.battleEnding[m_matchWinner==1 ? 0 : 1],m_matchWinner==1);
	if (GameSession::Campaign().directBattle) CursorController::SetCursorsHidden(true);
	m_attackMoveArmed = false;
	m_attackMoveActive = false;
	m_pendingMoveAfterCommit = false;
	m_hasAttackPath = false;
	m_hoverEnemy = nullptr;
	m_hoverResource = false;
	m_resourceSelectedTimer = 0.0f;
	m_player->StopAttack();
	m_player->StopDestination(m_player->getPos());
	m_player->ClearAttackRequest();
	m_playerPoke = PokeState{};
	m_enemyPoke = PokeState{};
	/** @brief （概要）再戦時に、前の試合のQ復帰演出を持ち越さない。 */
	m_projectiles.clear();
	m_enemyProjectiles.clear();
	m_pokeShots.clear();
	m_qOutcomes.Clear();
	m_hitStop.Reset();
	m_cameraShake.Reset();
	m_camera.ClearShake();
	if (m_playerHPBar) m_playerHPBar->SetHP(m_player->GetHP());
	for (const auto& candidate : m_enemies) candidate->SetMouseHover(false);
	// 致命傷を受けたそのフレームから開始する。固定秒数ではなく再生終了を待つ。
	UpdateMatchEnding(0);
	return true;
}

/** @brief （概要）決着後の待機・暗転・結果記録・シーン移動を進める。 */
void BattleScene::UpdateMatchEnding(uint64_t deltatime)
{
	const float dt = static_cast<float>(deltatime) / 1000000.0f;
	m_projectileTrailRenderer.Advance(dt);
    m_projectileTrailRenderer.AdvanceQSoftLight(dt);
	/** @details （詳細）死亡モーションを待つ間にも決着演出を進め、二つの待ち時間を足し合わせない。 */
	if (GameSession::Campaign().directBattle)
	{
		m_battleEnding.Configure(m_spacingSettings.battleEnding[m_matchWinner==1 ? 0 : 1],m_matchWinner==1);
		m_battleEnding.Advance(dt);
		UpdateBattleEndingAudio();
	}
	if (m_matchResultReady)
	{
		m_matchOverlayTime += dt;
		/** @details （詳細）直接対戦は、死亡モーション・演出時間・暗転の画面提示をすべて確認してからロードする。 */
		if (GameSession::Campaign().directBattle)
		{
			if (m_battleEnding.CanLeave(m_matchResultReady))
			{
				auto& result=GameSession::Result();
				result={};
				result.enemyType=GameSession::Opponent().type>=0 ? GameSession::Opponent().type : m_spacingSettings.aiBehaviorType;
				result.playerWon=m_matchWinner==1;
				result.resourceVictory=(result.playerWon ? m_playerResources : m_enemyResources)>=5;
				result.playerHp=(std::max)(0,m_player->GetHP());
				result.maxHp=m_player->GetMaxHP();
				for (const auto& candidate:m_enemies)
					if (const auto* boss=dynamic_cast<const BossEnemy*>(candidate.get())) { result.enemyHp=(std::max)(0,boss->GetHP()); break; }
				result.playerResources=m_playerResources; result.enemyResources=m_enemyResources;
				result.playerDamage=m_playerDamageDealt; result.enemyDamage=m_enemyDamageDealt;
				SaveSpacingSettings();
				SceneManager::SetCurrentScene("ResultScene");
			}
			return;
		}
		/** @details （詳細）結果を一定時間表示して暗転し、勝敗と残りHPを確定して探索へ戻る。 */
		if (GameSession::Campaign().encounterPending && m_matchOverlayTime >= 2.5f)
		{
			if (m_campaignReturnFade < 0.0f) m_campaignReturnFade=0.0f;
			else m_campaignReturnFade+=dt;
			if (m_campaignReturnFade >= 0.45f)
			{
				auto& campaign=GameSession::Campaign();
				if (m_matchWinner==1) campaign.WinBattle(m_player->GetHP());
				else campaign.LoseBattle(m_spacingSettings.hp);
				campaign.fadeInOnReturn=true;
				SceneManager::SetCurrentScene("FieldScene");
			}
		}
		return;
	}
	UpdateArcherAnimation(dt);
	UpdateEnemyArcherAnimation(dt);
	m_particleManager.Update(dt);
	for (auto& number : m_damageNumbers) number->Update(deltatime);
	m_damageNumbers.erase(std::remove_if(m_damageNumbers.begin(), m_damageNumbers.end(),
		[](const std::unique_ptr<DamageNumber>& number) { return number->IsDead(); }), m_damageNumbers.end());

	bool deathPlaying = false;
	// 資源での決着は死亡なしで即結果へ。欠損・長さ0のモーションでも進行不能にしない。
	if (m_archerReady && m_archerDeathAnimation && m_archerDeathAnimation->mDuration > 0.0)
	{
		deathPlaying = m_player && m_player->IsDead() && !m_archerAnimation.IsFinished();
		for (const auto& candidate : m_enemies)
		{
			const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
			if (boss && boss->IsDead() && !m_enemyArcherAnimation.IsFinished()) deathPlaying = true;
		}
	}
	if (!deathPlaying)
	{
		m_matchResultReady = true;
		m_matchOverlayTime = 0.0f;
	}
}

/** @brief （概要）読み込み済みの素材を保って試合の状態と配置を初期化する。 */
void BattleScene::ResetMatch()
{
#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
    /** @details （詳細）表示・配置は再戦で保ち、敵AIモニターの履歴と強調だけを新しい試合へリセットする。 */
    m_aiMonitorChanges.clear();m_aiMonitorLastAction.clear();m_aiMonitorChangedAt=0;
#endif
    if(GameSession::Practice().requested)m_practice.Start();else m_practice.Stop();
    m_practicePrepared=BattlePracticeState::Step::Inactive;
    m_practiceExit=m_practiceRetry=false;
	m_gameMenu={};m_menuPauseApplied=m_menuReturnTitle=false;m_sound.SetPaused(false);CursorController::SetGameMenuOpen(false);
	m_battleEnding.Reset(); m_battleEndingBlackDrawn=false;
	/** @details （詳細）前の勝敗音を止めてから新しい試合へ戻す。読み込み済みの単発素材は保持する。 */
	for (auto label:{SOUND_LABEL_DECISION_SOFT,SOUND_LABEL_VICTORY_REVEAL,SOUND_LABEL_VICTORY_CHIME,
		SOUND_LABEL_DEFEAT_REVEAL,SOUND_LABEL_DEFEAT_CHIME}) m_sound.Stop(label);
	CursorController::SetCursorsHidden(false);
	/** @details （詳細）前の試合の命中・取得・Q通知を再戦へ持ち越さない。GPU素材は保持する。 */
	m_qOutcomes.Clear(); m_feedbackSprites.clear(); m_hitFeedback={}; m_resourceFeedback={};
    m_healingFeedback.clear();
	m_guardSoundGate.Reset();
	m_sound.Stop(SOUND_LABEL_GUARD_ARROW);m_sound.Stop(SOUND_LABEL_GUARD_Q);
	m_qUnavailableFeedback=m_qMissFeedback=0;
	m_spacingSuccess.Reset();
	m_sound.Stop(SOUND_LABEL_SPACING_SUCCESS);
	m_qAimFlowPhase=0.0f;
	m_aiLastObservedTime=-1.0f; m_aiObservedVelocity=Vector3::Zero;
	/** @details （詳細）再戦は輪郭の初期角度から始め、前の試合の回転を持ち越さない。 */
	m_rangeRotationAngles.fill(0.0f);
	/** @details （詳細）再戦時に前の攻撃指示の塗りを持ち越さない。 */
	m_playerRangeFlash=0;
	/** @details （詳細）描画・AI・ペナルティで同じ境界を使うため試合開始時に確定する。 */
	m_activeArenaMap = m_spacingSettings.arenaMap;
	m_activeArenaMap.oldBoundary = m_spacingSettings.territoryBoundaryX;
	m_activeArenaMap.minX = m_mapMinX;
	m_activeArenaMap.maxX = m_mapMaxX;
	/** @details （詳細）左右それぞれの自陣中央から開始する。中立地帯や境界の調整も再戦時に反映する。 */
	const float centerZ = (m_mapMinZ + m_mapMaxZ) * 0.5f;
	const auto setTerritoryStart = [this, centerZ](SRT& start, float x)
	{
		// 地面からの従来の高さを保ち、配置先の床の高さへ合わせる。
		const float groundOffset = start.pos.y - m_floorCollision.GetGroundHeight(start.pos.x, start.pos.z);
		start.pos = Vector3(x, m_floorCollision.GetGroundHeight(x, centerZ) + groundOffset, centerZ);
	};
	setTerritoryStart(m_playerStartSrt, (m_mapMinX + std::clamp(m_activeArenaMap.Left(), m_mapMinX, m_mapMaxX)) * 0.5f);
	setTerritoryStart(m_enemyStartSrt, (std::clamp(m_activeArenaMap.Right(), m_mapMinX, m_mapMaxX) + m_mapMaxX) * 0.5f);
	m_playerRespawnPos = m_playerStartSrt.pos;
    m_combatEvents.clear();
    m_combatTime = 0.0;
    m_combatOrder = 0;
    m_matchWinner = 0;
    m_playerDamageDealt = m_enemyDamageDealt = 0;
    m_playerTerritoryClock = TerritoryClock{};
    m_enemyTerritoryClock = TerritoryClock{};

	// Keep this scene and every loaded GPU/Assimp resource alive. Only round state changes.
	m_projectiles.clear();
	m_projectileTrailRenderer.Clear();
	m_enemyProjectiles.clear();
	m_pokeShots.clear();
	m_damageNumbers.clear();
	m_particleManager.Clear();
	m_hitStop.Reset();
	m_cameraShake.Reset();
	m_camera.ClearShake();

	m_playerPoke = PokeState{};
	m_enemyPoke = PokeState{};
	m_resource.Reset();
    m_garden.ConfigureGrowth(m_spacingSettings.flowerInitialSeconds,m_spacingSettings.flowerRegrowSeconds);
    m_garden.Reset(true);if(m_practice.Active())m_garden.SetPracticeFlowers(false);m_flowerAiTimer=0;m_enemyFlowerGoal=nullptr;
	m_resourceTimer = 2.5f;
	m_resourceWaitDuration = 2.5f;
	m_resourceVisualAge = 0.0f;
	m_hoverResource = false;
	m_resourceSelectedTimer = 0.0f;
	m_playerResources = 0;
	m_enemyResources = 0;
	m_playerTerritoryTimer = 0.0f;
	m_enemyTerritoryTimer = 0.0f;
	m_spacingMatchEnded = false;
	m_matchResultReady = false;
	m_campaignReturnFade = -1.0f;
	m_playerLethalHitDirection = Vector3::Zero;
	m_enemyLethalHitDirection = Vector3::Zero;
	m_matchStarted = false;
	m_matchOverlayTime = 0.0f;
	m_campaignIntroPhase = CampaignIntroPhase::WaitForDraw;
	m_campaignIntroTime = 0.0f;
	m_campaignIntroDrawn = false;
	m_campaignClearPresented=false;
	m_countdown.Reset();
	/** @details （詳細）再戦では素材を保持したまま前の開始音だけを止め、新しい「3」から鳴らせる状態へ戻す。 */
	for (auto label:{SOUND_LABEL_COUNTDOWN_3,SOUND_LABEL_COUNTDOWN_2,SOUND_LABEL_COUNTDOWN_1,SOUND_LABEL_BATTLE_START}) m_sound.Stop(label);
	m_aiStateMachine.SetState(MatchIntent::Defend);
	m_aiUtilityResult = {}; m_aiUtilityHasResult = false; m_aiLastDodgedPoke = 0;
	/** @details （詳細）新しい試合の履歴に切り替える。手動固定した比較基準は残す。 */
	m_aiDiagnosticHistory.clear();
	m_aiDiagnosticHistoryIndex = -1;
	m_aiObservations.clear();
	m_aiTime = 0.0f;
	m_aiIntentRemaining = 0.0f;
	m_aiReason.clear();
	m_attackMoveArmed = false;
	m_attackMoveActive = false;
	m_attackMoveGoal = Vector3::Zero;
	m_pendingMoveAfterCommit = false;
	m_hasAttackPath = false;
	m_lastAttackTargetPos = Vector3::Zero;
	m_hoverEnemy = nullptr;
	m_smoothPath.clear();
	m_startNode = nullptr;
	m_goalNode = nullptr;
	m_playerIsRespawn = false;
	m_playerRespawnTimer = 0.0f;
	if (m_moveIndicator) m_moveIndicator->Reset();
	if (m_mouseCursor) m_mouseCursor->SetCursorType(MouseCursor::CursorType::Normal);

	if (m_player)
	{
		m_player->ResetSpacingMatch(m_playerStartSrt, m_spacingSettings.hp,
			m_spacingSettings.attackRange, m_spacingSettings.attackCycle);
		/** @details （詳細）フィールドで受けた先制ダメージだけをHPへ反映する。 */
		if (GameSession::Campaign().encounterPending)
			m_player->Damage(m_spacingSettings.hp - (std::min)(m_spacingSettings.hp,
				GameSession::Campaign().encounter.playerHp));
		m_player->SetSpacingMovementSpeed(m_spacingSettings.playerMoveSpeed);
		m_player->SetSpacingAttackPhaseRatios(m_spacingSettings.playerAttackPhases.prepare,
			m_spacingSettings.playerAttackPhases.commit, m_spacingSettings.playerAttackPhases.recovery);
		m_player->SetWorldBoundingSphere(transformBSphere(
			m_player->GetLocalBoundingSphere(), m_player->getSRT()));
		m_playerHPBar->SetMaxHP(m_player->GetMaxHP());
		m_playerHPBar->SetHP(m_player->GetHP());
		m_playerHPBar->ResetVisual();
		m_playerHPBar->SetPosition(m_player->getPos() + Vector3(0.0f, 60.0f, 0.0f));
	}
	for (auto& candidate : m_enemies)
	{
		auto* boss = dynamic_cast<BossEnemy*>(candidate.get());
		if (!boss) continue;
		boss->ResetSpacingMatch(m_enemyStartSrt, m_spacingSettings.hp,
			m_spacingSettings.attackRange, m_spacingSettings.enemyAttackCycle);
		if (GameSession::Campaign().encounterPending)
			boss->Damage(m_spacingSettings.hp - (std::min)(m_spacingSettings.hp,
				GameSession::Campaign().encounter.enemyHp));
		boss->SetSpacingMovementSpeed(m_spacingSettings.enemyMoveSpeed);
		boss->SetSpacingProjectileSpeed(m_spacingSettings.autoProjectileSpeed);
		boss->SetSpacingAttackPhaseRatios(m_spacingSettings.enemyAttackPhases.prepare,
			m_spacingSettings.enemyAttackPhases.commit, m_spacingSettings.enemyAttackPhases.recovery);
		boss->SetWorldBoundingSphere(transformBSphere(
			boss->GetLocalBoundingSphere(), boss->getSRT()));
		boss->GetHPBar()->ResetVisual();
		m_aiDestination = boss->getPos();
		break;
	}

	Vector3 resourcePosition(m_activeArenaMap.map == 0 ? m_activeArenaMap.oldBoundary : (m_mapMinX + m_mapMaxX) * 0.5f, 0.0f, 0.0f);
	if (Node* node = m_navigationGrid.FindAdjacentWalkableNode(
		m_navigationGrid.GetNodeFromWorld(resourcePosition)))
		resourcePosition = node->worldPos;
	resourcePosition.y = m_floorCollision.GetGroundHeight(resourcePosition.x,
		resourcePosition.z) + 30.0f;
	m_resource.Place(resourcePosition);

	if (m_archerReady && m_archerIdleAnimation)
	{
		m_archerAnimation.PlayAnimation(m_archerIdleAnimation, true, 1.0f);
		m_enemyArcherAnimation.PlayAnimation(m_archerIdleAnimation, true, 1.0f);
		m_archerAnimationState = ArcherAnimationState::Idle;
		m_enemyArcherAnimationState = ArcherAnimationState::Idle;
		m_archerAttackSequence = 0;
		m_enemyArcherAttackSequence = 0;
		m_archerMesh.SetArrowVisible(false);
		if (m_player)
		{
			m_archerSrt.rot = m_player->getSRT().rot;
			m_archerSrt.pos = m_player->getPos() + Vector3(0.0f, m_archerGroundOffset, 0.0f);
		}
		m_enemyArcherSrt = m_enemyStartSrt;
		m_enemyArcherSrt.scale = m_archerSrt.scale;
		m_enemyArcherSrt.pos += Vector3(0.0f, m_archerGroundOffset, 0.0f);
		UpdateArcherAnimation(0.0f);
		UpdateEnemyArcherAnimation(0.0f);
	}

	m_camera = Camera{};
	const Vector3 playerStart = m_player ? m_player->getPos() : m_playerStartSrt.pos;
	m_camera.SetPosition(Vector3(playerStart.x, 400.0f, playerStart.z - 250.0f));
	m_camera.SetLookat(Vector3(playerStart.x, 0.0f, playerStart.z));
	m_camera.SetUP(Vector3(0.0f, 1.0f, 0.0f));
}

/** @brief （概要）既存の再戦可能条件を確認し、設定保存と試合初期化へ接続する。 */
void BattleScene::RequestRematch()
{
	/** @details （詳細）直接対戦の決着後は、調整ボタンからも専用リザルトへの遷移を飛ばさない。 */
	if (m_spacingMatchEnded && GameSession::Campaign().directBattle) return;
	if (m_spacingMatchEnded && !m_matchResultReady) return;
	SaveSpacingSettings();
	ResetMatch();
}

