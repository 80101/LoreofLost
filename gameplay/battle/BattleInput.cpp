/** @file
 * @brief （概要）対戦の対象選択・操作指示・カメラ入力。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
#include "../../scene/BattleScene.h"
#include "BattleGeometry.h"
#include "../../system/input/InputManager.h"
#include "../../system/input/CDirectInput.h"
#include "../../system/math/Utility.h"
#include "MatchCombatRules.h"
#include "../../Application.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
using BattleGeometry::DistanceXZ;
using BattleGeometry::QSpawnPosition;

/** @brief （概要）床へのレイ判定からクリック位置を取得し、床がない場合は従来の基準平面へ投影する。 */
Vector3 BattleScene::GetMouseWorldPos()
{
	int mouseX = CInputManager::GetInstance().GetMouseX();
	int mouseY = CInputManager::GetInstance().GetMouseY();

	Vector3 nearPos(
		(float)mouseX,
		(float)mouseY,
		0.0f);

	Vector3 farPos(
		(float)mouseX,
		(float)mouseY,
		1.0f);

	Matrix4x4 world = Matrix4x4::Identity;

	Vector3 nearWorld =
		utility::UnprojectSimpleMath(
			nearPos,
			0, 0,
			Application::GetWidth(),
			Application::GetHeight(),
			0.0f,
			1.0f,
			m_camera.GetProjMatrix(),
			m_camera.GetViewMatrix(),
			world);

	Vector3 farWorld =
		utility::UnprojectSimpleMath(
			farPos,
			0, 0,
			Application::GetWidth(),
			Application::GetHeight(),
			0.0f,
			1.0f,
			m_camera.GetProjMatrix(),
			m_camera.GetViewMatrix(),
			world);

	Vector3 dir = farWorld - nearWorld;
	dir.Normalize();

	Vector3 hitPos;

	if (m_floorCollision.RayCastGround(
		nearWorld,
		dir,
		hitPos))
	{
		return hitPos;
	}

	// 床コリジョンが無い場所は今まで通り
	float t = -nearWorld.y / dir.y;

	return nearWorld + dir * t;
}

/** @brief （概要）現在のカメラとマウス座標から対象選択用のレイを作る。 */
GM31::GE::Collision::Ray BattleScene::GetMouseRay()
{
	int mouseX = CInputManager::GetInstance().GetMouseX();
	int mouseY = CInputManager::GetInstance().GetMouseY();

	Vector3 nearPos(
		(float)mouseX,
		(float)mouseY,
		0.0f);

	Vector3 farPos(
		(float)mouseX,
		(float)mouseY,
		1.0f);

	Matrix4x4 world = Matrix4x4::Identity;

	Vector3 nearWorld =
		utility::UnprojectSimpleMath(
			nearPos,
			0, 0,
			Application::GetWidth(),
			Application::GetHeight(),
			0.0f,
			1.0f,
			m_camera.GetProjMatrix(),
			m_camera.GetViewMatrix(),
			world);

	Vector3 farWorld =
		utility::UnprojectSimpleMath(
			farPos,
			0, 0,
			Application::GetWidth(),
			Application::GetHeight(),
			0.0f,
			1.0f,
			m_camera.GetProjMatrix(),
			m_camera.GetViewMatrix(),
			world);

	GM31::GE::Collision::Ray ray;
	ray.origin = nearWorld;
	ray.direction = farWorld - nearWorld;
	ray.direction.Normalize();

	return ray;
}

/** @brief （概要）クリック用カプセルに重なる最も手前の敵を選ぶ。 */
enemy* BattleScene::PickEnemy()
{
	GM31::GE::Collision::Ray ray = GetMouseRay();

	enemy* result = nullptr;

	float nearestDistance = FLT_MAX;

	for (auto& enemy : m_enemies)
	{
		if (enemy->IsDead())
		{
			continue;
		}


		float hitDistance;

		if (GM31::GE::Collision::CollisionRayCapsule(
			ray.origin, ray.direction, EnemyHitCapsule(*enemy), hitDistance))
		{
			if (hitDistance < nearestDistance)
			{
				nearestDistance = hitDistance;
				result = enemy.get();
			}
		}
	}

	return result;
}

/** @brief （概要）敵と資源から既存の優先順位で指定対象を選ぶ。 */
DamageTarget* BattleScene::PickTarget()
{
	if (enemy* opponent = PickEnemy()) return opponent;
	if (!m_resource.IsDead())
	{
		const auto ray = GetMouseRay();
		float hitDistance = 0.0f;
		// The resource model is taller than its projectile hit sphere; use a larger sphere for clicks only.
		auto clickSphere = m_resource.GetWorldBoundingSphere();
		clickSphere.radius = 35.0f;
		if (GM31::GE::Collision::CollisionRaySphere(ray.origin, ray.direction,
			clickSphere, hitDistance))
			return &m_resource;
	}
    return m_garden.Pick(GetMouseRay());
}

/** @brief （概要）通常攻撃の直接指定と、硬直中の指示を既存の規則で反映する。 */
void BattleScene::OrderPlayerAttack(DamageTarget* target)
{
	if (!m_player->CanControl() || m_playerPoke.aiming || !target || target->IsDead())
	{
		return;
	}

	// 直接指定への切り替えでは移動指示だけを解除する。
	if (m_player->GetAttackTarget() == target)
	{
		// 同じ対象への再指示は攻撃・後隙・モーションの再生時刻を維持する。
		return;
	}

	// 別の対象への指示は現在の動作を中断するが、発射済みの待ち時間は残す。
	m_player->StopAttack();
	m_player->StopDestination(m_player->getPos());
	m_player->StartAttack(target);
	m_hasAttackPath = false;
	// 射程外の場合の経路は通常の追跡更新で作成する。
}

/** @brief （概要）クリック地点を基準に射程内の攻撃対象を選び、移動指示へ接続する。 */
void BattleScene::UpdateAttackMove()
{
	if (!m_attackMoveActive || !m_player || !m_player->CanControl() || m_pendingMoveAfterCommit) return;

	DamageTarget* nearest = nullptr;
	float nearestDistance = FLT_MAX;
	for (const auto& candidate : m_enemies)
	{
		auto* boss = dynamic_cast<BossEnemy*>(candidate.get());
		if (!boss || boss->IsDead()) continue;
		if (MatchCombat::ConsiderAttackMoveTarget(m_player->getPos(), m_attackMoveClickPosition,
			boss->getPos(), m_player->GetAttackRange(), nearestDistance))
		{
			nearest = boss;
		}
	}
	if (!m_resource.IsDead() && MatchCombat::ConsiderAttackMoveTarget(m_player->getPos(),
		m_attackMoveClickPosition, m_resource.getPos(), m_player->GetAttackRange(), nearestDistance))
	{
		nearest = &m_resource;
	}
    /** @details （詳細）簡単操作の攻撃移動でも満開の花を取得できる。Qやつぼみは対象にしない。 */
    for (auto& flower:m_garden.Flowers())
        if (!flower.IsDead() && MatchCombat::ConsiderAttackMoveTarget(m_player->getPos(),
            m_attackMoveClickPosition,flower.getPos(),m_player->GetAttackRange(),nearestDistance)) nearest=&flower;
	if (nearest)
	{
		m_attackMoveActive = false;
		OrderPlayerAttack(nearest);
	}
	else if (!m_player->IsMoving() && DistanceXZ(m_player->getPos(), m_attackMoveGoal) < 12.0f)
	{
		m_attackMoveActive = false;
	}
}

/** @brief （概要）敵と資源のホバー状態を更新する。 */
DamageTarget* BattleScene::UpdateBattleHover(uint64_t deltatime, bool uiCapturingInput)
{
	// 敵と資源のホバーは右クリックと同じ選択判定を使う。
	DamageTarget* hoveredTarget = uiCapturingInput ? nullptr : PickTarget();
	m_hoverEnemy = dynamic_cast<enemy*>(hoveredTarget);
	m_hoverResource = hoveredTarget == &m_resource;
    m_garden.SetHoveredTarget(hoveredTarget);
	m_resourceSelectedTimer = (std::max)(0.0f,
		m_resourceSelectedTimer - static_cast<float>(deltatime) / 1000000.0f);

	for (auto& e : m_enemies)
	{
		e->SetMouseHover(false);
	}

	if (m_hoverEnemy != nullptr && !uiCapturingInput)
	{
		m_hoverEnemy->SetMouseHover(true);
	}

	return hoveredTarget;
}

/** @brief （概要）移動前の追従・画面端カメラ操作を更新する。 */
void BattleScene::UpdateBattleCameraInput(uint64_t deltatime, bool uiCapturingInput, bool easyControls)
{
	if (easyControls || (!uiCapturingInput && CInputManager::GetInstance().IsKeyPressed(DIK_SPACE)))
	{
		Vector3 playerPos = m_player->getSRT().pos;

		// ズーム率からカメラ距離を計算
		float zoom = (std::max)(m_spacingSettings.minimumCameraZoom, m_camera.GetZoomRate());

		// カメラ位置
		Vector3 cameraPos = playerPos;
		cameraPos.y = 400.0f * zoom;   // 高さは固定
		cameraPos.z -= 250.0f * zoom;

		m_camera.SetPosition(cameraPos);

		// 注視点
		m_camera.SetLookat(Vector3(playerPos.x, 0.0f, playerPos.z));
	}
	// SPACEを押していなく、マウス座標が画面端にあるならマウス方向にカメラ移動
	else if (!uiCapturingInput)
	{
		const int border = 40;      // 画面端20px
		/** @brief （概要）従来の65fpsで毎回10単位の速度を、秒単位へ換算する。 */
        const float speed = 650.0f * static_cast<float>(deltatime) / 1000000.0f;

		int mouseX = CDirectInput::GetInstance().GetMousePosX();
		int mouseY = CDirectInput::GetInstance().GetMousePosY();

		// マウス座標デバック表示
		/*char buf[64];
		sprintf_s(buf, "mouseX=%d  mouseY=%d\n", mouseX, mouseY);
		OutputDebugStringA(buf);*/

		Vector3 pos = m_camera.GetPosition();
		Vector3 look = m_camera.GetLookat();

		// クランプ マイナス座標にしない
		if (mouseX < 0)
		{
			mouseX = 0;
		}
		else if (mouseX >= Application::GetWidth())
		{
			mouseX = Application::GetWidth() - 1;
		}
		if (mouseY < 0)
		{
			mouseY = 0;
		}
		else if (mouseY >= Application::GetHeight())
		{
			mouseY = Application::GetHeight() - 1;
		}

		// 左
		if (mouseX <= border)
		{
			pos.x -= speed;
			look.x -= speed;
		}
		// 右
		if (mouseX >= Application::GetWidth() - border)
		{
			pos.x += speed;
			look.x += speed;
		}
		// 上
		if (mouseY <= border)
		{
			pos.z += speed;
			look.z += speed;
		}
		// 下
		if (mouseY >= Application::GetHeight() - border)
		{
			pos.z -= speed;
			look.z -= speed;
		}

		// カメラX座標を制限
		const float minX = m_mapMinX;
		const float maxX = m_mapMaxX;
		if (look.x < minX)
		{
			look.x = minX;
		}
		else if (look.x > maxX)
		{
			look.x = maxX;
		}
		pos.x = look.x; // X座標はlookと同じ
		// カメラZ座標を制限
		const float minZ = m_mapMinZ;
		const float maxZ = m_mapMaxZ;
		if (look.z < minZ)
		{
			look.z = minZ;
		}
		else if (look.z > maxZ)
		{
			look.z = maxZ;
		}

		// ズーム率からカメラ距離を計算
		float zoom = (std::max)(m_spacingSettings.minimumCameraZoom, m_camera.GetZoomRate());

		pos.y = 400.0f * zoom;
		pos.z = look.z - 250.0f * zoom;

		m_camera.SetPosition(pos);
		m_camera.SetLookat(look);
	}

}

/** @brief （概要）通常攻撃・移動・停止・Qの入力とカーソルを処理する。 */
void BattleScene::ProcessBattleCommands(bool uiCapturingInput, bool easyControls, DamageTarget* hoveredTarget)
{
		if (easyControls) m_attackMoveArmed=false;
		if (!easyControls && !uiCapturingInput && CInputManager::GetInstance().IsKeyTriggered(DIK_A))
			m_attackMoveArmed = true;

		if (!uiCapturingInput && (easyControls || m_attackMoveArmed) &&
			CInputManager::GetInstance().IsMouseTriggered(CInputManager::MOUSE_LEFT))
		{
			m_playerRangeFlash=m_playerRangeFlashDuration=m_spacingSettings.rangeFillSeconds;
			m_attackMoveArmed = false;
			DamageTarget* clickedTarget = PickTarget();
			if (clickedTarget)
			{
				m_pendingMoveAfterCommit = false;
				// A-clicking a visible target is a direct attack-move target order.
				// Chase that target instead of walking to its ground point or choosing another nearby target.
				m_attackMoveActive = false;
				if (auto* clickedEnemy = dynamic_cast<enemy*>(clickedTarget))
					clickedEnemy->StartSelected();
				else if (clickedTarget == &m_resource)
					m_resourceSelectedTimer = 0.45f;
				OrderPlayerAttack(clickedTarget);
			}
			else
			{
				m_attackMoveActive = true;
				m_attackMoveClickPosition = GetMouseWorldPos();
				m_attackMoveGoal = ResolveMoveGoal(m_attackMoveClickPosition);
				m_player->StopAttack();
				m_pendingMoveAfterCommit = m_player->IsAttackCommitted();
				m_pendingMoveGoal = m_attackMoveGoal;
				if (!m_pendingMoveAfterCommit) MovePlayerWithPath(m_attackMoveGoal);
				m_moveIndicator->Show(m_attackMoveClickPosition, true);
				UpdateAttackMove();
			}
		}

		// マウス右クリック操作　敵をクリックしてたらプレイヤー攻撃生成　してないなら移動
		if (!uiCapturingInput && CInputManager::GetInstance().IsMouseTriggered(CInputManager::MOUSE_RIGHT))
		{
			m_attackMoveArmed = false;
			m_attackMoveActive = false;
			m_pendingMoveAfterCommit = false;
			DamageTarget* target = PickTarget();

			if (target)
			{
				m_playerRangeFlash=m_playerRangeFlashDuration=m_spacingSettings.rangeFillSeconds;
				if (auto* e = dynamic_cast<enemy*>(target))
				{
					e->StartSelected();
				}
				else if (target == &m_resource)
				{
					m_resourceSelectedTimer = 0.45f;
				}

				OrderPlayerAttack(target);
			}
			else
			{
                ApplyGroundMoveCommand(GetMouseWorldPos());
			}
		}

		// Sキー押したら移動を止める
		if (!uiCapturingInput && CInputManager::GetInstance().IsKeyPressed(DIK_S))
		{
			m_attackMoveArmed = false;
			m_attackMoveActive = false;
			m_pendingMoveAfterCommit = false;
			m_player->StopAttack();
			m_player->StopDestination(m_player->getPos());
		}
		//----------------------------------
		//  プレイヤー更新
		//----------------------------------
		/** @details （詳細）準備中の通知はQを押した瞬間だけ。ため・攻撃硬直による受付不可とは区別する。 */
		if (!uiCapturingInput && CInputManager::GetInstance().IsKeyTriggered(DIK_Q) &&
			m_playerPoke.cooldownTimer>0.0f && m_player->CanControl() && !m_player->IsDead() &&
			!m_playerPoke.aiming && !m_playerPoke.windingUp && m_playerPoke.recoveryTimer<=0.0f && !m_player->IsAttackWindup())
			m_qUnavailableFeedback=0.65f;
		if (!uiCapturingInput && CInputManager::GetInstance().IsKeyTriggered(DIK_Q) &&
			m_playerPoke.cooldownTimer <= 0.0f && !m_playerPoke.aiming && !m_playerPoke.windingUp &&
			m_playerPoke.recoveryTimer <= 0.0f && m_player->CanControl() &&
			!m_player->IsAttackWindup())
		{
			Vector3 aim = GetMouseWorldPos() - m_player->getPos();
			aim.y = 0.0f;
			if (aim.LengthSquared() <= 0.001f)
			{
				aim = Vector3(sinf(m_player->getSRT().rot.y), 0.0f, -cosf(m_player->getSRT().rot.y));
			}
			aim.Normalize();
			m_playerPoke.aiming = true;
			m_qUnavailableFeedback=m_qMissFeedback=0;
			m_playerPoke.start = QSpawnPosition(m_player->getPos(), m_spacingSettings.playerQSpawnOffset, m_playerPoke.direction);
			m_playerPoke.direction = aim;
			m_attackMoveActive = false;
			m_pendingMoveAfterCommit = false;
			m_player->StopAttack();
		}
		if (m_playerPoke.aiming)
		{
			// Aim follows the cursor while movement stays available. Releasing Q
			// commits the direction and begins the normal windup animation.
			Vector3 aim = GetMouseWorldPos() - m_player->getPos();
			aim.y = 0.0f;
			if (aim.LengthSquared() > 0.001f)
			{
				aim.Normalize();
				m_playerPoke.direction = aim;
			}
			m_playerPoke.start = QSpawnPosition(m_player->getPos(), m_spacingSettings.playerQSpawnOffset, m_playerPoke.direction);
			if (CInputManager::GetInstance().IsKeyReleased(DIK_Q))
			{
				m_playerPoke.aiming = false;
				m_playerPoke.windingUp = true;
                m_playerPoke.activeRecovery = GetQRecoveryDuration();
				m_playerPoke.windupFresh = false;
				++m_playerPoke.castId;
				m_playerPoke.windupTimer = GetQWindupDuration();
				m_playerPoke.releaseTiming = std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f);
				m_playerPoke.windupDuration = (std::max)(0.01f, m_playerPoke.windupTimer);
				m_playerPoke.cooldownTimer = (std::max)(0.0f, m_spacingSettings.qCooldown);
				m_playerPoke.cooldownDuration = m_playerPoke.cooldownTimer;
				m_player->StopAttack();
				m_player->SetFacingDirection(m_playerPoke.direction);
			}
		}
		/** @details （詳細）左クリック待ちは対象のホバーより優先し、操作後の状態を同じフレームで反映する。 */
		if (m_mouseCursor)
			m_mouseCursor->SetCursorType(m_attackMoveArmed ? MouseCursor::CursorType::AttackMove :
				(hoveredTarget ? MouseCursor::CursorType::EnemyHover : MouseCursor::CursorType::Normal));
}

/** @brief （概要）地面への移動指示を適用し、準備中の攻撃を中止して確定済みの発射は維持する。 */
void BattleScene::ApplyGroundMoveCommand(const Vector3& click)
{
    m_moveIndicator->Show(click+Vector3(0,.5f,0),false);
    m_player->StopAttack();
    const Vector3 goal=ResolveMoveGoal(click);
    m_pendingMoveAfterCommit=m_player->IsAttackCommitted();
    m_pendingMoveGoal=goal;
    if(!m_pendingMoveAfterCommit)MovePlayerWithPath(goal);
}

/** @brief （概要）移動後にホイール・自動追従・シェイクを反映する。 */
void BattleScene::UpdateBattleCameraAfterMovement(bool uiCapturingInput, bool easyControls)
{
	// ホイールを操作 ズーム拡縮
	LONG wheel = uiCapturingInput ? 0 : CDirectInput::GetInstance().GetMouseWheel();
	if (wheel > 0)
	{
		// 前へ回した
		m_camera.SetZoomRate(-0.05f);
	}
	else if (wheel < 0)
	{
		// 後ろへ回した
		m_camera.SetZoomRate(0.05f);
	}
	/** @details （詳細）ホイールの増減後に対戦専用の下限へ戻す。画角や注視点を変更せず、拡大しすぎだけを防ぐ。 */
	ApplyCameraZoomLimit();
	if (easyControls && m_player)
	{
		/** @details （詳細）移動とホイールの更新後に位置を合わせ、1フレーム遅れやズーム反映の遅れを防ぐ。 */
		const Vector3 playerPos=m_player->getPos();
		const float zoom=m_camera.GetZoomRate();
		m_camera.SetPosition(Vector3(playerPos.x,400.0f*zoom,playerPos.z-250.0f*zoom));
		m_camera.SetLookat(Vector3(playerPos.x,0.0f,playerPos.z));
	}

	// カメラシェイク適用
	m_camera.ApplyShake(
		m_cameraShake.GetOffset(),
		m_cameraShake.GetRotationOffset()
	);

}
