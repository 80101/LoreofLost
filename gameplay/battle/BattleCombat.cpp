/** @file
 * @brief （概要）通常攻撃・Q・資源・陣地ダメージと命中結果の確定。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../../scene/BattleScene.h"
#include "BattleGeometry.h"
#include "MatchCombatRules.h"
#include "../session/FieldCampaignState.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
using BattleGeometry::ShotSpawnPosition;

/** @details （詳細）陣営ごとの基準秒数を選び、発射割合と再生速度を掛け合わせる。発動中はPokeStateに確定した時間を使う。 */
float BattleScene::GetQWindupDuration(bool enemy) const
{
	return (std::max)(0.0f, enemy ? m_spacingSettings.enemyQWindup : m_spacingSettings.qWindup) *
		std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f) /
		std::clamp(m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f);
}

/** @brief （概要）設定した再生速度からQの反動時間を求める。 */
float BattleScene::GetQRecoveryDuration() const
{
	return (std::max)(0.0f, m_spacingSettings.qRecovery) /
		std::clamp(m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f);
}

/** @brief （概要）プレイヤーの確定済み通常攻撃から追尾矢を生成する。 */
void BattleScene::CreateProjectile(DamageTarget* target)
{

	//if (target == nullptr)
	//{
	//	OutputDebugStringA("Target NULL\n");
	//	return;
	//}

	//char buf[128];
	//sprintf_s(buf,
	//	"Target=%p Dead=%d\n",
	//	target,
	//	target->IsDead());

	//OutputDebugStringA(buf);

	if (target == nullptr || target->IsDead())
	{
		return;
	}

    if (m_player->GetAttackResourceGeneration() != target->GetGeneration()) return;
    SpawnAutoShot(true, target,
        ShotSpawnPosition(m_player->getPos(), m_spacingSettings.playerAutoSpawnOffset, m_player->getSRT().rot.y),
        m_player->GetAttackReleaseOffset());
	m_player->ConsumeSuccessAttack();
}

/** @brief （概要）敵の確定済み通常攻撃から追尾矢を生成する。 */
void BattleScene::CreateBossProjectile(const Vector3& startPos, const Vector3&, float, bool)
{
    float offset = 0.0f;
    float yaw = 0.0f;
    for (const auto& e : m_enemies)
        if (const auto* boss = dynamic_cast<const BossEnemy*>(e.get()))
        {
            offset = boss->GetAttackReleaseOffset();
            yaw = boss->getSRT().rot.y;
            break;
        }
    SpawnAutoShot(false, nullptr,
        ShotSpawnPosition(startPos, m_spacingSettings.enemyAutoSpawnOffset, yaw), offset);
}

/** @brief （概要）発射時刻と攻撃順序を記録した通常攻撃の矢を生成する。 */
void BattleScene::SpawnAutoShot(bool fromPlayer, DamageTarget* target, const Vector3& start, float releaseOffset)
{
    auto shot = std::make_unique<projectile>(this);
    shot->init();
    const float begin = std::clamp(releaseOffset, 0.0f, m_combatStep);
    Vector3 actorTravel = Vector3::Zero;
    if (fromPlayer) actorTravel = m_player->getPos() - m_playerFrameStart;
    else for (const auto& e : m_enemies)
        if (dynamic_cast<BossEnemy*>(e.get())) { actorTravel = e->getPos() - m_enemyFrameStart; break; }
    // Character update is already complete. Reconstruct its position at release.
    shot->setPosition(start - actorTravel * (m_combatStep > 0 ? 1.0f - begin / m_combatStep : 0.0f));
    shot->SetFromPlayer(fromPlayer);
    shot->SetSpeed(m_spacingSettings.autoProjectileSpeed);
    shot->SetDamage(FieldCampaignState::kAttackDamage);
    /** @details （詳細）資源の照準高0は資源の基準位置を狙う指定。人物側は設定の照準高さを使い、発射位置の補正値や衝突カプセル半径とは分ける。 */
    shot->SetAimHeight(target == &m_resource || m_garden.Find(target) ? 0.0f :
        (fromPlayer ? m_spacingSettings.playerAutoAimHeight : m_spacingSettings.enemyAutoAimHeight));
    if (target) shot->SetTarget(target);
    else shot->SetPlayerTarget(m_player.get());
    shot->frameBegin = begin;
    shot->launchedAt = m_combatTime + shot->frameBegin;
    shot->order = ++m_combatOrder;
    m_projectiles.push_back(std::move(shot));
}

/** @brief （概要）現在の形状と設定からプレイヤーの命中判定カプセルを取得する。 */
GM31::GE::Collision::BoundingCapsule BattleScene::PlayerHitCapsule() const
{
	const auto& sphere = m_player->GetWorldBoundingSphere();
	Vector3 center = sphere.center + Vector3(0.0f, m_spacingSettings.playerHitOffsetY, 0.0f);
	const Vector3 halfAxis(0.0f, m_spacingSettings.playerHitAxisLength * 0.5f, 0.0f);
	return GM31::GE::Collision::SetBoundingCapsule(center - halfAxis, center + halfAxis,
		sphere.radius * m_spacingSettings.playerHitRadiusScale);
}

/** @brief （概要）現在の形状と設定から指定した敵の命中判定カプセルを取得する。 */
GM31::GE::Collision::BoundingCapsule BattleScene::EnemyHitCapsule(const enemy& target) const
{
	const auto& sphere = target.GetWorldBoundingSphere();
	Vector3 center = sphere.center + Vector3(0.0f, m_spacingSettings.enemyHitOffsetY, 0.0f);
	const Vector3 halfAxis(0.0f, m_spacingSettings.enemyHitAxisLength * 0.5f, 0.0f);
	return GM31::GE::Collision::SetBoundingCapsule(center - halfAxis, center + halfAxis,
		sphere.radius * m_spacingSettings.enemyHitRadiusScale);
}

/** @brief （概要）資源の再出現・能力値の反映・Qの進行・AI判断を既存順序で更新する。 */
void BattleScene::UpdateSpacingMatch(float dt)
{
	if (!m_player) return;
	const float step = (std::max)(0.0f, dt);
    /** @details （詳細）練習の待ち時間は実行時だけ3秒へ短縮する。設定オブジェクトや保存ファイルに代入しない。 */
    const bool flowerPractice=m_practice.step==BattlePracticeState::Step::Flower;
    m_garden.ConfigureGrowth(flowerPractice ? BattlePracticeState::FlowerGrowSeconds : m_spacingSettings.flowerInitialSeconds,
        flowerPractice ? BattlePracticeState::FlowerGrowSeconds : m_spacingSettings.flowerRegrowSeconds);
    m_garden.Advance(step);
	if (m_resource.IsDead() && !m_practice.Active())
	{
		m_resourceTimer = (std::max)(0.0f, m_resourceTimer - step);
		if (m_resourceTimer <= 0.0f)
		{
			m_resource.Spawn();
			m_resourceVisualAge = 0.0f;
		}
	}
	if (!m_resource.IsDead()) m_resourceVisualAge += step;
	const float cycle = m_player->getPos().x > m_activeArenaMap.Right()
		? m_spacingSettings.enemyTerritoryAttackCycle
		: m_spacingSettings.attackCycle;
	m_player->SetSpacingMovementSpeed(m_spacingSettings.playerMoveSpeed);
	m_player->SetSpacingAttackCycle(cycle);
	m_player->SetSpacingAttackPhaseRatios(m_spacingSettings.playerAttackPhases.prepare,
		m_spacingSettings.playerAttackPhases.commit, m_spacingSettings.playerAttackPhases.recovery);
	m_player->SetSpacingAttackRange(m_spacingSettings.attackRange);
	m_player->SetSpacingMaxHP(m_practice.PlayerMaxHP(m_spacingSettings.hp));

	BossEnemy* boss = nullptr;
	for (auto& candidate : m_enemies)
	{
		boss = dynamic_cast<BossEnemy*>(candidate.get());
		if (boss) break;
	}
	if (boss)
	{
		boss->SetSpacingMovementSpeed(m_spacingSettings.enemyMoveSpeed);
		boss->SetSpacingProjectileSpeed(m_spacingSettings.autoProjectileSpeed);
		boss->SetSpacingAttackRange(m_spacingSettings.attackRange);
		boss->SetSpacingMaxHP(m_spacingSettings.hp);
		boss->SetSpacingAttackPhaseRatios(m_spacingSettings.enemyAttackPhases.prepare,
			m_spacingSettings.enemyAttackPhases.commit, m_spacingSettings.enemyAttackPhases.recovery);
        /** @details （詳細）通常間合い課題だけ準備1.4秒・確定0.2秒・後隙0.4秒を確保する。段階遷移とキャンセル条件は本番のまま。 */
        const bool normalPractice=m_practice.step==BattlePracticeState::Step::NormalSpacing;
        if(normalPractice)boss->SetSpacingAttackPhaseRatios(.7f,.1f,.2f);
		boss->SetSpacingAttackInterval(normalPractice ? 2.f : boss->getPos().x < m_activeArenaMap.Left()
			? m_spacingSettings.enemyTerritoryAttackCycle
			: m_spacingSettings.enemyAttackCycle);
	}

	const auto advancePoke = [step](PokeState& state)
	{
		state.cooldownTimer = (std::max)(0.0f, state.cooldownTimer - step);
		state.recoveryTimer = (std::max)(0.0f, state.recoveryTimer - step);
		if (state.windingUp)
		{
			/** @details （詳細）入力を受けたステップからため時間を進め、1描画フレームの余分な待ちを加えない。 */
            if (state.windupFresh) state.windupFresh = false;
			{
                state.releaseOffset = (std::min)(step, state.windupTimer);
                state.windupTimer = (std::max)(0.0f, state.windupTimer - step);
            }
		}
	};
	advancePoke(m_playerPoke);
	if (!m_debugEnemyStopped || m_practice.Active()) advancePoke(m_enemyPoke);

	if (boss && !boss->IsDead() && !m_spacingMatchEnded && (!m_debugEnemyStopped || m_practice.Active()))
	{
		UpdateEnemyAI(boss, step);
		/** @details （詳細）資源への通常矢は実在する同一世代だけを対象にする。確定済みの矢は既存処理が世代を検査する。 */
		boss->SetPrototypeResourceTarget(m_resource.getPos(), m_resource.GetGeneration(),
			m_aiStateMachine.GetState() == MatchIntent::Resource && !m_aiObservations.empty() &&
			m_aiObservations.front().resourceActive && m_aiObservations.front().resourceGeneration == m_resource.GetGeneration() && !m_resource.IsDead());
	}

    const auto releaseQ = [this](PokeState& state, bool fromPlayer)
    {
        if (!state.windingUp || state.windupTimer > 0.0f) return;
        state.windingUp = false;
        PokeShot shot{};
        shot.position = state.start;
        shot.previousPosition = state.start;
        shot.direction = state.direction;
        shot.remaining = m_spacingSettings.qRange;
        /** @details （詳細）練習相手のQは狙った位置の少し先で終了し、回避結果を長い弾の寿命待ちにしない。本番の射程は維持する。 */
        if(m_practice.Active()&&!fromPlayer)shot.remaining=(std::min)(shot.remaining,(m_practiceShotTarget-state.start).Length()+80.f);
        shot.fromPlayer = fromPlayer;
        shot.speed = m_spacingSettings.qProjectileSpeed;
        shot.radius = m_spacingSettings.qWidth;
        shot.damage = m_spacingSettings.qDamage;
        shot.frameBegin = std::clamp(state.releaseOffset, 0.0f, m_combatStep);
        shot.launchedAt = m_combatTime + shot.frameBegin;
        shot.order = ++m_combatOrder;
        m_qOutcomes.Begin(shot.order);
        m_pokeShots.push_back(shot);
        m_projectileTrailRenderer.EmitQSoftLight(shot.position,fromPlayer,false);
        state.recoveryTimer = state.activeRecovery;
        state.recoveryDuration = state.activeRecovery;
    };
    releaseQ(m_playerPoke, true);
    /** @details （詳細）停止中はQのため時間と発射も止める。発射済みの矢と被ダメージは通常通り扱う。 */
    if (!m_debugEnemyStopped || m_practice.Active()) releaseQ(m_enemyPoke, false);

	m_player->SetSpacingActionLock(
		m_playerPoke.windingUp || m_playerPoke.recoveryTimer > 0.0f);
	if (boss)
	{
		boss->SetSpacingSkillLock(
			m_enemyPoke.windingUp || m_enemyPoke.recoveryTimer > 0.0f);
	}

}

/** @brief （概要）陣地内の滞在区間から時刻付きのペナルティを追加する。 */
void BattleScene::QueueTerritoryEvents(float dt, BossEnemy* boss)
{
	/** @details （詳細）練習は陣地課題だけ有効。無効化・成功時に猶予を捨て、次の課題へダメージを持ち越さない。 */
	if(m_practice.Active()&&!m_practice.TerritoryDamageEnabled(false)){
		m_playerTerritoryTimer=m_enemyTerritoryTimer=0;
		m_playerTerritoryClock=TerritoryClock{};m_enemyTerritoryClock=TerritoryClock{};return;
	}
    const auto queue = [this, dt](const Vector3& start, const Vector3& end, bool playerVictim,
        double& elapsed, TerritoryClock& clock)
    {
        if (!m_practice.TerritoryDamageEnabled(m_spacingSettings.territoryPenaltyEnabled))
        {
            elapsed = 0; clock = TerritoryClock{}; return;
        }
        const float sign = playerVictim ? 1.0f : -1.0f;
        const float boundary = playerVictim ? m_activeArenaMap.Right() : m_activeArenaMap.Left();
        const float a = (start.x - boundary) * sign;
        const float b = (end.x - boundary) * sign;
        if (a <= 0 && b <= 0) { elapsed = 0; clock = TerritoryClock{}; return; }
        float begin = 0, finish = dt;
        if (a <= 0) begin = dt * (-a / (b - a));
        if (b <= 0) finish = dt * (a / (a - b));
        if (clock.nextDamage < 0 || a <= 0)
        {
            elapsed = 0;
            clock.nextDamage = (std::max)(0.0f, m_spacingSettings.territoryGraceSeconds);
            clock.interval = (std::max)(0.1f, m_spacingSettings.territoryDamageInterval);
            clock.damage = m_spacingSettings.territoryDamage;
        }
        const double before = elapsed;
        const double after = before + finish - begin;
        // First tick is exactly grace, subsequent ticks are grace + n * interval.
        // Keep overshoot and every tick when a slow frame spans multiple intervals.
        MatchCombat::TerritoryTicks(before, finish - begin, clock.nextDamage, clock.interval, [&](double offset)
        {
            const double time = begin + offset;
            m_combatEvents.push_back({time, m_combatTime - before + begin,
                ++m_combatOrder, !playerVictim, false, 0, clock.damage,
                Vector3(playerVictim ? -1.0f : 1.0f, 0, 0), true});
        });
        elapsed = after;
        if (b <= 0) { elapsed = 0; clock = TerritoryClock{}; }
    };
    queue(m_playerFrameStart, m_player->getPos(), true, m_playerTerritoryTimer, m_playerTerritoryClock);
    /** @details （詳細）練習相手の陣地被害は無効。プレイヤーの被害は既存の練習用HP1保護を通す。 */
    if (boss && !m_practice.Active()) queue(m_enemyFrameStart, boss->getPos(), false, m_enemyTerritoryTimer, m_enemyTerritoryClock);
}

/** @brief （概要）通常矢・Q・資源・陣地ダメージを命中時刻の順に確定する。 */
void BattleScene::ResolveCombatFrame(float dt)
{
    if (dt <= 0 || m_matchWinner != 0) return;
    BossEnemy* boss = nullptr;
    for (const auto& e : m_enemies)
        if ((boss = dynamic_cast<BossEnemy*>(e.get()))) break;
    if (!boss) return;
    const Vector3 playerTravel = m_player->getPos() - m_playerFrameStart;
    const Vector3 enemyTravel = boss->getPos() - m_enemyFrameStart;
    QueueTerritoryEvents(dt, boss);

    /** @details （詳細）両陣営の通常矢を同じ移動・命中形状の規則で扱い、資源への古い世代の攻撃は命中処理前に破棄する。 */
    for (auto& arrow : m_projectiles)
    {
        if (arrow->IsDead()) continue;
        const bool resource = arrow->GetTarget() == &m_resource;
        HealingFlower* flower=m_garden.Find(arrow->GetTarget());
        if ((resource && (m_resource.IsDead() || arrow->GetTargetGeneration() != m_resource.GetGeneration())) ||
            (flower && (flower->IsDead() || arrow->GetTargetGeneration()!=flower->GetGeneration())))
        { arrow->Kill(); continue; }
        const auto sphere = flower ? flower->GetWorldBoundingSphere() : m_resource.GetWorldBoundingSphere();
        const auto target = resource || flower
            ? GM31::GE::Collision::SetBoundingCapsule(sphere.center, sphere.center, sphere.radius)
            : (arrow->IsFromPlayer() ? EnemyHitCapsule(*boss) : PlayerHitCapsule());
        const Vector3 targetTravel = resource || flower ? Vector3::Zero : (arrow->IsFromPlayer() ? enemyTravel : playerTravel);
        arrow->SetAimCapsule(target);
        arrow->SetCollisionRadius(m_spacingSettings.autoProjectileHitRadius);
        const float begin = std::clamp(arrow->frameBegin, 0.0f, dt);
        arrow->update(static_cast<uint64_t>((dt - begin) * 1000000.0f));
        if (arrow->IsDead()) continue;
        const float travel = (arrow->getSRT().pos - arrow->GetPreviousPosition()).Length();
        const float duration = (std::min)(dt - begin, travel / (std::max)(1.0f, arrow->GetSpeed()));
        float contact = 0.0f;
        if (MatchCombat::MovingContact(arrow->GetPreviousPosition(), arrow->getSRT().pos,
            m_spacingSettings.autoProjectileHitRadius,
            target, targetTravel, begin / dt, (begin + duration) / dt, contact))
        {
            m_combatEvents.push_back({begin + contact * duration, arrow->launchedAt, arrow->order,
                arrow->IsFromPlayer(), resource, arrow->GetTargetGeneration(), arrow->GetDamage(), arrow->GetDirection(), false,false,
                arrow->GetPreviousPosition()+(arrow->getSRT().pos-arrow->GetPreviousPosition())*contact,flower});
            arrow->Kill();
        }
        else if (arrow->HasArrived()) arrow->Kill();
        arrow->frameBegin = 0;
    }

    std::vector<PokeShot> flying,finished;
    for (PokeShot shot : m_pokeShots)
    {
        shot.previousPosition = shot.position;
        const float begin = std::clamp(shot.frameBegin, 0.0f, dt);
        const float duration = (std::min)(dt - begin, shot.remaining / (std::max)(1.0f, shot.speed));
        const float travel = shot.speed * duration;
        const Vector3 end = shot.position + shot.direction * travel;
        m_projectileTrailRenderer.TrackQSoftLight(shot.position,end,duration,shot.softLightRemainder,shot.fromPlayer);
        float contact = 0.0f;
        /** @details （詳細）命中後もQを残し、キャラクターと資源をそれぞれ一度ずつ貫通する。 */
        if (!shot.hitCharacter && MatchCombat::MovingContact(shot.position, end, shot.radius,
            shot.fromPlayer ? EnemyHitCapsule(*boss) : PlayerHitCapsule(),
            shot.fromPlayer ? enemyTravel : playerTravel, begin / dt, (begin + duration) / dt, contact))
        {
            m_combatEvents.push_back({begin + contact * duration, shot.launchedAt, shot.order,
                shot.fromPlayer, false, 0, shot.damage, shot.direction, false,true,shot.position+(end-shot.position)*contact});
            shot.hitCharacter = true;
        }
        if (!m_resource.IsDead() && shot.hitResourceGeneration != m_resource.GetGeneration())
        {
            const auto sphere = m_resource.GetWorldBoundingSphere();
            const auto capsule = GM31::GE::Collision::SetBoundingCapsule(sphere.center, sphere.center, sphere.radius);
            if (MatchCombat::FirstContact(shot.position, end, shot.radius, capsule, contact))
            {
                /** @details （詳細）通常攻撃と同じ命中時刻の列へ追加し、先着した側だけが取得する。 */
                shot.hitResourceGeneration = m_resource.GetGeneration();
                m_combatEvents.push_back({begin + contact * duration, shot.launchedAt, shot.order,
                    shot.fromPlayer, true, shot.hitResourceGeneration, 1, shot.direction, false,true,shot.position+(end-shot.position)*contact});
            }
        }
        if (shot.remaining - travel > 0.001f)
        {
            shot.position = end;
            shot.remaining -= travel;
            shot.frameBegin = 0;
            flying.push_back(shot);
        }
        else { shot.position=end; finished.push_back(shot); }
    }
    m_pokeShots = std::move(flying);

    std::stable_sort(m_combatEvents.begin(), m_combatEvents.end(), MatchCombat::Earlier<CombatEvent>);
    for (const CombatEvent& hit : m_combatEvents)
    {
        if (hit.flower)
        {
            /** @details （詳細）通常矢と同じ接触時刻順で先着を確定する。Qはこのイベントを作らず、勝利資源の数も増やさない。 */
            const int hp=hit.fromPlayer ? m_player->GetHP() : boss->GetHP();
            if (hp<=0 || !hit.flower->growth.TryHarvest(hit.generation)) continue;
            const int maximum=hit.fromPlayer ? m_player->GetMaxHP() : boss->GetMaxHP();
            const int amount=HealingFlowerRules::HealedHP(hp,maximum)-hp;
            if (hit.fromPlayer) m_player->Heal(amount);
            else boss->Heal(amount);
            hit.flower->growth.Advance((std::max)(0.f,dt-static_cast<float>(hit.time)));
            const int healed=(hit.fromPlayer ? m_player->GetHP() : boss->GetHP())-hp;
            AddHealingFeedback(hit.flower->getPos(),hit.fromPlayer,healed);
            if(hit.fromPlayer&&healed>0)m_practice.CollectedFlower();
            /** @details （詳細）取得確認は既存命中音を高めの音程・控えめな音量で使う。新しい音源や勝利資源の紫演出は追加しない。 */
            m_sound.Play(SOUND_LABEL_HIT,1.4f,.3f);
        }
        else if (hit.resource)
        {
            if (m_resource.IsDead() || m_resource.GetGeneration() != hit.generation) continue;
            const Vector3 resourcePosition=m_resource.getPos();
            m_resource.Damage(1);
            int& resources = hit.fromPlayer ? m_playerResources : m_enemyResources;
            ++resources;
            if(hit.fromPlayer && m_practice.Active())m_practice.CollectedResource();
            if (hit.q) m_qOutcomes.Succeed(hit.order);
            /** @details （詳細）配列の0/1は自分/敵、0～4は資源5枠の番号。0.75は新規取得枠の強調秒数、紫の欠片開始位置のY+8はワールド高さの見た目補正。 */
            m_resourceFeedback[hit.fromPlayer ? 0 : 1][std::clamp(resources-1,0,4)]=0.75f;
            AddCombatFeedback(2,resourcePosition+Vector3(0,8,0),hit.direction,hit.fromPlayer);
            AddCombatFeedback(hit.q ? 1 : 0,resourcePosition+Vector3(0,8,0),hit.direction,hit.fromPlayer);
            m_sound.Play(SOUND_LABEL_HIT,1.55f,0.32f);
            m_resourceTimer = (std::max)(0.0f, m_spacingSettings.resourceInterval -
                (dt - static_cast<float>(hit.time)));
			m_resourceWaitDuration = m_spacingSettings.resourceInterval;
            if (resources >= 5) m_matchWinner = hit.fromPlayer ? 1 : 2;
        }
        else
        {
            const int hp = hit.fromPlayer ? boss->GetHP() : m_player->GetHP();
            if (hp <= 0) continue;
            /** @details （詳細）無敵でも接触・通常矢消去・Q貫通は既存通り。陣地被害は防がず、接触時刻で期限を評価する。 */
            if(!hit.fromPlayer && !hit.territory && m_practice.SpacingEffectsAllowed() &&
                m_player->SuccessBonus().Invulnerable(dt-hit.time)) {
                AddGuardFeedback(hit.q,hit.contactPosition,hit.direction);
                continue;
            }
            /** @details （詳細）練習はHP1を残し、何度失敗しても死亡・勝敗・リザルトへ進まない。採点は実際の接触結果で行う。 */
            const int damage = std::clamp(hit.damage, 0, m_practice.Active() ? (std::max)(0,hp-1) : hp);
            if(m_practice.Active()&&!hit.territory){if(hit.fromPlayer)m_practice.PlayerHit(hit.q);else m_practice.EnemyHit();}
            if (damage<=0) continue;
            if (hit.q) m_qOutcomes.Succeed(hit.order);
            if (hit.fromPlayer)
            {
                boss->Damage(damage);
                m_playerDamageDealt += damage; // Includes damage dealt by the player's territory.
                boss->StartHitFlash();
                if (boss->IsDead()) { m_enemyLethalHitDirection = hit.direction; m_matchWinner = 1; }
            }
            else
            {
                m_player->Damage(damage);
                m_enemyDamageDealt += damage;
                if (m_player->IsDead()) { m_playerLethalHitDirection = hit.direction; m_matchWinner = 2; }
            }
            if (!hit.territory)
            {
                const Vector3 position = hit.fromPlayer ? boss->getPos() : m_player->getPos();
                m_hitFeedback[hit.fromPlayer ? 1 : 0]=0.2f;
                AddCombatFeedback(hit.q ? 1 : 0,hit.q ? hit.contactPosition : position+Vector3(0,18,0),hit.direction,hit.fromPlayer);
                m_sound.Play(SOUND_LABEL_HIT,hit.q ? 1.18f : 1.0f,hit.q ? 0.8f : 0.7f);
                m_particleManager.Emit(position+Vector3(0,16,0), hit.direction, 3);
                auto number = std::make_unique<DamageNumber>();
                number->Start(damage, position + Vector3(0,20,0), hit.direction,
                    m_camera, hit.q ? 23.0f : 20.0f, hit.q ? D2D1::ColorF(0.65f,0.91f,1.0f) : D2D1::ColorF(1.0f,0.89f,0.65f));
                m_damageNumbers.push_back(std::move(number));
            }
        }
        // Later impacts cannot change a winner already decided by first contact.
        if (m_matchWinner != 0) break;
    }
    /** @details （詳細）最終区間での命中も解決してから空振りを判定する。決着で消える弾は空振り扱いにしない。 */
    for (const auto& shot:finished)
    {
        if(m_practice.Active()&&!shot.fromPlayer&&!shot.hitCharacter){
            Vector3 moved=m_player->getPos()-m_practiceShotTarget;moved.y=0;
            m_practice.DodgedQ(moved.LengthSquared()>=20.f*20.f);
        }
        const bool missed=m_qOutcomes.Finish(shot.order);
        if (missed && m_matchWinner==0)
        {
            AddCombatFeedback(3,shot.position,shot.direction,shot.fromPlayer);
            if (shot.fromPlayer) m_qMissFeedback=0.65f;
        }
    }
    m_combatTime += dt;
}

/** @brief （概要）モーションが確定した通常攻撃の発射要求を処理する。 */
void BattleScene::UpdateBattleAttackRequests(uint64_t deltatime)
{
		// プレイヤーの攻撃更新
		// プレイヤーが攻撃可能状態ならプレイヤーが攻撃生成
		if (m_player->IsAttackRequest())
		{
			CreateProjectile(m_player->GetAttackRequestTarget());

			m_player->ClearAttackRequest();
		}

		// 敵の攻撃更新
		for (auto& p : m_enemyProjectiles)
		{
			p->update(deltatime);
		}
		// 敵が攻撃可能状態なら敵が攻撃生成
		for (auto& e : m_enemies)
		{
			if (auto* boss = dynamic_cast<BossEnemy*>(e.get()))
			{
                if (auto* flower=boss->GetHealingFlowerAttackRequest())
                {
                    const int generation=boss->GetHealingFlowerRequestGeneration();
                    boss->ClearHealingFlowerAttackRequest();
                    if(!flower->IsDead() && flower->GetGeneration()==generation)
                        SpawnAutoShot(false,flower,ShotSpawnPosition(boss->getPos(),m_spacingSettings.enemyAutoSpawnOffset,boss->getSRT().rot.y),boss->GetAttackReleaseOffset());
                }
				if (boss->IsResourceAttackRequest())
				{
					boss->ClearResourceAttackRequest();
                    if (!m_resource.IsDead() && boss->GetResourceAttackGeneration() == m_resource.GetGeneration())
						SpawnAutoShot(false, &m_resource,
							ShotSpawnPosition(boss->getPos(), m_spacingSettings.enemyAutoSpawnOffset, boss->getSRT().rot.y),
							boss->GetAttackReleaseOffset());
				}
				// Prototype match uses the boss as its only opponent.
				if (boss->IsAttackRequest())
				{
					CreateBossProjectile(
						boss->getPos(),
						boss->GetAttackTargetPosition(),
						boss->GetProjectileSpeed(),
						false);

					boss->ClearAttackRequest();
				}
			}
		}
}

/** @brief （概要）死亡対象への参照を解除し、終了した弾と障害物を整理する。 */
void BattleScene::CleanupBattleObjects()
{
	// 削除フラグが立っているオブジェクトを削除
	for (auto& structure : m_structures)
	{
		if (!structure->IsDead())
		{
			continue;
		}

		if (structure->IsObstacleRemoved())
		{
			continue;
		}

		auto bs = structure->GetWorldBoundingSphere();

		m_navigationGrid.RemoveObstacle( // 建造物で通れない場所を通れるように
			bs.center,
			bs.radius);

		structure->SetObstacleRemoved(true);
	}

	// 敵オブジェクトを破棄する前に参照を解除する。
	// 対象が死亡しても発射済みの攻撃・後隙とアタックムーブの指示は残す。
	if (DamageTarget* target = m_player->GetAttackTarget(); target && target->IsDead())
	{
		m_player->ClearAttackTarget();
	}
	for (auto& p : m_projectiles)
	{
		if (DamageTarget* target = p->GetTarget(); target && target->IsDead())
		{
			p->SetTarget(nullptr);
			p->Kill();
		}
	}
	m_projectiles.erase(
		std::remove_if(
			m_projectiles.begin(),
			m_projectiles.end(),
			[](const std::unique_ptr<projectile>& p)
			{
				return p->IsDead();
			}),
		m_projectiles.end());

	m_enemyProjectiles.erase(
		std::remove_if(
			m_enemyProjectiles.begin(),
			m_enemyProjectiles.end(),
			[](const std::unique_ptr<EnemyProjectile>& p)
			{
				return p->isDestroyed();
			}),
		m_enemyProjectiles.end());
}
