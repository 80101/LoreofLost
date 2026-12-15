/** @file
 * @brief （概要）移動・接地・形状更新とキャラクターモーションの接続。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../../scene/BattleScene.h"
#include "BattleGeometry.h"
#include "../../system/core/FrameRate.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
using BattleGeometry::QSpawnPosition;
using BattleGeometry::transformBSphere;
using BattleGeometry::transformBCapsule;

namespace {
	/** @brief （概要）Qの後だけ反動モーションの再生を始める位置。
	 *  @details （詳細）冒頭の弓を引き直す動きを飛ばし、引き切った姿勢に近い10/21フレームから始める。
	 *  通常攻撃の反動はこの値を使わず、従来どおり最初から再生する。
	 */
	constexpr float kQRecoilStartFraction = 10.0f / 21.0f;
}

/** @brief （概要）Qのためと反動を確定済みの攻撃時間に合わせて再生する。 */
bool BattleScene::UpdateQAnimation(const PokeState& poke, CAnimationObject& animation,
	ArcherAnimationState& state, SRT& transform, float dt)
{
	if (!poke.windingUp && poke.recoveryTimer <= 0.0f) return false;
	const ArcherAnimationState desiredState = poke.windingUp
		? ArcherAnimationState::QWindup : ArcherAnimationState::QRecovery;
	const aiAnimation* clip = poke.windingUp ? m_archerQChargeAnimation : m_archerRecoilAnimation;
	if (!clip) return false;
	if (state != desiredState)
	{
		float transitionSeconds = 0.0f;
		if (desiredState == ArcherAnimationState::QRecovery && state == ArcherAnimationState::QWindup)
		{
			/** @brief （概要）矢が生成される瞬間に、引き切った最後の姿勢を確定する。
			 *  @details （詳細）この姿勢から反動へ短く補間し、発射判定や硬直時間は変更しない。
			 */
			animation.SetNormalizedTime(poke.releaseTiming * m_archerQChargeEndFraction);
			transitionSeconds = (std::min)(0.06f, poke.recoveryDuration);
		}
		else if (desiredState == ArcherAnimationState::QWindup &&
			(state == ArcherAnimationState::Idle || state == ArcherAnimationState::Run))
			transitionSeconds = (std::min)(m_spacingSettings.qEntryTransitionSeconds, poke.windupDuration);
		else if (animation.IsTransitioning())
			transitionSeconds = animation.GetTransitionTimeRemaining();
		animation.PlayAnimation(clip, false, 1.0f, true, transitionSeconds);
		state = desiredState;
	}
	const float duration = poke.windingUp ? poke.windupDuration : poke.recoveryDuration;
	const float remaining = poke.windingUp ? poke.windupTimer : poke.recoveryTimer;
	/** @brief （概要）Qの発射時刻は変えず、素材の発射直前の姿勢まで再生する。
	 *  @details （詳細）発射後の部分は別の反動モーションが担当するため、ため中には再生しない。
	 */
	const float phaseProgress = duration > 0.0f ? 1.0f - remaining / duration : 1.0f;
	const float clipProgress = poke.windingUp
		? phaseProgress * poke.releaseTiming * m_archerQChargeEndFraction
		: kQRecoilStartFraction + (1.0f - kQRecoilStartFraction) * phaseProgress;
	animation.SetNormalizedTime(clipProgress, dt);
	transform.rot.y = std::atan2(-poke.direction.x, -poke.direction.z);
	return true;
}

/** @brief （概要）死亡時の倒れ込みを一度再生し、最後の姿勢を保持する。 */
void BattleScene::UpdateDeathAnimation(CAnimationObject& animation, ArcherAnimationState& state, float dt)
{
	if (!m_archerDeathAnimation) return;
	if (state != ArcherAnimationState::Death)
	{
		// 現在の姿勢から一度だけ遷移する。倒れる際の腰の移動もモーションどおり残す。
		animation.PlayAnimation(m_archerDeathAnimation, false, 1.0f, false, 0.12f);
		state = ArcherAnimationState::Death;
	}
	// 非ループ再生なので、終了後は倒れた最後の姿勢を保持する。
	animation.Update(dt);
}

/** @brief （概要）プレイヤーの行動段階と移動に対応するモデル姿勢を更新する。 */
void BattleScene::UpdateArcherAnimation(float dt)
{
	if (!m_archerReady || !m_player)
	{
		return;
	}
	m_archerSrt.rot = m_player->getSRT().rot;
	m_archerSrt.pos = m_player->getPos() + Vector3(0.0f, m_archerGroundOffset, 0.0f);
	if (m_player->IsDead())
	{
		if (m_playerLethalHitDirection.LengthSquared() > 0.0001f)
			m_archerSrt.rot.y = std::atan2(m_playerLethalHitDirection.x,
				m_playerLethalHitDirection.z) - m_deathFallLocalYaw;
		UpdateDeathAnimation(m_archerAnimation, m_archerAnimationState, dt);
		return;
	}
	if (UpdateQAnimation(m_playerPoke, m_archerAnimation, m_archerAnimationState, m_archerSrt, dt))
	{
		// Keep both the logical facing and its interpolation target in the Q direction.
		m_player->SetFacingDirection(m_playerPoke.direction);
		return;
	}

	ArcherAnimationState desiredState = ArcherAnimationState::Idle;
	const aiAnimation* desiredAnimation = m_archerIdleAnimation;
	bool loop = true;
	float playbackSpeed = 1.0f;

	if (!m_spacingMatchEnded && m_player->IsAttackWindup() && m_archerAttackAnimation)
	{
		desiredState = ArcherAnimationState::Attack;
		desiredAnimation = m_archerAttackAnimation;
		loop = false;
		const double ticksPerSecond = m_archerAttackAnimation->mTicksPerSecond > 0.0
			? m_archerAttackAnimation->mTicksPerSecond : 25.0;
		const float clipDuration = static_cast<float>(
			m_archerAttackAnimation->mDuration / ticksPerSecond);
		// 攻撃前と攻撃確定の合計時間にモーションを合わせる。
		playbackSpeed = clipDuration / std::max(0.01f, m_player->GetAttackDrawDuration());
	}
	else if (!m_spacingMatchEnded && m_player->IsAttackRecovery() && !m_player->IsMoving() && m_archerRecoilAnimation)
	{
		desiredState = ArcherAnimationState::Recoil;
		desiredAnimation = m_archerRecoilAnimation;
		loop = false;
		const double ticksPerSecond = m_archerRecoilAnimation->mTicksPerSecond > 0.0
			? m_archerRecoilAnimation->mTicksPerSecond
			: 25.0;
		const float clipDuration = static_cast<float>(
			m_archerRecoilAnimation->mDuration / ticksPerSecond);
		playbackSpeed = clipDuration / std::max(0.01f, m_player->GetAttackRecoilDuration());
	}
	else if (!m_spacingMatchEnded && m_player->IsMoving() && m_archerRunAnimation)
	{
		desiredState = ArcherAnimationState::Run;
		desiredAnimation = m_archerRunAnimation;
	}
	m_archerMesh.SetArrowVisible(desiredState == ArcherAnimationState::Attack);

	const bool newAttack = desiredState == ArcherAnimationState::Attack &&
		m_archerAttackSequence != m_player->GetAttackSequence();
	if (desiredAnimation && (desiredState != m_archerAnimationState || newAttack))
	{
		float transitionSeconds = 0.0f;
		if (desiredState == ArcherAnimationState::Attack && m_archerAnimationState != ArcherAnimationState::Attack)
			transitionSeconds = (std::min)(m_spacingSettings.attackEntryTransitionSeconds,
				m_player->GetAttackDrawDuration());
		if (desiredState == ArcherAnimationState::Recoil && m_archerAnimationState != ArcherAnimationState::Recoil)
			transitionSeconds = (std::min)(m_spacingSettings.attackTransitionSeconds,
				m_player->GetAttackRecoveryTimeRemaining());
		if (desiredState == ArcherAnimationState::Idle || desiredState == ArcherAnimationState::Run)
		{
			if (m_archerAnimationState == ArcherAnimationState::QRecovery)
				transitionSeconds = m_spacingSettings.qTransitionSeconds;
			else if (m_archerAnimationState == ArcherAnimationState::Attack || m_archerAnimationState == ArcherAnimationState::Recoil)
				transitionSeconds = m_spacingSettings.attackTransitionSeconds;
			else if (m_archerAnimation.IsTransitioning())
				transitionSeconds = m_archerAnimation.GetTransitionTimeRemaining();
			else if (m_archerAnimationState == ArcherAnimationState::Idle || m_archerAnimationState == ArcherAnimationState::Run)
				transitionSeconds = m_spacingSettings.locomotionTransitionSeconds;
		}
		m_archerAnimation.PlayAnimation(
			desiredAnimation,
			loop,
			playbackSpeed,
			desiredState == ArcherAnimationState::Run,
			transitionSeconds);
		m_archerAnimationState = desiredState;
		if (desiredState == ArcherAnimationState::Attack)
		{
			m_archerAttackSequence = m_player->GetAttackSequence();
		}
	}

	m_archerAnimation.Update(dt);
	if (desiredState == ArcherAnimationState::Attack) m_archerAnimation.SetNormalizedTime(m_player->GetAttackDrawProgress());
	if (desiredState == ArcherAnimationState::Recoil) m_archerAnimation.SetNormalizedTime(m_player->GetAttackRecoilProgress());

	const SRT playerSrt = m_player->getSRT();
	m_archerSrt.rot = playerSrt.rot;
	m_archerSrt.pos = playerSrt.pos + Vector3(0.0f, m_archerGroundOffset, 0.0f);
}

/** @brief （概要）敵の行動段階と移動に対応するモデル姿勢を更新する。 */
void BattleScene::UpdateEnemyArcherAnimation(float dt)
{
	if (!m_archerReady)
	{
		return;
	}

	auto bossIt = std::find_if(m_enemies.begin(), m_enemies.end(),
		[](const std::unique_ptr<enemy>& candidate)
		{
			return dynamic_cast<BossEnemy*>(candidate.get()) != nullptr;
		});
	if (bossIt == m_enemies.end())
	{
		return;
	}

	auto* boss = static_cast<BossEnemy*>(bossIt->get());
	m_enemyArcherSrt = boss->getSRT();
	m_enemyArcherSrt.scale = m_archerSrt.scale;
	m_enemyArcherSrt.pos = boss->getPos() + Vector3(0.0f, m_archerGroundOffset, 0.0f);
	if (boss->IsDead())
	{
		if (m_enemyLethalHitDirection.LengthSquared() > 0.0001f)
			m_enemyArcherSrt.rot.y = std::atan2(m_enemyLethalHitDirection.x,
				m_enemyLethalHitDirection.z) - m_deathFallLocalYaw;
		UpdateDeathAnimation(m_enemyArcherAnimation, m_enemyArcherAnimationState, dt);
		return;
	}
	/** @details （詳細）デバッグ停止中も死亡演出は完走させる。生存中の姿勢だけを保持する。 */
	if (m_debugEnemyStopped && !m_practice.Active()) return;
	if (UpdateQAnimation(m_enemyPoke, m_enemyArcherAnimation, m_enemyArcherAnimationState, m_enemyArcherSrt, dt))
	{
		// Retain the Q facing in the AI transform when the visual override ends.
		SRT enemyTransform = boss->getSRT();
		enemyTransform.rot.y = m_enemyArcherSrt.rot.y;
		boss->setSRT(enemyTransform);
		return;
	}
	ArcherAnimationState desiredState = ArcherAnimationState::Idle;
	const aiAnimation* desiredAnimation = m_archerIdleAnimation;
	bool loop = true;
	float playbackSpeed = 1.0f;

	if (!m_spacingMatchEnded && boss->IsSpacingAttackDraw() && m_archerAttackAnimation)
	{
		desiredState = ArcherAnimationState::Attack;
		desiredAnimation = m_archerAttackAnimation;
		loop = false;
		const double ticksPerSecond = m_archerAttackAnimation->mTicksPerSecond > 0.0
			? m_archerAttackAnimation->mTicksPerSecond : 25.0;
		const float clipDuration = static_cast<float>(
			m_archerAttackAnimation->mDuration / ticksPerSecond);
		const float windupDuration = (std::max)(0.01f, boss->GetSpacingAttackDrawDuration());
		if (clipDuration > 0.0f)
		{
			playbackSpeed = clipDuration / windupDuration;
		}
	}
	else if (!m_spacingMatchEnded && boss->IsSpacingAttackRecovery() && m_archerRecoilAnimation && !boss->HasPath())
	{
		desiredState = ArcherAnimationState::Recoil;
		desiredAnimation = m_archerRecoilAnimation;
		loop = false;
		const double ticksPerSecond = m_archerRecoilAnimation->mTicksPerSecond > 0.0
			? m_archerRecoilAnimation->mTicksPerSecond : 25.0;
		const float clipDuration = static_cast<float>(m_archerRecoilAnimation->mDuration / ticksPerSecond);
		playbackSpeed = clipDuration / (std::max)(0.01f, boss->GetSpacingAttackRecoilDuration());
	}
	else if (!m_spacingMatchEnded && boss->HasPath() && !boss->IsMovementLocked() && m_archerRunAnimation)
	{
		desiredState = ArcherAnimationState::Run;
		desiredAnimation = m_archerRunAnimation;
	}

	const bool newEnemyAttack = desiredState == ArcherAnimationState::Attack && m_enemyArcherAttackSequence != boss->GetSpacingAttackSequence();
	if (desiredAnimation && (desiredState != m_enemyArcherAnimationState || newEnemyAttack))
	{
		float transitionSeconds = 0.0f;
		if (desiredState == ArcherAnimationState::Attack && m_enemyArcherAnimationState != ArcherAnimationState::Attack)
			transitionSeconds = (std::min)(m_spacingSettings.attackEntryTransitionSeconds,
				boss->GetSpacingAttackDrawDuration());
		if (desiredState == ArcherAnimationState::Recoil && m_enemyArcherAnimationState != ArcherAnimationState::Recoil)
			transitionSeconds = (std::min)(m_spacingSettings.attackTransitionSeconds,
				boss->GetSpacingAttackRecoveryRemaining());
		if (desiredState == ArcherAnimationState::Idle || desiredState == ArcherAnimationState::Run)
		{
			if (m_enemyArcherAnimationState == ArcherAnimationState::QRecovery)
				transitionSeconds = m_spacingSettings.qTransitionSeconds;
			else if (m_enemyArcherAnimationState == ArcherAnimationState::Attack || m_enemyArcherAnimationState == ArcherAnimationState::Recoil)
				transitionSeconds = m_spacingSettings.attackTransitionSeconds;
			else if (m_enemyArcherAnimation.IsTransitioning())
				transitionSeconds = m_enemyArcherAnimation.GetTransitionTimeRemaining();
			else if (m_enemyArcherAnimationState == ArcherAnimationState::Idle || m_enemyArcherAnimationState == ArcherAnimationState::Run)
				transitionSeconds = m_spacingSettings.locomotionTransitionSeconds;
		}
		m_enemyArcherAnimation.PlayAnimation(
			desiredAnimation,
			loop,
			playbackSpeed,
			desiredState == ArcherAnimationState::Run,
			transitionSeconds);
		m_enemyArcherAnimationState = desiredState;
		if (desiredState == ArcherAnimationState::Attack) m_enemyArcherAttackSequence = boss->GetSpacingAttackSequence();
	}
	m_enemyArcherAnimation.Update(dt);
	if (desiredState == ArcherAnimationState::Attack) m_enemyArcherAnimation.SetNormalizedTime(boss->GetSpacingAttackDrawProgress());
	if (desiredState == ArcherAnimationState::Recoil) m_enemyArcherAnimation.SetNormalizedTime(boss->GetSpacingAttackRecoilProgress());

	const SRT bossSrt = boss->getSRT();
	m_enemyArcherSrt = bossSrt;
	m_enemyArcherSrt.scale = m_archerSrt.scale;
	m_enemyArcherSrt.pos = bossSrt.pos + Vector3(0.0f, m_archerGroundOffset, 0.0f);
}

/** @brief （概要）追跡・移動・接地・当たり判定形状・モーションを順に更新する。 */
void BattleScene::UpdateBattleActors(uint64_t deltatime, bool uiCapturingInput)
{
		/** @details （詳細）確定した攻撃の発射後に、保留していた移動を開始する。 */
		if (m_pendingMoveAfterCommit && !m_player->IsAttackCommitted())
		{
			m_pendingMoveAfterCommit = false;
			MovePlayerWithPath(m_pendingMoveGoal);
		}
		if (m_attackMoveActive && !m_pendingMoveAfterCommit) UpdateAttackMove();

		DamageTarget* target = m_player->GetAttackTarget();

		// 直接指定した対象の追跡経路だけを更新する。
		// Prototype auto-attacks follow only the explicitly selected opponent.
		if (!m_player->IsAttackWindup() &&
			target && !target->IsDead())
		{
			if (!m_player->IsTargetInAttackRange(target))
			{
				// 敵がある程度移動した場合だけ経路を再計算
				float targetMoveDistance = (target->getPos() - m_lastAttackTargetPos).Length();

				if (!m_player->IsMoving() || !m_hasAttackPath || targetMoveDistance > 20.0f)
				{
					Vector3 goal = ResolveMoveGoal(target->getPos());

					MovePlayerWithPath(goal);

					m_lastAttackTargetPos = target->getPos();

					m_hasAttackPath = true;
				}
			}
		}

		// プレイヤー更新
		m_player->SetGameplayInputBlocked(uiCapturingInput);
		m_player->update(deltatime);

		// プレイヤーの現在位置
		SRT playerSRT = m_player->getSRT();

		// 高さ補正
		float groundY =
			m_floorCollision.GetGroundHeight(
				playerSRT.pos.x,
				playerSRT.pos.z);
		float targetY = groundY + m_player->GetWorldBoundingSphere().radius;
		/** @brief （概要）床への接近率を経過秒数で計算し、高FPSでも補正速度を一定にする。 */
		playerSRT.pos.y += (targetY - playerSRT.pos.y) * FrameRate::Blend(0.2f,static_cast<float>(deltatime)/1000000.0f);

		// 壁補正
		playerSRT.pos =
			m_wallCollision.ResolveWallCollision(
				playerSRT.pos,
				m_player->GetWorldBoundingSphere().radius);
		m_player->setPosition(playerSRT.pos);
		if (m_playerPoke.aiming)
		{
			// Keep the ground indicator attached to the player after movement.
			Vector3 aim = GetMouseWorldPos() - m_player->getPos();
			aim.y = 0.0f;
			if (aim.LengthSquared() > 0.001f)
			{
				aim.Normalize();
				m_playerPoke.direction = aim;
			}
			m_playerPoke.start = QSpawnPosition(m_player->getPos(), m_spacingSettings.playerQSpawnOffset, m_playerPoke.direction);
		}

		// ワールドBoundingSphere更新
		m_player->SetWorldBoundingSphere(
			transformBSphere(
				m_player->GetLocalBoundingSphere(),
				m_player->getSRT()));

		if (m_archerReady)
		{
			UpdateArcherAnimation(static_cast<float>(deltatime) / 1000000.0f);
		}

		// 射程範囲位置更新
		SRT rangeSRT = m_rangeIndicator->getSRT();
		Vector3 playerPos = m_player->getPos();
		rangeSRT.pos = playerPos;
		//rangeSRT.pos.y = 0.02f;
		float range = m_player->GetAttackRange();
		rangeSRT.scale = Vector3(range, 1.0f, range);
		m_rangeIndicator->setSRT(rangeSRT);

		// HPバー更新
		m_playerHPBar->SetHP(m_player->GetHP());
		m_playerHPBar->SetMaxHP(m_player->GetMaxHP());

		// プレイヤーの頭上に配置
		Vector3 hpBarPos = playerPos;
		hpBarPos.y += 60.0f;
		m_playerHPBar->SetPosition(hpBarPos);
		// カメラ
		m_playerHPBar->SetViewMatrix(m_camera.GetViewMatrix());

		// クリック位置更新
		m_moveIndicator->update(deltatime);

		//----------------------------------
		//  建造物更新
		//----------------------------------
		for (auto& s : m_structures)
		{
			if (s->IsDead())
			{
				continue;
			}

			s->update(deltatime);
		}

		// 建造物のワールド当たり判定更新
		for (auto& s : m_structures)
		{
			if (s->IsDead())
			{
				continue;
			}

			s->SetWorldBoundingSphere(
				transformBSphere(
					s->GetLocalBoundingSphere(),
					s->getSRT()));

			// 実際の当たり判定用BoundingCapsule
			s->SetWorldBoundingCapsule(
				transformBCapsule(
					s->GetLocalBoundingCapsule(),
					s->getSRT()));
		}

		//----------------------------------
		//  敵更新
		//----------------------------------
		for (auto& e : m_enemies)
		{
			/*if (auto* boss = dynamic_cast<BossEnemy*>(e.get()))
			{
				if (boss->IsRepositioning())
				{
					continue;
				}
			}*/

			if (!m_debugEnemyStopped && e->NeedRepath())
			{
				MoveEnemyWithPath(e.get());
				e->ResetRepathTimer();
			}
		}

		for (auto& e : m_enemies)
		{
			/** @details （詳細）移動と通常攻撃の段階をまとめて停止し、再開時は途中から継続する。 */
			auto* boss=dynamic_cast<BossEnemy*>(e.get());
			const auto before=boss ? boss->GetSpacingEscapeSequence() : 0;
			if (!m_debugEnemyStopped || m_practice.Active() || e->IsDead()) e->update(deltatime);
			/** @details （詳細）準備中の実キャンセルだけを一度通知する。通常間合い課題以外の練習・決着・死亡時には時計もSEも開始しない。 */
			if (boss && boss->GetSpacingEscapeSequence()!=before && m_practice.SpacingEffectsAllowed() &&
				m_matchStarted && !m_spacingMatchEnded && !m_player->IsDead() && !boss->IsDead()) {
				/** @details （詳細）付与は成功イベントごとに行い、演出OFFや連続演出制限とは切り離す。 */
				m_player->SuccessBonus().Grant();
                m_practice.EscapedNormalAttack();
				if (m_spacingSuccess.Trigger(true) && m_spacingSettings.spacingSuccess.soundEnabled)
					m_sound.Play(SOUND_LABEL_SPACING_SUCCESS,1.f,m_spacingSettings.spacingSuccess.Validated().volume);
			}
		}

		// 敵の高さを地面に
		for (auto& e : m_enemies)
		{
			SRT enemySRT = e->getSRT();

			float groundY =
				m_floorCollision.GetGroundHeight(
					enemySRT.pos.x,
					enemySRT.pos.z);

			float targetY =
				groundY + e->GetLocalBoundingSphere().radius;

			// プレイヤーと同じように滑らかに補正
			enemySRT.pos.y +=
				(targetY - enemySRT.pos.y) * FrameRate::Blend(0.2f,static_cast<float>(deltatime)/1000000.0f);
			enemySRT.pos = m_wallCollision.ResolveWallCollision(
				enemySRT.pos,
				e->GetLocalBoundingSphere().radius * enemySRT.scale.x);

			e->setPosition(enemySRT.pos);
		}

		// ローカルBSをワールドBSに
		for (auto& e : m_enemies)
		{
			e->SetWorldBoundingSphere(
				transformBSphere(
					e->GetLocalBoundingSphere(),
					e->getSRT()));
		}
		UpdateEnemyArcherAnimation(static_cast<float>(deltatime) / 1000000.0f);

}
