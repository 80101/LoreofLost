#include    <memory>
#include	<string>
#include	<array>
#include	<cstdint>
#include	<filesystem>
#include	<string_view>
#include	<utility>
#include	<vector>
#include	<cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iterator>
#include	"WallScene.h"
#include	"../system/CShader.h"
#include	"../system/MeshManager.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"
#include	"../system/renderer.h"
#include	"../system/transform.h"
#include	"../system/C3DShape.h"
#include	"../system/commontypes.h"
#include	"../system/PlaneDrawer.h"
#include	"../system/imgui/imgui.h"
#include	"../system/DebugUI.h"
#include	"../system/CPlane.h"
#include	"../system/collision.h"
#include	"../gameobject/player.h"
#include	"../gameobject/field.h"
#include	"../gameobject/wall.h"
#include	"../system/Randomengine.h"
#include	"../system/SphereDrawer.h"
#include    "../system/CapsuleDrawer.h"
#include	"../system/Inputmanager.h"
#include    "../system/utility.h"
#include <algorithm>

// 無名名前空間
namespace {

	struct Load3DInfo {
		std::string meshid{};
		std::string filename;
		std::string texdirectoryname;
		Load3DInfo(std::string id, std::string p1, std::string p2) {
			meshid = id;
			filename = p1;
			texdirectoryname = p2;
		}
	};

	std::string getfilename(std::string_view filestring) {
		auto u8name = std::filesystem::path(filestring).filename().u8string();
		return { reinterpret_cast<const char*>(u8name.data()), u8name.size() };
	}

	std::array<Load3DInfo, 12> g_loadmodel =
	{
			Load3DInfo(
				"car000.x",
				"assets/model/car000.x",			// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"car001.x",
				"assets/model/car001.x",			// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"car002.x",
				"assets/model/car002.x",			// モデル名
				"assets/model/"),					// テクスチャのパス

			Load3DInfo(
				"Flecha1.fbx",
				"assets/model/simples-arrow/source/Flecha1.fbx",		// モデル名
				"assets/model/simples-arrow/textures/"),				// テクスチャのパス

			Load3DInfo(
				"Arrrow.obj",
				"assets/model/obj/Arrrow.obj",		// モデル名
				"assets/model/obj/"),				// テクスチャのパス

			Load3DInfo(
		"new_map_draw2.obj",
		"assets/model/map/source/new_map_draw2.obj",      // モデル名
		"assets/model/map/source/"),                // テクスチャのパス

			Load3DInfo(
		"new_map_floor5_collision.obj",
		"assets/model/map/source/new_map_floor5_collision.obj",      // モデル名
		"assets/model/map/source/"),                // テクスチャのパス

		Load3DInfo(
		"new_map_wall3_collision.obj",
		"assets/model/map/source/new_map_wall3_collision.obj",      // モデル名
		"assets/model/map/source/"),                // テクスチャのパス

		Load3DInfo(
		"tower.obj",
		"assets/model/tower/tower.obj",      // モデル名
		"assets/model/tower/"),                // テクスチャのパス

		Load3DInfo(
		"nexus.obj",
		"assets/model/nexus/nexus.obj",      // モデル名
		"assets/model/nexus/"),                // テクスチャのパス

		Load3DInfo(
		"enemy_ball.obj",
		"assets/model/enemy_ball/enemy_ball.obj",      // モデル名
		"assets/model/enemy_ball/"),                // テクスチャのパス

		Load3DInfo(
		"enemy_ball2.obj",
		"assets/model/enemy_ball2/enemy_ball2.obj",      // モデル名
		"assets/model/enemy_ball2/"),                // テクスチャのパス
	};

	// 壁データ
	struct WallData {
		Vector3 pos{ 0,0,0 };				// 位置	
		Vector3 rot{ 0,0,0 };				// 姿勢
		float height{ 0 };				// 高さ
		float width{ 0 };					// 幅	
		CPlane plane{};					// 平面方程式
		wall* pwallobj{ nullptr };		// WALL obj
		bool hitflag{ false };
	};

	// 衝突した壁データ
	struct WallCollision {
		WallData walldata;			// 壁データ	
		Vector3 penetration;		// 侵入ベクトル
		Vector3 sliding;			// 壁摺りベクトル
		Vector3 intersectionPoint;	// 交点（最近接点）
	};

	// 壁群と当たり判定を行う（壁と球のあたり判定を行う）
	std::vector<WallCollision> checkWallCollision(
		std::vector<WallData>& walldatas,		// 当たり判定の対象壁情報
		float radius,				// 球の半径
		Vector3 pos,				// 現在位置 	
		Vector3 velocity)			// 速度ベクトル
	{
		// 衝突している壁
		std::vector<WallCollision> hitwalls{};

		// 次の場所を求める
		Vector3 nextpos = pos + velocity;

		// 平面と球の距離を求める
		for (auto& wall : walldatas)
		{
			wall.hitflag = false;

			PLANEINFO pi = wall.plane.GetPlaneInfo();				// 壁の平面方程式を取得
			// 壁と中心座標の距離を求める（法線ベクトルを正規化しているので可能）
			float lng = pi.plane.a * nextpos.x + pi.plane.b * nextpos.y + pi.plane.c * nextpos.z + pi.plane.d;

			if (fabs(lng) < radius)
				// 半径以内なら衝突している可能性があるので　精密に判定する
			{
				// OOBと球の当たり判定を行う(奥行を持たせて考えるという事（今は Z=2.0 固定）)
				GM31::GE::Collision::BoundingBoxOBB obb;
				obb = GM31::GE::Collision::SetOBB(wall.rot, wall.pos, wall.width, wall.height, 2.0f);

				// 球の定義
				GM31::GE::Collision::BoundingSphere sphere(nextpos, radius);

				// 球とOBBの当たり判定
				bool sts = GM31::GE::Collision::CollisionSphereOBB(
					sphere,
					obb);

				// 衝突したので壁衝突したデータを作成
				if (sts) {
					wall.hitflag = true;

					WallCollision wallcollision;					// 衝突した壁の詳細情報

					wallcollision.walldata = wall;					// 壁データ
					wallcollision.penetration = Vector3(0, 0, 0);	// 侵入ベクトル
					wallcollision.sliding = Vector3(0, 0, 0);		// 壁擦りベクトル

					ClosestPtPointOBB(sphere.center, obb, wallcollision.intersectionPoint);		// 最近接点を求める
					// 最近接点→球中心
					Vector3 dir = sphere.center - wallcollision.intersectionPoint;

					// 距離
					float dist = dir.Length();

					if (dist > 0.0001f)
					{
						dir.Normalize();

						// めり込んだ量
						float penetrationDepth = radius - dist;

						wallcollision.penetration = dir * penetrationDepth;
					}
					else
					{
						wallcollision.penetration = Vector3(0, 0, 0);
					}
					hitwalls.push_back(wallcollision);				// ヒットした壁を追加
				}
			}
		}

		return hitwalls;
	}

	// ローカルBSをワールドBSにする
	GM31::GE::Collision::BoundingSphere transformBSphere(
		const GM31::GE::Collision::BoundingSphere& localSphere, const SRT& transform)
	{
		GM31::GE::Collision::BoundingSphere worldSphere;

		// 中心座標を変換
		worldSphere.center = Vector3::Transform(localSphere.center, transform.GetMatrix());

		// 半径をスケール（XYZのうち最も大きいスケール値を掛ける）
		float maxScale = std::max({ transform.scale.x, transform.scale.y, transform.scale.z });
		worldSphere.radius = localSphere.radius * maxScale;

		return worldSphere;
	}

	GM31::GE::Collision::BoundingCapsule transformBCapsule(
		const GM31::GE::Collision::BoundingCapsule& localCapsule,
		const SRT& transform)
	{
		GM31::GE::Collision::BoundingCapsule worldCapsule;

		worldCapsule.startpoint =
			Vector3::Transform(
				localCapsule.startpoint,
				transform.GetMatrix());

		worldCapsule.endpoint =
			Vector3::Transform(
				localCapsule.endpoint,
				transform.GetMatrix());

		float maxScale =
			std::max({
				transform.scale.x,
				transform.scale.y,
				transform.scale.z
				});

		worldCapsule.radius =
			localCapsule.radius * maxScale;

		return worldCapsule;
	}

	bool ReadJsonFloat(const std::string& json, const char* key, float& value)
	{
		const std::string quotedKey = std::string("\"") + key + "\"";
		const std::size_t keyPosition = json.find(quotedKey);
		if (keyPosition == std::string::npos)
		{
			return false;
		}

		const std::size_t colonPosition = json.find(':', keyPosition + quotedKey.size());
		if (colonPosition == std::string::npos)
		{
			return false;
		}

		char* end = nullptr;
		const char* numberStart = json.c_str() + colonPosition + 1;
		const float parsed = std::strtof(numberStart, &end);
		if (end == numberStart || !std::isfinite(parsed))
		{
			return false;
		}

		value = parsed;
		return true;
	}
}

void WallScene::UpdateArcherAnimation(float dt)
{
	if (!m_archerReady || !m_player)
	{
		return;
	}

	ArcherAnimationState desiredState = ArcherAnimationState::Idle;
	const aiAnimation* desiredAnimation = m_archerIdleAnimation;
	bool loop = true;
	float playbackSpeed = 1.0f;

	if (m_player->IsAttackWindup() && m_archerAttackAnimation)
	{
		desiredState = ArcherAnimationState::Attack;
		desiredAnimation = m_archerAttackAnimation;
		loop = false;
		playbackSpeed = m_player->GetAttackAnimationSpeed();
	}
	else if (m_player->IsAttackRecovery() && m_archerRecoilAnimation)
	{
		desiredState = ArcherAnimationState::Recoil;
		desiredAnimation = m_archerRecoilAnimation;
		loop = false;
		// 短い後隙モーションも攻撃モーションと同じ倍率で加速する。
		playbackSpeed = m_player->GetAttackAnimationSpeed();
		const double ticksPerSecond = m_archerRecoilAnimation->mTicksPerSecond > 0.0
			? m_archerRecoilAnimation->mTicksPerSecond
			: 25.0;
		const float clipDuration = static_cast<float>(
			m_archerRecoilAnimation->mDuration / ticksPerSecond);
		const float timeUntilNextAttack = m_player->GetAttackRecoveryTimeRemaining();
		if (clipDuration > 0.0f && timeUntilNextAttack > 0.0f)
		{
			// 長いクリップは次の攻撃可能時刻までに収まる速度を確保する。
			playbackSpeed = (std::max)(playbackSpeed, clipDuration / timeUntilNextAttack);
		}
	}
	else if (m_player->IsMoving() && m_archerRunAnimation)
	{
		desiredState = ArcherAnimationState::Run;
		desiredAnimation = m_archerRunAnimation;
	}
	m_archerMesh.SetArrowVisible(desiredState == ArcherAnimationState::Attack);

	const bool newAttack = desiredState == ArcherAnimationState::Attack &&
		m_archerAttackSequence != m_player->GetAttackSequence();
	if (desiredAnimation && (desiredState != m_archerAnimationState || newAttack))
	{
		m_archerAnimation.PlayAnimation(
			desiredAnimation,
			loop,
			playbackSpeed,
			desiredState == ArcherAnimationState::Run);
		m_archerAnimationState = desiredState;
		if (desiredState == ArcherAnimationState::Attack)
		{
			m_archerAttackSequence = m_player->GetAttackSequence();
		}
	}

	m_archerAnimation.Update(dt);

	if (m_archerAnimationState == ArcherAnimationState::Attack &&
		m_player->IsAttackWindup())
	{
		const float attackDuration = m_archerAnimation.GetDurationSeconds();
		const float attackEventTime = attackDuration * std::clamp(m_attackSpawnTiming, 0.0f, 1.0f);
		if (attackDuration <= 0.0f ||
			m_archerAnimation.GetCurrentTimeSeconds() >= attackEventTime)
		{
			const float remainingWindupSeconds = (std::max)(0.0f,
				attackDuration - m_archerAnimation.GetCurrentTimeSeconds()) /
				(std::max)(0.001f, m_archerAnimation.GetPlaybackSpeed());
			m_player->TriggerAttack(remainingWindupSeconds);
		}
	}

	if (m_archerAnimationState == ArcherAnimationState::Attack &&
		m_archerAnimation.IsFinished())
	{
		m_player->CompleteAttackWindup();
		if (m_archerRecoilAnimation)
		{
			UpdateArcherAnimation(0.0f);
		}
	}

	const SRT playerSrt = m_player->getSRT();
	m_archerSrt.rot = playerSrt.rot;
	m_archerSrt.pos = playerSrt.pos + Vector3(0.0f, m_archerGroundOffset, 0.0f);
}

WallScene::WallScene()
{
}

void WallScene::update(uint64_t deltatime)
{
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

	// 初回のアップデートでlookatに入れる
	if (m_FirstUpdate)
	{
		m_player->update(deltatime);
		Vector3 playerPos = m_player->getSRT().pos;
		m_camera.SetLookat(Vector3(playerPos.x, 0.0f, playerPos.z));
		m_FirstUpdate = false;
	}

	//----------------------------------
	//  入力処理
	//----------------------------------
	// マウスが敵と重なってるか判定
	m_hoverEnemy = PickEnemy();

	for (auto& e : m_enemies)
	{
		e->SetMouseHover(false);
	}

	if (m_hoverEnemy != nullptr)
	{
		m_hoverEnemy->SetMouseHover(true);
	}

	// マウスが建造物と重なってるか判定
	m_hoverStructure = PickStructure();

	for (auto& s : m_structures)
	{
		s->SetMouseHover(false);
	}

	if (m_hoverStructure != nullptr)
	{
		m_hoverStructure->SetMouseHover(true);
	}

	//----------------------------------
	// マウスカーソル
	//----------------------------------
	if (CInputManager::GetInstance().IsKeyPressed(DIK_A))
	{
		m_mouseCursor->SetCursorType(MouseCursor::CursorType::AttackMove);
	}
	else if (m_hoverEnemy != nullptr || m_hoverStructure != nullptr)
	{
		m_mouseCursor->SetCursorType(MouseCursor::CursorType::EnemyHover);
	}
	else
	{
		m_mouseCursor->SetCursorType(MouseCursor::CursorType::Normal);
	}

	//----------------------------------
	// 操作
	//----------------------------------

	// SPACEを押している間だけカメラが追従
	if (CInputManager::GetInstance().IsKeyPressed(DIK_SPACE))
	{
		Vector3 playerPos = m_player->getSRT().pos;

		// ズーム率からカメラ距離を計算
		float zoom = m_camera.GetZoomRate();

		// カメラ位置
		Vector3 cameraPos = playerPos;
		cameraPos.y = 400.0f * zoom;   // 高さは固定
		cameraPos.z -= 250.0f * zoom;

		m_camera.SetPosition(cameraPos);

		// 注視点
		m_camera.SetLookat(Vector3(playerPos.x, 0.0f, playerPos.z));
	}
	// SPACEを押していなく、マウス座標が画面端にあるならマウス方向にカメラ移動
	else
	{
		const int border = 40;      // 画面端20px
		const float speed = 10.0f;   // カメラ移動速度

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
		const float minX = -850.0f;
		const float maxX = 850.0f;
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
		const float minZ = -850.0f;
		const float maxZ = 850.0f;
		if (look.z < minZ)
		{
			look.z = minZ;
		}
		else if (look.z > maxZ)
		{
			look.z = maxZ;
		}

		// ズーム率からカメラ距離を計算
		float zoom = m_camera.GetZoomRate();

		pos.y = 400.0f * zoom;
		pos.z = look.z - 250.0f * zoom;

		m_camera.SetPosition(pos);
		m_camera.SetLookat(look);
	}

	// ミニマップ左クリック開始
	if (CInputManager::GetInstance().IsMousePressed(
		CInputManager::MOUSE_LEFT))
	{
		int mouseX =
			CDirectInput::GetInstance().GetMousePosX();

		int mouseY =
			CDirectInput::GetInstance().GetMousePosY();

		if (m_minimap.IsInside(
			static_cast<float>(mouseX),
			static_cast<float>(mouseY)))
		{

			m_isMiniMapCameraDragging = true;

		}
	}

	// ミニマップカメラ移動
	if (m_isMiniMapCameraDragging)
	{
		int mouseX =
			CDirectInput::GetInstance().GetMousePosX();

		int mouseY =
			CDirectInput::GetInstance().GetMousePosY();

		// マウス位置をワールド座標に変換
		Vector3 worldPos =
			m_minimap.MiniMapToWorld(
				Vector2(
					static_cast<float>(mouseX),
					static_cast<float>(mouseY)));

		Vector3 look = m_camera.GetLookat();

		// マウス位置へ少しずつ近づける
		const float speed = 0.3f;

		look.x += (worldPos.x - look.x) * speed;
		look.z += (worldPos.z - look.z) * speed;

		// カメラ範囲制限
		const float minX = -850.0f;
		const float maxX = 850.0f;
		const float minZ = -850.0f;
		const float maxZ = 850.0f;

		look.x = std::clamp(look.x, minX, maxX);
		look.z = std::clamp(look.z, minZ, maxZ);

		// 現在のズームを維持
		float zoom = m_camera.GetZoomRate();

		Vector3 pos = m_camera.GetPosition();

		pos.x = look.x;
		pos.y = 400.0f * zoom;
		pos.z = look.z - 250.0f * zoom;

		m_camera.SetPosition(pos);
		m_camera.SetLookat(look);
	}
	// マウス左クリックを離したか
	if (CInputManager::GetInstance().IsMouseReleased(
		CInputManager::MOUSE_LEFT))
	{
		m_isMiniMapCameraDragging = false;
	}


	//=======================================================================================
	// ヒットストップ中は更新止める
	//=======================================================================================
	if (!m_hitStop.IsActive())
	{
		// マウス右クリック操作　敵をクリックしてたらプレイヤー攻撃生成　してないなら移動
		if (CInputManager::GetInstance().IsMouseTriggered(CInputManager::MOUSE_RIGHT))
		{
			int mouseX =
				CDirectInput::GetInstance().GetMousePosX();

			int mouseY =
				CDirectInput::GetInstance().GetMousePosY();

			//========================================
			// ミニマップ右クリック
			//========================================
			if (m_minimap.IsInside(
				static_cast<float>(mouseX),
				static_cast<float>(mouseY)))
			{
				// ミニマップ座標 → ワールド座標
				Vector3 worldPos =
					m_minimap.MiniMapToWorld(
						Vector2(
							static_cast<float>(mouseX),
							static_cast<float>(mouseY)));

				// 移動先を補正
				Vector3 goal = ResolveMoveGoal(worldPos);

				// アタックムーブを解除
				m_player->ForcedStopAttackMove();

				// 現在の攻撃を解除
				m_player->StopAttack();

				// A*で移動
				MovePlayerWithPath(goal);
			}
			//========================================
			// 通常画面での右クリック
			//========================================
			else
			{

				DamageTarget* target = PickTarget();

				if (target)
				{
					if (auto* e = dynamic_cast<enemy*>(target))
					{
						e->StartSelected();
					}

					if (auto* s = dynamic_cast<Structure*>(target))
					{
						s->StartSelected();
					}

					OrderPlayerAttack(target);
				}
				else
				{
					Vector3 clickPos = GetMouseWorldPos();
					clickPos.y += 0.5f;
					m_moveIndicator->Show(clickPos, false); // クリック地点を描画開始

					m_player->ForcedStopAttackMove(); // アタックムーブを止める

					Vector3 goal = ResolveMoveGoal(GetMouseWorldPos());

					MovePlayerWithPath(goal);
				}
			}
		}

		// Aキー入力取得
		bool isA = CInputManager::GetInstance().IsKeyPressed(DIK_A);

		// Aキーを押した瞬間に射程表示
		if (CInputManager::GetInstance().IsKeyTriggered(DIK_A))
		{
			m_showAttackRange = true;
		}

		// Aキーを離したら
		if (!isA)
		{
			// 次のアタックムーブ可能
			m_attackMoveReady = true;

			// 射程表示を消す
			m_showAttackRange = false;
		}
		//// Aキーを離したら次のアタックムーブ可能
		//if (!CInputManager::GetInstance().IsKeyPressed(DIK_A))
		//{
		//	m_attackMoveReady = true;
		//}

		// アタックムーブ操作　Aキー+左クリック
		if (CInputManager::GetInstance().IsKeyPressed(DIK_A) &&
			CInputManager::GetInstance().IsMouseTriggered(CInputManager::MOUSE_LEFT) &&
			m_attackMoveReady)
		{
			DamageTarget* target = PickTarget();

			if (target)
			{
				if (auto* e = dynamic_cast<enemy*>(target))
				{
					e->StartSelected();
				}

				if (auto* s = dynamic_cast<Structure*>(target))
				{
					s->StartSelected();
				}

				OrderPlayerAttack(target);
			}
			else
			{
				Vector3 clickPos = GetMouseWorldPos();
				clickPos.y += 0.5f;
				m_moveIndicator->Show(clickPos, true); // クリック地点を描画開始

				Vector3 goal = ResolveMoveGoal(GetMouseWorldPos());

				// 右クリック攻撃中なら、その攻撃を解除
				m_player->StopAttack();

				m_player->StartAttackMove(goal);

				MovePlayerWithPath(goal);

				// アタックムーブ開始で射程表示OFF
				m_showAttackRange = false;
			}

			// Aを離すまで再度アタックムーブできない
			m_attackMoveReady = false;
		}

		// Sキー押したら移動を止める
		if (CInputManager::GetInstance().IsKeyPressed(DIK_S))
		{
			m_player->ForcedStopAttackMove();
			m_player->StopDestination(m_player->getPos());
		}

		//==================================================
		// サモナースペル
		//==================================================

		// D
		if (CInputManager::GetInstance().IsKeyTriggered(DIK_D))
		{
			if (!m_HUD.IsSpellOnCooldown(0))
			{
				// 発動したと仮定
				m_HUD.StartSpellCooldown(0, 10.0f);
			}
		}

		// F
		if (CInputManager::GetInstance().IsKeyTriggered(DIK_F))
		{
			if (!m_HUD.IsSpellOnCooldown(1))
			{
				// 発動したと仮定
				m_HUD.StartSpellCooldown(1, 10.0f);
			}
		}

		//----------------------------------
		//  プレイヤー更新
		//----------------------------------
		UpdatePlayerAttackMove();

		DamageTarget* target = m_player->GetAttackTarget();

		// 直接指定した対象の追跡経路だけを更新する。
		// アタックムーブでは保存したクリック地点を目的地として維持する。
		if (!m_player->IsAttackMoveMode() &&
			!m_player->IsAttackWindup() && !m_player->IsAttackRecovery() &&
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
		m_player->update(deltatime);

		// プレイヤーの現在位置
		SRT playerSRT = m_player->getSRT();

		// 高さ補正
		float groundY =
			m_floorCollision.GetGroundHeight(
				playerSRT.pos.x,
				playerSRT.pos.z);
		float targetY = groundY + m_player->GetWorldBoundingSphere().radius;
		// 20%ずつ近付く
		playerSRT.pos.y += (targetY - playerSRT.pos.y) * 0.2f;

		// 壁補正
		playerSRT.pos =
			m_wallCollision.ResolveWallCollision(
				playerSRT.pos,
				m_player->GetWorldBoundingSphere().radius);
		m_player->setPosition(playerSRT.pos);

		// ワールドBoundingSphere更新
		m_player->SetWorldBoundingSphere(
			transformBSphere(
				m_player->GetLocalBoundingSphere(),
				m_player->getSRT()));

		if (m_archerReady)
		{
			UpdateArcherAnimation(static_cast<float>(deltatime) / 1000000.0f);
		}

		// ミニマップにプレイヤー位置を渡す
		m_minimap.SetPlayerPosition(
			m_player->getPos()
		);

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

		// HUDにプレイヤーのHPを渡す
		m_HUD.SetHP(m_player->GetHP(), m_player->GetMaxHP());

		// プレイヤーの頭上に配置
		Vector3 hpBarPos = playerPos;
		hpBarPos.y += 60.0f;
		m_playerHPBar->SetPosition(hpBarPos);
		// カメラ
		m_playerHPBar->SetViewMatrix(m_camera.GetViewMatrix());

		// リスポーン
		if (m_player->IsDead())
		{
			if (!m_playerIsRespawn)
			{
				m_playerIsRespawn = true;
				m_playerRespawnTimer = m_playerRespawnTime;
			}
		}
		if (m_playerIsRespawn)
		{
			m_playerRespawnTimer -= deltatime / 1000000.0f;

			if (m_playerRespawnTimer <= 0.0f)
			{
				m_playerIsRespawn = false;

				m_player->Respawn(m_playerRespawnPos);
			}
		}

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

		// ミニマップにタワーとネクサスの位置を渡す
		std::vector<Vector3> towerPositions;
		for (auto& s : m_structures)
		{
			if (!s || s->IsDead()) { continue; }

			if (dynamic_cast<Tower*>(s.get()))
			{
				towerPositions.push_back(s->getPos());
			}
		}
		m_minimap.SetTowerPositions(towerPositions);

		for (auto& s : m_structures)
		{
			if (!s || s->IsDead()) { continue; }

			if (dynamic_cast<Nexus*>(s.get()))
			{
				m_minimap.SetNexusPosition(s->getPos());
				break;
			}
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

			if (e->NeedRepath())
			{
				MoveEnemyWithPath(e.get());
				e->ResetRepathTimer();
			}
		}

		for (auto& e : m_enemies)
		{
			e->update(deltatime);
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
				(targetY - enemySRT.pos.y) * 0.2f;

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

		// ミニマップに位置を渡す
		std::vector<Vector3> enemyPositions;
		std::vector<Vector3> bossPositions;

		for (auto& e : m_enemies)
		{
			if (!e || e->IsDead()) { continue; }

			if (dynamic_cast<BossEnemy*>(e.get()))
			{
				bossPositions.push_back(e->getPos());
			}
			else
			{
				enemyPositions.push_back(e->getPos());
			}
		}

		m_minimap.SetEnemyPositions(enemyPositions);
		m_minimap.SetBossPositions(bossPositions);

		//----------------------------------
		//  プレイヤー/敵　攻撃更新
		//----------------------------------
		// プレイヤーの攻撃更新
		for (auto& p : m_projectiles)
		{
			p->update(deltatime);
		}
		// プレイヤーが攻撃可能状態ならプレイヤーが攻撃生成
		if (m_player->IsAttackRequest())
		{
			CreateProjectile(m_player->GetAttackTarget());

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
			if (auto* ranged = dynamic_cast<RangedMinion*>(e.get()))
			{
				if (!ranged->IsAttackRequest())
				{
					continue;
				}

				CreateEnemyProjectile(
					ranged->getPos(),
					m_player->getPos(),
					ranged->GetProjectileSpeed(),
					false);

				ranged->ClearAttackRequest();
			}
			else if (auto* boss = dynamic_cast<BossEnemy*>(e.get()))
			{
				// ミニオン召喚
				if (boss->IsSpawnMinionRequest())
				{
					if (GetAliveRangedMinionCount() <= 2)
					{
						SpawnMinions(boss);
					}

					boss->ClearSpawnMinionRequest();
				}

				// 攻撃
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

	//----------------------------------
	//  当たり判定
	//----------------------------------
	// プレイヤー攻撃と敵の当たり判定
	for (auto& p : m_projectiles)
	{
		if (p->IsDead())
		{
			continue;
		}
		DamageTarget* target = p->GetTarget();

		if (target == nullptr)
		{
			continue;
		}

		if (target->IsDead())
		{
			p->Kill();
			continue;
		}

		bool hit = false;

		// 建造物ならCapsule
		if (auto* structure = dynamic_cast<Structure*>(target))
		{
			hit =
				GM31::GE::Collision::CollisionCapsule(
					structure->GetWorldBoundingCapsule(),
					p->GetBoundingCapsule());
		}
		// 敵ならSphere
		else
		{
			hit =
				GM31::GE::Collision::CollisionSphereCapsule(
					target->GetWorldBoundingSphere(),
					p->GetBoundingCapsule());
		}

		if (hit)
		{
			p->Kill();

			target->Damage(p->GetDamage());


			// ヒット音
			m_sound.Play(SOUND_LABEL_HIT);

			// ヒット時の白フラッシュ
			if (auto* enemy = dynamic_cast<BossEnemy*>(target))
			{
				enemy->StartHitFlash();
			}
			else if (auto* enemy = dynamic_cast<RangedMinion*>(target))
			{
				enemy->StartHitFlash();
			}


			auto damageNumber = std::make_unique<DamageNumber>();
			D2D1_COLOR_F damageColor = D2D1::ColorF(D2D1::ColorF::White);

			switch (p->GetImpactLevel())
			{

			case AttackImpactLevel::Small:

				damageColor = D2D1::ColorF(D2D1::ColorF::White);

				// ダメージ数字
				damageNumber->Start(
					p->GetDamage(),
					target->getSRT().pos + Vector3(0, 20, 0),
					p->GetDirection(),
					m_camera,
					20.0f,// サイズ
					damageColor
				);

				m_damageNumbers.push_back(std::move(damageNumber));

				// ヒットストップなし

				// カメラシェイクなし

					// パーティクル
				m_particleManager.Emit(
					target->getSRT().pos,
					p->GetDirection(),
					5); // 数

				// エネミーならヒットバック
				if (auto* enemy = dynamic_cast<::enemy*>(target))
				{
					enemy->StartHitReaction(p->GetDirection(), 0.5f);
				}
				else if (auto* structure = dynamic_cast<Structure*>(target))
				{
					structure->StartHitShake(
						p->GetDirection(),
						0.10f, // 時間
						0.10f, // 最大角度
						2.0f);// 回数
				}

				break;

			case AttackImpactLevel::Medium:

				damageColor = D2D1::ColorF(D2D1::ColorF::Yellow);

				// ダメージ数字
				damageNumber->Start(
					p->GetDamage(),
					target->getSRT().pos + Vector3(0, 20, 0),
					p->GetDirection(),
					m_camera,
					25.0f,// サイズ
					damageColor
				);

				m_damageNumbers.push_back(std::move(damageNumber));

				m_hitStop.Start(1); // ヒットストップ開始

				// カメラシェイク
				m_cameraShake.Start(
					0.6f,                               // 強さ
					0.12f,                              // 時間
					CameraShake::Direction::XZ,         // 方向
					20.0f,                              // 細かさ
					CameraShake::Falloff::EaseOut,       // 終わり方
					0.008f                              // 回転シェイク強度
				);

				// パーティクル
				m_particleManager.Emit(
					target->getSRT().pos,
					p->GetDirection(),
					10); // 数

				// エネミーならヒットバック
				if (auto* enemy = dynamic_cast<::enemy*>(target))
				{
					enemy->StartHitReaction(p->GetDirection(), 3.0f);
				}
				else if (auto* structure = dynamic_cast<Structure*>(target))
				{
					structure->StartHitShake(
						p->GetDirection(),
						0.14f, // 時間
						0.10f, // 最大角度
						2.0f);// 回数
				}

				break;

			case AttackImpactLevel::Large:

				damageColor = D2D1::ColorF(D2D1::ColorF::OrangeRed);

				// ダメージ数字
				damageNumber->Start(
					p->GetDamage(),
					target->getSRT().pos + Vector3(0, 20, 0),
					p->GetDirection(),
					m_camera,
					40.0f, // サイズ
					damageColor // 色
				);

				m_damageNumbers.push_back(std::move(damageNumber));

				m_hitStop.Start(1.5); // ヒットストップ開始

				// カメラシェイク
				m_cameraShake.Start(
					0.9f,                               // 強さ
					0.15f,                              // 時間
					CameraShake::Direction::XZ,         // 方向
					25.0f,                              // 細かさ
					CameraShake::Falloff::EaseOut,       // 終わり方
					0.015f                              // 回転シェイク強度
				);

				// パーティクル
				m_particleManager.Emit(
					target->getSRT().pos,
					p->GetDirection(),
					20); // 数

				// エネミーならヒットバック
				if (auto* enemy = dynamic_cast<::enemy*>(target))
				{
					enemy->StartHitReaction(p->GetDirection(), 5.0f);
				}
				else if (auto* structure = dynamic_cast<Structure*>(target))
				{
					structure->StartHitShake(
						p->GetDirection(),
						0.18f, // 時間
						0.10f, // 最大角度
						2.0f);// 回数
				}

				break;
			}

			// 着弾は攻撃対象・攻撃段階・移動指示を変更しない。
		}
	}


	// 敵弾とプレイヤーの当たり判定
	for (auto& p : m_enemyProjectiles)
	{
		if (p->IsDead())
		{
			continue;
		}

		if (GM31::GE::Collision::CollisionSphere(
			m_player->GetWorldBoundingSphere(),
			p->GetBoundingSphere()))
		{
			m_drawHitEnemyAttack = true;

			// 弾を消す
			p->Kill();

			// プレイヤーにダメージ
			m_player->Damage(10);

			// スタン弾ならスタン
			if (p->IsStun())
			{
				m_player->Stun(1.5f);
			}
		}
		else
		{
			m_drawHitEnemyAttack = false;
		}
	}



	//----------------------------------
	//  カメラ更新
	//----------------------------------
	// ホイールを操作 ズーム拡縮
	LONG wheel = CDirectInput::GetInstance().GetMouseWheel();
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

	// カメラシェイク適用
	m_camera.ApplyShake(
		m_cameraShake.GetOffset(),
		m_cameraShake.GetRotationOffset()
	);

	// ミニマップにカメラ位置を渡す
	m_minimap.SetCameraPosition(m_camera.GetLookat());

	// HUD 更新
	m_HUD.Update(deltatime);

	//----------------------------------
	//  削除
	//----------------------------------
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

	m_enemies.erase(
		std::remove_if(
			m_enemies.begin(),
			m_enemies.end(),
			[](const std::unique_ptr<enemy>& e)
			{
				// ボスは削除しない
				if (dynamic_cast<BossEnemy*>(e.get()))
				{
					return false;
				}

				return e->IsDead();
			}),
		m_enemies.end());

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

void WallScene::draw(uint64_t deltatime)
{
	m_camera.Draw();

	// 3軸カラー
	Color axiscol[3] = {
		Color(1, 0, 0, 1),
		Color(0, 1, 0, 1),
		Color(0, 1, 1, 1)
	};

	// 3本のworld軸を描画
	for (int cnt = 0; cnt < m_segments.size(); cnt++)
	{
		Matrix4x4 worldmtx = Matrix4x4::Identity;
		m_segments[cnt]->SetWidth(3);
		m_segments[cnt]->Draw(worldmtx, Color(0, 0, 0, 1));
	}

	// 3本のローカル軸を描画
	//for (int cnt = 0; cnt < m_segments.size(); cnt++)
	//{
	//	SRT srt = m_player->getSRT();
	//	Matrix4x4 localmtx{};
	//	srt.scale = Vector3(1, 1, 1);
	//	localmtx = srt.GetMatrix();
	//	m_segments[cnt]->SetWidth(3);
	//	m_segments[cnt]->Draw(localmtx, axiscol[cnt]);
	//}

	m_background->draw(deltatime);

	// マップ描画
	{
		SRT srt;

		srt.pos = Vector3(0, 0, 0);
		srt.rot = Vector3(0, 0, 0);
		srt.scale = Vector3(1, 1, 1);

		Matrix4x4 world = srt.GetMatrix();

		Renderer::SetWorldMatrix(&world);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>("new_map_draw2.obj")->Draw();
	}

	// 床用コリジョンマップ描画
	if (m_drawFloorCollision)
	{
		SRT srt;

		srt.pos = Vector3(0, 0, 0);
		srt.rot = Vector3(0, 0, 0);
		srt.scale = Vector3(1, 1, 1);

		Matrix4x4 world = srt.GetMatrix();

		Renderer::SetWorldMatrix(&world);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>("new_map_floor5_collision.obj")->Draw();
	}

	// 壁用コリジョンマップ描画
	if (m_drawWallCollision)
	{
		SRT srt;

		srt.pos = Vector3(0, 0, 0);
		srt.rot = Vector3(0, 0, 0);
		srt.scale = Vector3(1, 1, 1);

		Matrix4x4 world = srt.GetMatrix();

		Renderer::SetWorldMatrix(&world);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>("new_map_wall3_collision.obj")->Draw();
	}

	// 建造物描画
	for (auto& s : m_structures)
	{
		// 破壊された建造物は描画しない
		if (s->IsDead())
		{
			continue;
		}

		Matrix4x4 world = s->getSRT().GetMatrix();

		Renderer::SetWorldMatrix(&world);

		// =====================================
		// アウトライン
		// =====================================

		if (s->IsSelected()) // クリックされた時
		{
			Renderer::SetOutline(
				s->GetCurrentSelectedOutlineWidth(),
				1.0f, 0.0f, 0.0f, 1.0f,
				0.000005f
			);

			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);

			ShaderManager::Get<CShader>("OutlineShader")->SetGPU();

			MeshManager::getRenderer<CStaticMeshRenderer>(s->GetModelName())->Draw();
		}
		else if (s->IsMouseHover()) // マウスカーソルが重なった時
		{
			
					Renderer::SetOutline(
				s->GetCurrentSelectedOutlineWidth(),
				1.0f, 0.0f, 0.0f, 1.0f,
				0.000005f
			);

			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);

			ShaderManager::Get<CShader>("OutlineShader")->SetGPU();

			MeshManager::getRenderer<CStaticMeshRenderer>(s->GetModelName())->Draw();
		}

		// =====================================
		// 通常モデル
		// =====================================

		Renderer::SetDepthEnable(true);

		Renderer::SetCullMode(D3D11_CULL_BACK);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>(s->GetModelName())->Draw();
	}
	// 建造物当たり判定描画
	if (m_drawStructureBS)
	{
		for (auto& s : m_structures)
		{
			if (s->IsDead())
			{
				continue;
			}

			auto bc = s->GetWorldBoundingCapsule();

			Color color(1, 1, 1, 0.5f);

			if (s.get() == m_hoverStructure)
			{
				color = Color(1, 0, 0, 1);   // 赤
			}

			CapsuleDrawerDraw(
				bc.startpoint,
				bc.endpoint,
				bc.radius,
				color);
		}
	}

	// 移動クリック表示
	m_moveIndicator->draw(deltatime);

	// プレイヤーモデルを描画
	{
		// プレイヤモデルの姿勢情報を取得
		SRT srt = m_player->getSRT();
		Matrix4x4 worldmtx{};
		worldmtx = srt.GetMatrix();
		Renderer::SetWorldMatrix(&worldmtx);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();					// シェーダをセット
		if (!m_archerReady)
		{
			MeshManager::getRenderer<CStaticMeshRenderer>("car000.x")->Draw();	// メッシュを描画
		}
	}
    if (m_archerReady)
    {
        Matrix4x4 world = m_archerSrt.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
        m_archerAnimation.Draw();
    }
    // プレイヤーBS描画
	if(m_drawPlayerBS)
	{
		auto bs = m_player->GetWorldBoundingSphere();

		Color color(1, 1, 1, 0.5f);

		if (m_drawHitEnemyAttack)
		{
			color = Color(1, 0, 0, 0.5f);
		}

		SphereDrawerDraw(
			bs.radius,
			color,
			bs.center.x,
			bs.center.y,
			bs.center.z);
	}

	// 敵モデル描画
	for (auto& e : m_enemies)
	{
		if (e->IsDead())
		{
			continue;
		}

		Matrix4x4 world = e->getSRT().GetMatrix();

		Renderer::SetWorldMatrix(&world);

		// =====================================
		// アウトライン
		// =====================================

		if (e->IsHitFlashActive()) // 攻撃が当たった時
		{
			Renderer::SetOutline(e->GetHitFlashOutlineWidth(), 1.0f, 1.0f, 1.0f, 1.0f);

			// アウトラインは深度テストしない
			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);

			ShaderManager::Get<CShader>(
				"OutlineShader")->SetGPU();

			MeshManager::getRenderer<CStaticMeshRenderer>(
				e->GetModelName())->Draw();
		}
		else if (e->IsSelected()) //クリックされた時
		{
			Renderer::SetOutline(e->GetCurrentSelectedOutlineWidth(), 1.0f, 0.0f, 0.0f);

			// アウトラインは深度テストしない
			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);

			ShaderManager::Get<CShader>("OutlineShader")->SetGPU();

			MeshManager::getRenderer<CStaticMeshRenderer>(
				e->GetModelName())->Draw();
		}
		else if (e->IsMouseHover()) // マウスカーソルが重なった時
		{
			Renderer::SetOutline(e->GetMouseHoverOutlineWidth(), 1.0f, 0.0f, 0.0f, 1.0f);

			// アウトラインは深度テストしない
			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);

			ShaderManager::Get<CShader>(
				"OutlineShader")->SetGPU();

			MeshManager::getRenderer<CStaticMeshRenderer>(
				e->GetModelName())->Draw();
		}
		else
		{
			Renderer::SetOutline(e->GetMouseHoverOutlineWidth(), 0.0f, 0.0f, 0.0f, 1.0f);

			// アウトラインは深度テストしない
			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);

			ShaderManager::Get<CShader>(
				"OutlineShader")->SetGPU();

			MeshManager::getRenderer<CStaticMeshRenderer>(
				e->GetModelName())->Draw();
		}

		// =====================================
		// 通常モデル
		// =====================================
		Renderer::SetDepthEnable(true);

		Renderer::SetCullMode(D3D11_CULL_BACK);

		ShaderManager::Get<CShader>(
			"Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>(
			e->GetModelName())->Draw();
	}
	// 敵当たり判定描画
	if (m_drawEnemyBS)
	{
		for (auto& e : m_enemies)
		{
			if (e->IsDead())
			{
				continue;
			}

			auto bs = e->GetWorldBoundingSphere();

			Color color(1, 1, 1, 0.5f);

			if (e.get() == m_hoverEnemy)
			{
				color = Color(1, 0, 0, 1);   // 赤
			}

			SphereDrawerDraw(
				bs.radius,
				color,
				bs.center.x,
				bs.center.y,
				bs.center.z);
		}
	}

	// プレイヤー攻撃モデル描画
	for (auto& p : m_projectiles)
	{
		Matrix4x4 world = p->getSRT().GetMatrix();

		Renderer::SetWorldMatrix(&world);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>("Arrrow.obj")->Draw();
	}
	// プレイヤー攻撃モデル当たり判定描画
	if (m_drawPlayerAttackBC)
	{
		for (auto& p : m_projectiles)
		{
			auto bc = p->GetBoundingCapsule();

			CapsuleDrawerDraw(
				bc.startpoint,
				bc.endpoint,
				bc.radius,
				Color(1, 0, 0, 0.5f));
		}
	}


	// 敵攻撃モデル描画
	for (auto& p : m_enemyProjectiles)
	{
		Matrix4x4 world = p->getSRT().GetMatrix();

		Renderer::SetWorldMatrix(&world);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>(p->GetModelName())->Draw();
	}
	// 敵攻撃モデルBS描画
	for (auto& p : m_enemyProjectiles)
	{
		auto bs = p->GetBoundingSphere();

		SphereDrawerDraw(
			bs.radius,
			Color(1, 1, 0, 0.8f),
			bs.center.x,
			bs.center.y,
			bs.center.z);
	}



	// プレイヤーの射程範囲描画
	if (m_showAttackRange)
	{
		// ラインで描画
	/*	const int SEGMENTS = 64;

		Vector3 center = m_player->getSRT().pos;
		float r = m_player->GetAttackRange();

		for (int i = 0; i < SEGMENTS; i++)
		{

			float a0 = PI * 2.0f * i / SEGMENTS;
			float a1 = PI * 2.0f * (i + 1) / SEGMENTS;

			Vector3 p0(
				center.x + cosf(a0) * r,
				center.y,
				center.z + sinf(a0) * r);

			Vector3 p1(
				center.x + cosf(a1) * r,
				center.y,
				center.z + sinf(a1) * r);

			Segment seg(p0, p1);
			seg.Draw(Matrix4x4::Identity, Color(0.4f, 0.9f, 1, 0.8));
		}*/

		m_rangeIndicator->draw(deltatime);
	}

	// 遠距離ミニオン射程範囲描画
	if (m_drawRangedMinionRange)
	{
		const int SEGMENTS = 64;

		for (auto& minion : m_enemies)
		{
			if (!minion || minion->IsDead())
			{
				continue;
			}

			auto* ranged = dynamic_cast<RangedMinion*>(minion.get());
			auto* boss = dynamic_cast<BossEnemy*>(minion.get());

			if (ranged)
			{
				Vector3 center = ranged->getSRT().pos;
				float r = ranged->GetAttackRange();

				for (int i = 0; i < SEGMENTS; i++)
				{
					float a0 = PI * 2.0f * i / SEGMENTS;
					float a1 = PI * 2.0f * (i + 1) / SEGMENTS;

					Vector3 p0(
						center.x + cosf(a0) * r,
						center.y,
						center.z + sinf(a0) * r);

					Vector3 p1(
						center.x + cosf(a1) * r,
						center.y,
						center.z + sinf(a1) * r);

					Segment seg(p0, p1);
					seg.Draw(Matrix4x4::Identity, Color(1.0f, 0.0f, 0.0f, 0.8f));
				}
			}
			else if (boss)
			{
				Vector3 center = boss->getSRT().pos;
				float r = boss->GetAttackRange();

				for (int i = 0; i < SEGMENTS; i++)
				{
					float a0 = PI * 2.0f * i / SEGMENTS;
					float a1 = PI * 2.0f * (i + 1) / SEGMENTS;

					Vector3 p0(
						center.x + cosf(a0) * r,
						center.y,
						center.z + sinf(a0) * r);

					Vector3 p1(
						center.x + cosf(a1) * r,
						center.y,
						center.z + sinf(a1) * r);

					Segment seg(p0, p1);
					seg.Draw(Matrix4x4::Identity, Color(1.0f, 0.0f, 0.0f, 0.8f));
				}
			}
		}
	}

	// 敵の視界
	if (m_drawEnemyView)
	{
		const int SEGMENTS = 64;

		for (auto& e : m_enemies)
		{
			if (!e || e->IsDead())
			{
				continue;
			}


			Vector3 center = e->getSRT().pos;
			float r = e->GetViewRange();

			for (int i = 0; i < SEGMENTS; i++)
			{
				float a0 = PI * 2.0f * i / SEGMENTS;
				float a1 = PI * 2.0f * (i + 1) / SEGMENTS;

				Vector3 p0(
					center.x + cosf(a0) * r,
					center.y,
					center.z + sinf(a0) * r);

				Vector3 p1(
					center.x + cosf(a1) * r,
					center.y,
					center.z + sinf(a1) * r);

				Segment seg(p0, p1);
				seg.Draw(Matrix4x4::Identity, Color(0.0f, 0.0f, 1.0f, 0.8f));
			}

		}
	}

	// マウスと地面の描画
	if (m_drawMouseHit)
	{
		Vector3 hitPos = GetMouseWorldPos();

		SphereDrawerDraw(
			2.0f,
			Color(0, 1, 0, 1),
			hitPos.x,
			hitPos.y,
			hitPos.z);
	}

	// 地形グリッド描画
	if (m_drawNavigationGrid)
	{
		// グリッド描画
		m_navigationGrid.Draw(m_player->getPos(), 400.0f);
	}

	// プレイヤーA*経路探索描画
	if (m_drawPlayerNavigationGrid)
	{
		// オープンリスト描画
		m_navigationGrid.DrawOpenList(m_playerAstar.GetOpenList());
		// クローズリスト描画
		m_navigationGrid.DrawClosedList(m_playerAstar.GetClosedList());
		// 元の経路描画
		m_navigationGrid.DrawPath(m_playerAstar.GetPath());
		// SmoothPath後
		m_navigationGrid.DrawPath(m_smoothPath, 1);
	}

	// エネミーA*経路探索描画
	if (m_drawEnemyNavigationGrid)
	{
		for (auto& e : m_enemies)
		{
			// 移動の線だけ描画
			m_navigationGrid.DrawPath(e->GetPath(), 0);
		}
	}

	m_player->draw(deltatime);

	// 敵HPバー描画
	for (auto& e : m_enemies)
	{
		if (!e || e->IsDead())
		{
			continue;
		}

		HPBar* hpBar = e->GetHPBar();

		hpBar->SetViewMatrix(m_camera.GetViewMatrix());

		hpBar->draw(deltatime);
	}

	// 建造物HPバー描画
	for (auto& s : m_structures)
	{
		if (!s || s->IsDead())
		{
			continue;
		}

		HPBar* hpBar = s->GetHPBar();

		hpBar->SetViewMatrix(m_camera.GetViewMatrix());

		hpBar->draw(deltatime);
	}

	// プレイヤーHPバー描画
	m_playerHPBar->draw(deltatime);



	// ============================================================
	// 2D描画
	// ============================================================

	// 通常のパーティクル描画
	m_particleManager.Draw(
		m_camera
	);

	// ============================================================
	// パーティクル専用RenderTarget
	// ============================================================

	// パーティクルRenderTarget
	m_particleRenderTarget.Clear();

	m_particleRenderTarget.Begin();

	m_particleManager.Draw(m_camera);

	m_particleRenderTarget.End();


	// 横Blur
	m_blurHorizontalRenderTarget.Clear();

	m_blurHorizontalRenderTarget.Begin();

	m_postProcess.Draw(
		m_particleRenderTarget.GetShaderResourceView(),
		0
	);

	m_blurHorizontalRenderTarget.End();


	// 縦Blur
	m_blurVerticalRenderTarget.Clear();

	m_blurVerticalRenderTarget.Begin();

	m_postProcess.Draw(
		m_blurHorizontalRenderTarget.GetShaderResourceView(),
		1
	);

	m_blurVerticalRenderTarget.End();

	// ============================================================

	// ミニマップ
	m_minimap.Draw();

	// HUD
	m_HUD.Draw();

	// ダメージ数字
	for (auto& damageNumber : m_damageNumbers)
	{
		damageNumber->Draw();
	}

	// ============================================================
	// BackBuffer → Scene RenderTarget
	// ============================================================

	ID3D11Texture2D* backBuffer = Renderer::GetBackBufferTexture();

	if (backBuffer)
	{
		Renderer::GetDeviceContext()->CopyResource(
			m_sceneRenderTarget.GetTexture(),
			backBuffer
		);

		backBuffer->Release();
	}

	// ============================================================
	// Bloom Composite
	// ============================================================

	m_postProcess.DrawComposite(
		m_sceneRenderTarget.GetShaderResourceView(),
		m_blurVerticalRenderTarget.GetShaderResourceView(),
		1.0f
	);

}

void WallScene::init()
{
	LoadPlayerModelSettings();

	// サウンド初期化
	m_sound.Init();

	// カメラ(3D)の初期化
	m_camera.Init();
	m_camera.SetPosition(Vector3(0, 400, -250));
	m_camera.SetLookat(Vector3(0, 0, 50));
	m_camera.SetUP(Vector3(0, 1, 0));

	// ローカル軸表示用線分の初期化
	m_segments[0] = std::make_unique<Segment>(Vector3(0, 0, 0), Vector3(100, 0, 0));
	m_segments[1] = std::make_unique<Segment>(Vector3(0, 0, 0), Vector3(0, 100, 0));
	m_segments[2] = std::make_unique<Segment>(Vector3(0, 0, 0), Vector3(0, 0, 100));

	// シェーダを生成
	if (!ShaderManager::Get<CShader>("Shader3D"))
	{
		std::unique_ptr<CShader> shader{};
		shader = std::make_unique<CShader>();
		shader->Create(
			"shader/vertexLightingVS.hlsl",			// 頂点シェーダー
			"shader/vertexLightingPS.hlsl"			// ピクセルシェーダー
		);
		ShaderManager::Register<CShader>("Shader3D", std::move(shader));
	}
	// 白アウトライン用
    if (!ShaderManager::Get<CShader>("Shader3DSkin"))
    {
        std::unique_ptr<CShader> skinShader = std::make_unique<CShader>();
        skinShader->Create(
            "shader/vertexLightingOneSkinVS.hlsl",
            "shader/vertexLightingPS.hlsl");
        ShaderManager::Register<CShader>("Shader3DSkin", std::move(skinShader));
    }

    if (!ShaderManager::Get<CShader>("OutlineShader"))
	{
		std::unique_ptr<CShader> shader =
			std::make_unique<CShader>();

		shader->Create(
			"shader/outlineVS.hlsl",
			"shader/outlinePS.hlsl"
		);

		ShaderManager::Register<CShader>(
			"OutlineShader",
			std::move(shader)
		);
	}

	// メッシュを生成
	for (int cnt = 0; cnt < g_loadmodel.size(); cnt++) {
		g_loadmodel[cnt].meshid = getfilename(g_loadmodel[cnt].filename);
		const std::string& meshid = g_loadmodel[cnt].meshid;
		// 既にロード済みなら何もしない
		if (MeshManager::ContainsMesh(meshid) &&
			MeshManager::ContainsRenderer(meshid))
		{
			continue;
		}

		std::unique_ptr<CStaticMesh> mesh{};
		mesh = std::make_unique<CStaticMesh>();
		mesh->Load(g_loadmodel[cnt].filename, g_loadmodel[cnt].texdirectoryname);

		// メッシュレンダラを生成
		std::unique_ptr<CStaticMeshRenderer> meshrenderer{};
		meshrenderer = std::make_unique<CStaticMeshRenderer>();
		meshrenderer->Init(*mesh.get());

		MeshManager::RegisterMesh<CStaticMesh>(g_loadmodel[cnt].meshid, std::move(mesh));
		MeshManager::RegisterMeshRenderer<CStaticMeshRenderer>(g_loadmodel[cnt].meshid, std::move(meshrenderer));
	}

    // Load the player model and its state-specific animation clips.
    m_archerMesh.Load(
        "assets/model/Archer/Erika Archer With Bow Arrow.fbx",
        "assets/model/Archer/");
    const auto loadArcherClip = [this](const char* path, const char* key) -> const aiAnimation*
    {
        const aiScene* scene = m_archerAnimationData.LoadAnimation(path, key);
        return scene != nullptr && scene->mNumAnimations > 0
            ? m_archerAnimationData.GetAnimation(key, 0)
            : nullptr;
    };
    m_archerIdleAnimation = loadArcherClip(
        "assets/motion/Archer/Unarmed Idle 01.fbx", "ArcherIdle");
    m_archerRunAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Sprint Forward.fbx", "ArcherRun");
    m_archerAttackAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Draw Arrow.fbx", "ArcherAttack");
    m_archerRecoilAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Aim Recoil.fbx", "ArcherRecoil");

    if (m_archerIdleAnimation && m_archerAttackAnimation)
    {
        m_archerMesh.SetCurrentAnimation(m_archerAttackAnimation);
        m_archerAnimation.SetAnimationMesh(&m_archerMesh);
        m_archerAnimation.Init();
        m_archerAnimation.PlayAnimation(m_archerAttackAnimation, false, 1.0f);

        const aiAnimation* idleAnimation = m_archerIdleAnimation;
        if (m_archerAttackAnimation != nullptr)
        {
            Matrix4x4 rightHandMatrix;
            Matrix4x4 rightIndexTipMatrix;
            Vector3 arrowMin;
            Vector3 arrowMax;
            if (m_archerMesh.GetBoneGlobalMatrix("mixamorig:RightHandIndex1", rightHandMatrix) &&
                m_archerMesh.GetBoneGlobalMatrix("mixamorig:RightHandIndex2", rightIndexTipMatrix) &&
                m_archerMesh.GetBoneLocalBounds("mixamorig:arrow", arrowMin, arrowMax))
            {
                const Vector3 nockPosition(
                    rightHandMatrix._41,
                    rightHandMatrix._42,
                    rightHandMatrix._43);
                const Vector3 fingerTipPosition(
                    rightIndexTipMatrix._41,
                    rightIndexTipMatrix._42,
                    rightIndexTipMatrix._43);
                Vector3 arrowDirection = fingerTipPosition - nockPosition;
                if (arrowDirection.LengthSquared() > 1.0e-8f)
                {
                    arrowDirection.Normalize();

                    // Use the finger's local frame for roll while aligning
                    // the arrow shaft with the animated index finger.
                    Vector3 handUp(
                        rightHandMatrix._11,
                        rightHandMatrix._12,
                        rightHandMatrix._13);
                    if (handUp.Cross(arrowDirection).LengthSquared() <= 1.0e-8f)
                    {
                        handUp = Vector3(0.0f, 1.0f, 0.0f);
                        if (handUp.Cross(arrowDirection).LengthSquared() <= 1.0e-8f)
                        {
                            handUp = Vector3(1.0f, 0.0f, 0.0f);
                        }
                    }

                    Matrix4x4 arrowWorld = Matrix4x4::CreateWorld(
                        Vector3::Zero,
                        arrowDirection,
                        handUp);
                    const Vector3 nockOffset = Vector3::Transform(
                        Vector3(0.0f, 0.0f, arrowMax.z),
                        arrowWorld);
                    arrowWorld._41 = nockPosition.x - nockOffset.x;
                    arrowWorld._42 = nockPosition.y - nockOffset.y;
                    arrowWorld._43 = nockPosition.z - nockOffset.z;

                    m_archerMesh.AttachBone(
                        "mixamorig:arrow",
                        "mixamorig:RightHandIndex1",
                        arrowWorld * rightHandMatrix.Invert());
                    m_archerAnimation.Update(0.0f);
                }
            }
        }

        m_archerAnimation.PlayAnimation(idleAnimation, true, 1.0f);
        m_archerMesh.SetArrowVisible(false);
        m_archerAnimationState = ArcherAnimationState::Idle;
        m_archerReady = true;
    }

    m_background = std::make_unique<field>(this);
	m_background->init();

	// プレイヤー生成
	m_player = std::make_unique<player>(this);
	m_player->init();

	// プレイヤー射程生成
	m_rangeIndicator = std::make_unique<Rangeindicator>(this);
	m_rangeIndicator->init();

	// クリック位置生成
	m_moveIndicator = std::make_unique<MoveIndicator>(this);
	m_moveIndicator->init();

	// プレイヤーHPバー生成
	m_playerHPBar = std::make_unique<HPBar>(this);
	m_playerHPBar->SetSize(90.0f, 20.0f);
	m_playerHPBar->SetOffset(3.3f, -0.25f);
	m_playerHPBar->SetTexture(
		"assets/texture/HPBar_Back.png",
		"assets/texture/HPBar_HP.png"
	);
	m_playerHPBar->init();

	// 遠距離ミニオン用ローカルBS
	{
		CStaticMesh* mesh = MeshManager::getMesh<CStaticMesh>("car002.x");
		const std::vector<VERTEX_3D>& vertices = mesh->GetVertices();

		std::vector<Vector3> vs;

		for (auto& v : vertices)
		{
			vs.push_back(v.Position);
		}

		SRT srt;
		m_rangedMinionLocalBS = GM31::GE::Collision::calcBSphere(vs, srt);
	}
	// ボスエネミー用ローカルBS
	GM31::GE::Collision::BoundingSphere BossLocalBS;
	{
		CStaticMesh* mesh = MeshManager::getMesh<CStaticMesh>("car000.x");
		const std::vector<VERTEX_3D>& vertices = mesh->GetVertices();

		std::vector<Vector3> vs;

		for (auto& v : vertices)
		{
			vs.push_back(v.Position);
		}

		SRT srt;
		BossLocalBS = GM31::GE::Collision::calcBSphere(vs, srt);
	}

	// 遠距離ミニオン1体生成
	{
		Vector3 towerPos = Vector3(237.0f, 6.0f, -247.0f);

		std::vector<Vector3> offsets =
		{
			Vector3(-80.0f, 0.0f, -80.0f),
			Vector3(-120.0f, 0.0f, -60.0f),
			Vector3(-60.0f, 0.0f, -130.0f),
			Vector3(-150.0f, 0.0f, -110.0f),
			Vector3(-100.0f, 0.0f, -160.0f)
		};

		for (int i = 0; i < 5; i++)
		{
			auto e = std::make_unique<RangedMinion>(this);

			e->init();

			e->SetLocalBoundingSphere(m_rangedMinionLocalBS);

			Vector3 spawnPos =
				towerPos + offsets[i];

			// 地面の高さ
			float groundY =
				m_floorCollision.GetGroundHeight(
					spawnPos.x,
					spawnPos.z);

			spawnPos.y =
				groundY +
				m_rangedMinionLocalBS.radius;

			// 壁から押し出す
			spawnPos =
				m_wallCollision.ResolveWallCollision(
					spawnPos,
					m_rangedMinionLocalBS.radius);

			SRT srt;
			srt.pos = spawnPos;
			srt.rot = Vector3(0, 0, 0);
			srt.scale = Vector3(1, 1, 1);

			e->setSRT(srt);

			e->GetHPBar()->SetPosition(
				Vector3(
					spawnPos.x,
					spawnPos.y + 30.0f,
					spawnPos.z));

			e->SetPlayer(m_player.get());

			e->SetHomePosition(e->getPos());

			m_enemies.push_back(std::move(e));
		}
	}
	// ボスエネミー1体生成
	{
		auto e = std::make_unique<BossEnemy>(this);

		e->init();

		e->SetLocalBoundingSphere(BossLocalBS);

		Vector3 nexusPos =
			Vector3(608.0f, 43.0f, 430.0f);

		Vector3 spawnPos =
			nexusPos + Vector3(-150.0f, 0.0f, -150.0f);

		// 地面の高さ
		float groundY =
			m_floorCollision.GetGroundHeight(
				spawnPos.x,
				spawnPos.z);

		spawnPos.y =
			groundY + BossLocalBS.radius;

		// 壁から押し出す
		spawnPos =
			m_wallCollision.ResolveWallCollision(
				spawnPos,
				BossLocalBS.radius);

		SRT srt;
		srt.pos = spawnPos;
		srt.rot = Vector3(0, 0, 0);
		srt.scale = Vector3(2, 2, 2);

		e->setSRT(srt);

		e->GetHPBar()->SetPosition(
			Vector3(
				spawnPos.x,
				spawnPos.y + 30.0f,
				spawnPos.z));

		e->SetPlayer(m_player.get());

		e->SetSpawnPosition(spawnPos);
		e->SetHomePosition(spawnPos);

		m_enemies.push_back(std::move(e));
	}

	// PLAYER BS作成
	{
		CStaticMesh* mesh = MeshManager::getMesh<CStaticMesh>("car000.x");
		const std::vector<VERTEX_3D>& vertices = mesh->GetVertices();

		std::vector<Vector3> vs;
		for (auto& v : vertices) {
			vs.push_back(v.Position);
		}

		SRT srt{};
		m_player->SetLocalBoundingSphere(GM31::GE::Collision::calcBSphere(vs, srt));
	}
    if (m_archerReady)
    {
        const auto& vertices = m_archerMesh.GetVertices();
        float minX = 0.0f;
        float maxX = 0.0f;
        float minY = 0.0f;
        float maxY = 0.0f;
        if (!vertices.empty())
        {
            minX = vertices.front().Position.x;
            maxX = minX;
            minY = vertices.front().Position.y;
            maxY = minY;
            for (const auto& vertex : vertices)
            {
                minX = (std::min)(minX, vertex.Position.x);
                maxX = (std::max)(maxX, vertex.Position.x);
                minY = (std::min)(minY, vertex.Position.y);
                maxY = (std::max)(maxY, vertex.Position.y);
            }
        }

        const float playerRadius = m_player->GetLocalBoundingSphere().radius;
        const float modelHeight = maxY - minY;
        const float desiredHeight = playerRadius * 2.0f;
        const float uniformScale = modelHeight > 0.001f && desiredHeight > 0.0f
            ? desiredHeight / modelHeight
            : 1.0f;
        m_archerModelBaseScale = uniformScale;
        m_archerModelMinY = minY;
        ApplyArcherModelScale();
        m_archerSrt.rot = m_player->getSRT().rot;
        m_archerSrt.pos = m_player->getPos() + Vector3(0.0f, m_archerGroundOffset, 0.0f);

    }

    // PLAYER WBS作成
	m_player->SetWorldBoundingSphere(
		transformBSphere(
			m_player->GetLocalBoundingSphere(),
			m_player->getSRT()));

	// プレイヤのパラメータを設定
	//DebugUI::RedistDebugFunction([this]() {
	//	DebugPlayerSRT();
	//	});

	//// 建造物パラメータ
	//DebugUI::RedistDebugFunction([this]()
	//	{
	//		DebugStructures();
	//	});

	// 描画ON/OFF切り替えパラメータ
	DebugUI::RedistDebugFunction([this]()
		{
			DebugDrawOption();
		});
	DebugUI::RedistDebugFunction([this]()
		{
			DebugPlayerModelSettings();
		});

	//// パーティクル用レンダーターゲット描画
	//DebugUI::RedistDebugFunction([this]()
	//	{
	//		DebugParticleRenderTarget();
	//	});

	//// パーティクルにブルームを掛けたレンダーターゲットを描画
	//DebugUI::RedistDebugFunction([this]()
	//	{
	//		DebugBloomRenderTarget();
	//	});

	DebugUI::RedistDebugFunction([this]()
		{
			m_HUD.DebugDrawOption();
		});


	//タワーローカルBS
	GM31::GE::Collision::BoundingSphere towerLocalBS;
	{
		CStaticMesh* mesh =
			MeshManager::getMesh<CStaticMesh>("tower.obj");

		const std::vector<VERTEX_3D>& vertices =
			mesh->GetVertices();

		std::vector<Vector3> vs;

		for (auto& v : vertices)
		{
			vs.push_back(v.Position);
		}

		SRT srt;
		towerLocalBS =
			GM31::GE::Collision::calcBSphere(vs, srt);


		//towerLocalBS.radius *= 0.8f;
	}
	// タワーローカルCapsule
	GM31::GE::Collision::BoundingCapsule towerLocalCapsule =
		GM31::GE::Collision::SetBoundingCapsule(
			Vector3(0.0f, 0.0f, 0.0f),
			Vector3(0.0f, 60.0f, 0.0f),
			35.0f);
	//タワー生成
	{
		auto tower = std::make_unique<Tower>(this);

		tower->init();

		tower->SetLocalBoundingSphere(towerLocalBS);
		tower->SetLocalBoundingCapsule(towerLocalCapsule); // カプセル

		SRT srt;
		srt.pos = Vector3(237.0f, 6.0f, -247.0f);
		srt.rot = Vector3(0.0f, 0.94f, 0.0f);
		srt.scale = Vector3(1, 1, 1);

		tower->setSRT(srt);
		tower->GetHPBar()->SetPosition(Vector3(srt.pos.x, srt.pos.y + 120.0f, srt.pos.z));

		m_structures.push_back(std::move(tower));
	}

	// ネクサスローカルBS
	GM31::GE::Collision::BoundingSphere nexusLocalBS;
	{
		CStaticMesh* mesh =
			MeshManager::getMesh<CStaticMesh>("nexus.obj");

		const std::vector<VERTEX_3D>& vertices =
			mesh->GetVertices();

		std::vector<Vector3> vs;

		for (auto& v : vertices)
		{
			vs.push_back(v.Position);
		}

		SRT srt;
		nexusLocalBS =
			GM31::GE::Collision::calcBSphere(vs, srt);

		nexusLocalBS.radius *= 0.9f;
	}
	// ネクサスローカルCapsule
	GM31::GE::Collision::BoundingCapsule nexusLocalCapsule =
		GM31::GE::Collision::SetBoundingCapsule(
			Vector3(0.0f, -100.0f, 0.0f),
			Vector3(0.0f, 30.0f, 0.0f),
			30.0f);
	// ネクサス生成
	{
		auto nexus = std::make_unique<Nexus>(this);

		nexus->init();

		nexus->SetLocalBoundingSphere(nexusLocalBS);
		nexus->SetLocalBoundingCapsule(nexusLocalCapsule); // カプセル

		SRT srt;
		srt.pos = Vector3(608.0f, 43.0f, 430.0f);
		srt.scale = Vector3(1, 1, 1);

		nexus->setSRT(srt);
		nexus->GetHPBar()->SetPosition(Vector3(srt.pos.x, srt.pos.y + 80.0f, srt.pos.z));

		m_structures.push_back(std::move(nexus));
	}

	SRT srt;

	srt.pos = Vector3(0, 0, 0);
	srt.rot = Vector3(0, 0, 0);
	srt.scale = Vector3(1, 1, 1);

	Matrix4x4 world = srt.GetMatrix();


	// 床
	CStaticMesh* floorMesh = MeshManager::getMesh<CStaticMesh>("new_map_floor5_collision.obj");
	m_floorCollision.Build(floorMesh, world);

	// 壁
	CStaticMesh* wallMesh = MeshManager::getMesh<CStaticMesh>("new_map_wall3_collision.obj");
	m_wallCollision.Build(wallMesh, world);

	// グリッド
	m_navigationGrid.Build(
		m_floorCollision,
		m_wallCollision,
		-900,
		900,
		-900,
		900,
		20.0f,
		m_player->GetWorldBoundingSphere().radius);

	for (auto& s : m_structures)
	{
		s->SetWorldBoundingSphere(
			transformBSphere(
				s->GetLocalBoundingSphere(),
				s->getSRT()));

		auto bs = s->GetWorldBoundingSphere();

		m_navigationGrid.AddObstacle(
			bs.center,
			bs.radius);

		s->SetWorldBoundingCapsule(
			transformBCapsule(
				s->GetLocalBoundingCapsule(),
				s->getSRT()));
	}

	// ミニマップ
	m_minimap.Init();

	// HUD
	m_HUD.Init();

	// フォント
	Renderer::GetDirectWrite().SetFonts(
		FontList::FontName::BeaufortJP,
		DWRITE_FONT_WEIGHT_BOLD,
		DWRITE_FONT_STYLE_NORMAL,
		DWRITE_FONT_STRETCH_NORMAL,
		32.0f,
		L"en-us"
	);

	// パーティクル
	m_particleManager.Init(
		"assets/texture/hit_particle.png"
	);

	// パーティクルレンダーターゲット
	m_particleRenderTarget.Init(
		Application::GetWidth(),
		Application::GetHeight()
	);

	// ブラー横用
	m_blurHorizontalRenderTarget.Init(
		Application::GetWidth(),
		Application::GetHeight()
	);

	// ブラー縦用
	m_blurVerticalRenderTarget.Init(
		Application::GetWidth(),
		Application::GetHeight()
	);

	// シーン全体保存用
	m_sceneRenderTarget.Init(
		Application::GetWidth(),
		Application::GetHeight(),
		DXGI_FORMAT_R8G8B8A8_UNORM
	);

	// パーティクルにブラーを掛けたあとに保存するレンダーターゲット
	m_postProcess.Init();

}

void WallScene::dispose()
{
	// サウンド
	m_sound.Uninit();

	// ミニマップ
	m_minimap.Dispose();

	// 現在のシーン固有のDebugUIを解除
	DebugUI::ClearDebugFunctions();
}

void WallScene::DebugPlayerSRT()
{
	ImGui::Begin("debug Player SRT");

	SRT playercurrentsrt = m_player->getSRT();
	Vector3 scale = playercurrentsrt.scale;
	Vector3 rot = playercurrentsrt.rot;

	bool isChanged = false;

	// スライダーが操作されて値が変わった場合、isChanged が true になる
	isChanged |= ImGui::SliderFloat3("rotation", &rot.x, -PI, PI);
	isChanged |= ImGui::SliderFloat3("scale", &scale.x, 1.0f, 10.0f);

	if (isChanged)
	{
		playercurrentsrt.rot = rot;
		playercurrentsrt.scale = scale;

		m_player->setSRT(playercurrentsrt);
	}

	ImGui::End();
}

void WallScene::DebugStructures()
{
	ImGui::Begin("Structure");

	static int selected = 0;

	const char* names[] =
	{
		"Tower",
		"Nexus"
	};

	ImGui::Combo(
		"Structure",
		&selected,
		names,
		IM_ARRAYSIZE(names));

	if (selected >= m_structures.size())
	{
		ImGui::End();
		return;
	}

	Structure* structure =
		m_structures[selected].get();

	SRT srt = structure->getSRT();

	Vector3 pos = srt.pos;
	Vector3 rot = srt.rot;
	Vector3 scale = srt.scale;

	bool changed = false;

	changed |= ImGui::SliderFloat3(
		"Position",
		&pos.x,
		-1000.0f,
		1000.0f);

	changed |= ImGui::SliderFloat3(
		"Rotation",
		&rot.x,
		-PI,
		PI);

	changed |= ImGui::SliderFloat3(
		"Scale",
		&scale.x,
		0.1f,
		10.0f);

	if (changed)
	{
		srt.pos = pos;
		srt.rot = rot;
		srt.scale = scale;

		structure->setSRT(srt);

		// BoundingSphereを更新
		structure->SetWorldBoundingSphere(
			transformBSphere(
				structure->GetLocalBoundingSphere(),
				structure->getSRT()));

		// BoundingCapsuleを更新
		structure->SetWorldBoundingCapsule(
			transformBCapsule(
				structure->GetLocalBoundingCapsule(),
				structure->getSRT()));
	}

	ImGui::End();
}

// マウス(スクリーン座標)からワールド座標を求める
Vector3 WallScene::GetMouseWorldPos()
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

// プレイヤー攻撃生成
void WallScene::CreateProjectile(DamageTarget* target)
{
	//OutputDebugStringA("CreateProjectile\n");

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

	auto p = std::make_unique<projectile>(this);

	// 初期化
	p->init();

	// 発射時のプレイヤー位置
	Vector3 playerPos = m_player->getPos();

	// 発射時のターゲット位置
	Vector3 targetPos = target->getPos();

	// 発射時の距離
	float distance = (targetPos - playerPos).Length();

	// プレイヤーの最大攻撃射程
	float attackRange = m_player->GetAttackRange();

	// 距離からダメージを決定
	int damage = CalculateAttackDamage(
		distance,
		attackRange);
	p->SetImpactLevel(m_attackImpactLevel);

	// 攻撃にダメージを設定
	p->SetDamage(damage);

	// The editor offset is expressed in the player's local horizontal frame.
	const Matrix4x4 playerRotation = Matrix4x4::CreateRotationY(m_player->getSRT().rot.y);
	const Vector3 worldSpawnOffset = Vector3::Transform(
		m_playerProjectileSpawnOffset,
		playerRotation);
	p->setPosition(playerPos + worldSpawnOffset);

	// ターゲット設定
	p->SetTarget(target);

	m_projectiles.push_back(std::move(p));

}

int WallScene::CalculateAttackDamage(const float& distance, const float& attackRange)
{
	// 基本ダメージ
	constexpr float baseDamage = 100.0f;

	//========================================
	// 距離ごとの追加ダメージ
	//========================================
	constexpr float damageAt50 = 0.0f;
	constexpr float damageAt80 = 50.0f;
	constexpr float damageAt100 = 80.0f;

	// 射程0なら通常ダメージ
	if (attackRange <= 0.0f)
	{
		SetAttackImpactLevel(AttackImpactLevel::Small);
		return static_cast<int>(baseDamage);
	}

	//========================================
	// 距離を「射程に対する割合」にする
	//========================================
	float ratio = distance / attackRange;

	ratio = std::clamp(ratio, 0.0f, 1.0f);

	float bonusDamage = 0.0f;


	//========================================
	// 0% ～ 50%
	//========================================
	if (ratio < 0.5f)
	{
		float t = ratio / 0.5f;
		bonusDamage = damageAt50 * t;
		SetAttackImpactLevel(AttackImpactLevel::Small);
	}

	//========================================
	// 50% ～ 80%
	//========================================
	else if (ratio < 0.8f)
	{
		float t = (ratio - 0.5f) / (0.8f - 0.5f);
		bonusDamage = damageAt50 + (damageAt80 - damageAt50) * t;
		SetAttackImpactLevel(AttackImpactLevel::Medium);
	}

	//========================================
	// 80% ～ 100%
	//========================================
	else
	{
		float t = (ratio - 0.8f) / (1.0f - 0.8f);
		bonusDamage = damageAt80 + (damageAt100 - damageAt80) * t;
		SetAttackImpactLevel(AttackImpactLevel::Large);
	}


	return static_cast<int>(baseDamage + bonusDamage);
}

void WallScene::CreateEnemyProjectile(const Vector3& startPos, const Vector3& targetPos, float speed, bool stun)
{
	auto p = std::make_unique<EnemyProjectile>(this);

	p->init();

	p->setPosition(startPos);

	Vector3 dir = targetPos - startPos;

	p->SetDirection(dir);

	p->SetSpeed(speed);

	p->SetStun(stun);

	m_enemyProjectiles.push_back(std::move(p));
}

void WallScene::CreateBossProjectile(const Vector3& startPos, const Vector3& targetPos, float speed, bool stun)
{
	auto p = std::make_unique<BossProjectile>(this);

	p->init();

	p->setPosition(startPos);

	Vector3 dir = targetPos - startPos;

	p->SetDirection(dir);
	p->SetSpeed(speed);
	p->SetStun(stun);

	p->SetTarget(m_player.get());

	m_enemyProjectiles.push_back(std::move(p));
}

void WallScene::SpawnMinions(BossEnemy* boss)
{
	RandomEngine rnd;

	Vector3 bossPos = boss->getPos();

	const float minRadius = 80.0f;
	const float maxRadius = 180.0f;

	int current = GetAliveRangedMinionCount();
	int need = MAX_MINIONS - current;

	for (int i = 0; i < need; i++)
	{
		bool found = false;
		Vector3 spawnPos;

		// 最大20回くらい位置を探す
		for (int j = 0; j < 20; j++)
		{
			float angle = (float)rnd.uniformReal(0.0f, PI * 2.0f);
			float radius = (float)rnd.uniformReal(minRadius, maxRadius);

			spawnPos.x = bossPos.x + cosf(angle) * radius;
			spawnPos.z = bossPos.z + sinf(angle) * radius;

			spawnPos.y = m_floorCollision.GetGroundHeight(
				spawnPos.x,
				spawnPos.z);

			if (m_navigationGrid.IsWalkable(spawnPos))
			{
				found = true;
				break;
			}
		}

		if (found)
		{
			CreateRangedMinion(spawnPos);
		}
	}
}

void WallScene::CreateRangedMinion(const Vector3& pos)
{
	auto e = std::make_unique<RangedMinion>(this);

	e->init();

	e->SetLocalBoundingSphere(m_rangedMinionLocalBS);

	SRT srt;
	srt.pos = pos;      // 渡された座標に置くだけ
	srt.scale = Vector3(1, 1, 1);

	e->setSRT(srt);
	e->GetHPBar()->SetPosition(Vector3(srt.pos.x, srt.pos.y + 30.0f, srt.pos.z));

	e->SetPlayer(m_player.get());

	// 召喚位置を持ち場にする
	e->SetHomePosition(e->getPos());

	m_enemies.push_back(std::move(e));
}

int WallScene::GetAliveRangedMinionCount() const
{
	int count = 0;

	for (const auto& e : m_enemies)
	{
		auto* minion = dynamic_cast<RangedMinion*>(e.get());

		if (!minion)
		{
			continue;
		}

		if (minion->IsDead())
		{
			continue;
		}

		count++;
	}

	return count;
}

// スクリーン座標からワールド空間のレイを生成
GM31::GE::Collision::Ray WallScene::GetMouseRay()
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

enemy* WallScene::PickEnemy()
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

		if (GM31::GE::Collision::CollisionRaySphere(
			ray.origin,
			ray.direction,
			enemy->GetWorldBoundingSphere(),
			hitDistance))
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

Structure* WallScene::PickStructure()
{
	GM31::GE::Collision::Ray ray = GetMouseRay();

	Structure* result = nullptr;
	float nearestDistance = FLT_MAX;

	for (auto& structure : m_structures)
	{
		if (structure->IsDead())
		{
			continue;
		}

		float hitDistance;

		if (GM31::GE::Collision::CollisionRayCapsule(
			ray.origin,
			ray.direction,
			structure->GetWorldBoundingCapsule(),
			hitDistance))
		{
			if (hitDistance < nearestDistance)
			{
				nearestDistance = hitDistance;
				result = structure.get();
			}
		}
	}

	return result;
}

void WallScene::MovePlayerWithPath(const Vector3& goal)
{
	m_smoothPath.clear();
	auto clearCurrentPath = [this]()
	{
		m_player->StopDestination(m_player->getPos());
		m_player->SetPath({});
		m_minimap.SetPath({});
	};

	m_startNode =
		m_navigationGrid.GetNodeFromWorld(
			m_player->getPos());

	m_goalNode =
		m_navigationGrid.GetNodeFromWorld(goal);

	if (!m_startNode || !m_goalNode)
	{
		clearCurrentPath();
		return;
	}

	if (!m_startNode->walkable)
	{
		// 開始ノードが歩行不能なら近くの歩行可能ノードを使う
		m_startNode = m_navigationGrid.FindAdjacentWalkableNode(m_startNode);
	}

	if (!m_playerAstar.FindPath(
		m_navigationGrid,
		m_startNode,
		m_goalNode))
	{
		clearCurrentPath();
		return;
	}

	std::vector<Vector3> path;

	for (auto node : m_playerAstar.GetPath())
	{
		path.push_back(node->worldPos);
	}

	std::reverse(path.begin(), path.end());

	// 経路をスムーズ化
	path = SmoothPath(path, m_player->GetWorldBoundingSphere().radius);

	// スムーズ化後の経路を保存
	m_smoothPath = path;

	// ミニマップに経路渡す
	m_minimap.SetPath(m_smoothPath);

	m_player->SetPath(path);
}

std::vector<Vector3> WallScene::SmoothPath(const std::vector<Vector3>& path, const float& radius)
{
	if (path.size() <= 2)
	{
		return path;
	}

	std::vector<Vector3> smoothPath;

	int current = 0;

	smoothPath.push_back(path[current]);

	while (current < static_cast<int>(path.size()) - 1)
	{
		int farthest = current + 1;

		// 現在地点から、できるだけ遠くの地点へ
		// 直接移動できるか調べる
		for (int i = current + 1;
			i < static_cast<int>(path.size());
			i++)
		{
			if (m_navigationGrid.IsLineWalkable(
				path[current],
				path[i],
				radius))
			{
				farthest = i;
			}
			else
			{
				// これより先は調べない
				break;
			}
		}

		smoothPath.push_back(path[farthest]);

		current = farthest;
	}

	return smoothPath;
}

void WallScene::MoveEnemyWithPath(enemy* e)
{
	Node* start = m_navigationGrid.GetNodeFromWorld(e->getPos());

	Vector3 goalPos = m_player->getPos();

	if (auto* boss = dynamic_cast<BossEnemy*>(e))
	{
		if (e->GetState() != EnemyState::Return)
		{
			goalPos = boss->GetSpacingMovementGoal();
		}
	}

	// 帰還中は持ち場へ向かう
	if (e->GetState() == EnemyState::Return)
	{
		goalPos = e->GetHomePosition();
	}

	// 遠距離ミニオンだけプレイヤーの回りに散らばる
	if (auto* ranged = dynamic_cast<RangedMinion*>(e))
	{
		if (e->GetState() != EnemyState::Return)
		{
			goalPos += ranged->GetGoalOffset();
		}
	}

	Node* goal = m_navigationGrid.GetNodeFromWorld(goalPos);

	// 目的地が歩行不可なら近傍の歩行可能ノードを取得
	goal = m_navigationGrid.FindAdjacentWalkableNode(goal);

	if (!goal)
	{
		// それでも歩行不可能ならノードを直接入れる
		goal = m_navigationGrid.GetNodeFromWorld(goalPos);
		goal = m_navigationGrid.FindAdjacentWalkableNode(goal);
	}

	if (!start || !goal)
	{
		return;
	}

	// 最大経路探索範囲
	float searchRange = 300.0f;

	if (e->GetState() == EnemyState::Return)
	{
		searchRange = 1000.0f;
	}

	if (!m_enemyAster.FindPathEnemy(
		m_navigationGrid,
		start,
		goal,
		searchRange))
	{
		return;
	}

	std::vector<Vector3> path;

	for (auto node : m_enemyAster.GetPath())
	{
		path.push_back(node->worldPos);
	}

	std::reverse(path.begin(), path.end());

	path = SmoothPath(path, e->GetWorldBoundingSphere().radius);


	e->SetPath(path);
}

DamageTarget* WallScene::PickTarget()
{
	GM31::GE::Collision::Ray ray = GetMouseRay();

	DamageTarget* result = nullptr;
	float nearestDistance = FLT_MAX;

	// 敵
	for (auto& enemy : m_enemies)
	{
		if (enemy->IsDead())
		{
			continue;
		}

		float hitDistance;

		if (GM31::GE::Collision::CollisionRaySphere(
			ray.origin,
			ray.direction,
			enemy->GetWorldBoundingSphere(),
			hitDistance))
		{
			if (hitDistance < nearestDistance)
			{
				nearestDistance = hitDistance;
				result = enemy.get();
			}
		}
	}

	// 建造物
	for (auto& structure : m_structures)
	{
		if (structure->IsDead())
		{
			continue;
		}

		// タワーが残っている間はネクサスは選択できない
		if (dynamic_cast<Nexus*>(structure.get()) &&
			IsTowerAlive())
		{
			continue;
		}

		float hitDistance;

		if (GM31::GE::Collision::CollisionRayCapsule(
			ray.origin,
			ray.direction,
			structure->GetWorldBoundingCapsule(),
			hitDistance))
		{
			if (hitDistance < nearestDistance)
			{
				nearestDistance = hitDistance;
				result = structure.get();
			}
		}
	}

	return result;
}

Vector3 WallScene::ResolveMoveGoal(const Vector3& clickPos)
{
	if (m_navigationGrid.IsWalkable(clickPos))
	{
		return clickPos;
	}

	Node* node =
		m_navigationGrid.GetNodeFromWorld(clickPos);

	Node* nearNode =
		m_navigationGrid.FindAdjacentWalkableNode(node);

	if (nearNode)
	{
		return nearNode->worldPos;
	}

	return m_navigationGrid.FindReachablePoint(
		m_player->getPos(),
		clickPos);
}

bool WallScene::IsTowerAlive() const
{
	for (const auto& s : m_structures)
	{
		if (dynamic_cast<Tower*>(s.get()) &&
			!s->IsDead())
		{
			return true;
		}
	}

	return false;
}

void WallScene::DebugDrawOption()
{


	ImGui::Checkbox("Floor Collision", &m_drawFloorCollision);
	ImGui::Checkbox("Wall Collision", &m_drawWallCollision);
	ImGui::Checkbox("Navigation Grid", &m_drawNavigationGrid);
	ImGui::Checkbox("Player Navigation Grid", &m_drawPlayerNavigationGrid);
	ImGui::Checkbox("Enemy Navigation Grid", &m_drawEnemyNavigationGrid); 
	ImGui::Checkbox("Player BC", &m_drawPlayerBS);
	ImGui::Checkbox("Player Attack BC", &m_drawPlayerAttackBC);
	ImGui::Checkbox("Enemy BS", &m_drawEnemyBS);
	ImGui::Checkbox("Structure BS", &m_drawStructureBS);
	ImGui::Checkbox("Mouse Ground Hit", &m_drawMouseHit);
	ImGui::Checkbox("RagedMinion Range", &m_drawRangedMinionRange);
	ImGui::Checkbox("Enemy View Range", &m_drawEnemyView);


}

void WallScene::ApplyArcherModelScale()
{
	const float scale = m_archerModelBaseScale * m_archerScaleMultiplier;
	m_archerSrt.scale = Vector3(scale, scale, scale);
	m_archerGroundOffset = -m_archerModelMinY * scale;
}

bool WallScene::LoadPlayerModelSettings()
{
	constexpr const char* settingsPath = "assets/SaveDate/player_model_settings.json";
	std::ifstream input(settingsPath, std::ios::binary);
	if (!input)
	{
		return false;
	}

	const std::string json(
		(std::istreambuf_iterator<char>(input)),
		std::istreambuf_iterator<char>());
	float scaleMultiplier = 1.0f;
	float attackSpawnTiming = 0.65f;
	Vector3 spawnOffset = Vector3::Zero;
	if (!ReadJsonFloat(json, "characterScaleMultiplier", scaleMultiplier) ||
		!ReadJsonFloat(json, "x", spawnOffset.x) ||
		!ReadJsonFloat(json, "y", spawnOffset.y) ||
		!ReadJsonFloat(json, "z", spawnOffset.z))
	{
		return false;
	}

	m_archerScaleMultiplier = std::clamp(scaleMultiplier, 0.5f, 3.0f);
	ReadJsonFloat(json, "attackSpawnTiming", attackSpawnTiming);
	m_attackSpawnTiming = std::clamp(attackSpawnTiming, 0.0f, 1.0f);
	spawnOffset.x = std::clamp(spawnOffset.x, -200.0f, 200.0f);
	spawnOffset.y = std::clamp(spawnOffset.y, -200.0f, 200.0f);
	spawnOffset.z = std::clamp(spawnOffset.z, -200.0f, 200.0f);
	m_playerProjectileSpawnOffset = spawnOffset;
	return true;
}

bool WallScene::SavePlayerModelSettings() const
{
	constexpr const char* settingsPath = "assets/SaveDate/player_model_settings.json";
	std::ofstream output(settingsPath, std::ios::binary | std::ios::trunc);
	if (!output)
	{
		return false;
	}

	output << std::fixed << std::setprecision(4)
		<< "{\n"
		<< "  \"characterScaleMultiplier\": " << m_archerScaleMultiplier << ",\n"
		<< "  \"attackSpawnTiming\": " << m_attackSpawnTiming << ",\n"
		<< "  \"projectileSpawnOffset\": {\n"
		<< "    \"x\": " << m_playerProjectileSpawnOffset.x << ",\n"
		<< "    \"y\": " << m_playerProjectileSpawnOffset.y << ",\n"
		<< "    \"z\": " << m_playerProjectileSpawnOffset.z << "\n"
		<< "  }\n"
		<< "}\n";
	return output.good();
}

void WallScene::DebugPlayerModelSettings()
{
	ImGui::Separator();
	ImGui::Text("Player Model and Projectile");
	if (ImGui::SliderFloat("Character size", &m_archerScaleMultiplier, 0.5f, 3.0f, "%.2fx"))
	{
		ApplyArcherModelScale();
	}
	ImGui::Text("Projectile offset from player origin (local coordinates)");
	ImGui::DragFloat3(
		"Spawn offset",
		&m_playerProjectileSpawnOffset.x,
		0.5f,
		-200.0f,
		200.0f,
		"%.1f");
	ImGui::Text("Attack spawn timing within attack animation");
	float attackSpawnPercent = m_attackSpawnTiming * 100.0f;
	ImGui::SetNextItemWidth(300.0f);
	bool attackSpawnTimingChanged = ImGui::SliderFloat(
		"##AttackSpawnTimingSlider",
		&attackSpawnPercent,
		0.0f,
		100.0f,
		"%.2f%%");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(90.0f);
	attackSpawnTimingChanged |= ImGui::InputFloat(
		"##AttackSpawnTimingInput",
		&attackSpawnPercent,
		0.01f,
		1.0f,
		"%.2f",
		ImGuiInputTextFlags_CharsDecimal);
	ImGui::SameLine();
	ImGui::Text("%%");
	if (attackSpawnTimingChanged)
	{
		attackSpawnPercent = std::round(std::clamp(attackSpawnPercent, 0.0f, 100.0f) * 100.0f) / 100.0f;
		m_attackSpawnTiming = attackSpawnPercent / 100.0f;
	}
	if (ImGui::Button("Reset player settings"))
	{
		m_archerScaleMultiplier = 1.0f;
		m_playerProjectileSpawnOffset = Vector3::Zero;
		m_attackSpawnTiming = 0.65f;
		ApplyArcherModelScale();
	}
	ImGui::SameLine();
	if (ImGui::Button("Save JSON"))
	{
		m_playerModelSettingsStatus = SavePlayerModelSettings()
			? "Settings saved"
			: "Could not write settings JSON";
	}
	ImGui::SameLine();
	if (ImGui::Button("Load JSON"))
	{
		if (LoadPlayerModelSettings())
		{
			ApplyArcherModelScale();
			m_playerModelSettingsStatus = "Settings loaded";
		}
		else
		{
			m_playerModelSettingsStatus = "Could not read settings JSON";
		}
	}
	if (!m_playerModelSettingsStatus.empty())
	{
		ImGui::TextUnformatted(m_playerModelSettingsStatus.c_str());
	}
	ImGui::Text("JSON: assets/SaveDate/player_model_settings.json");
}

void WallScene::DebugParticleRenderTarget()
{
	ImGui::Begin("Particle Bloom Debug");

	ImGui::Text("Original");

	ImGui::Image(
		(ImTextureID)m_particleRenderTarget.GetShaderResourceView(),
		ImVec2(300, 169)
	);

	ImGui::Text("Horizontal Blur");

	ImGui::Image(
		(ImTextureID)m_blurHorizontalRenderTarget.GetShaderResourceView(),
		ImVec2(300, 169)
	);

	ImGui::Text("Vertical Blur");

	ImGui::Image(
		(ImTextureID)m_blurVerticalRenderTarget.GetShaderResourceView(),
		ImVec2(300, 169)
	);

	ImGui::End();
}

void WallScene::DebugBloomRenderTarget()
{
	ImGui::Begin("Bloom RenderTarget");

	ImGui::Text("Scene RT");

	if (m_sceneRenderTarget.GetShaderResourceView())
	{
		ImGui::Image(
			(ImTextureID)m_sceneRenderTarget.GetShaderResourceView(),
			ImVec2(320.0f, 180.0f)
		);
	}

	ImGui::Separator();

	ImGui::Text("Vertical Blur RT");

	if (m_blurVerticalRenderTarget.GetShaderResourceView())
	{
		ImGui::Image(
			(ImTextureID)m_blurVerticalRenderTarget.GetShaderResourceView(),
			ImVec2(320.0f, 180.0f)
		);
	}

	ImGui::End();
}

void WallScene::OrderPlayerAttack(DamageTarget* target)
{
	if (!m_player->CanControl() || !target || target->IsDead())
	{
		return;
	}

	// 直接指定への切り替えでは移動指示だけを解除する。
	m_player->CancelAttackMoveOrder();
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

void WallScene::UpdatePlayerAttackMove()
{
	if (!m_player->IsAttackMoveMode() || !m_player->CanControl())
	{
		return;
	}

	DamageTarget* target = m_player->GetAttackTarget();
	if (target && target->IsDead())
	{
		m_player->ClearAttackTarget();
		target = nullptr;
	}

	// 発射済みの攻撃と後隙が終わるまでは、再選択や経路移動を始めない。
	if (m_player->IsAttackWindup() || m_player->IsAttackRecovery())
	{
		return;
	}

	// 生存していて射程内にいる現在の対象を維持する。
	if (m_player->IsTargetInAttackRange(target))
	{
		m_player->StopDestination(m_player->getPos());
		return;
	}

	if (target)
	{
		m_player->ClearAttackTarget();
	}

	target = FindAttackMoveTarget();
	if (target)
	{
		m_player->StartAttack(target);
		m_player->StopDestination(m_player->getPos());
		m_hasAttackPath = false;
	}
	else if (!m_player->IsMoving())
	{
		// 攻撃による停止位置から、保存していた目的地への経路を作り直す。
		MovePlayerWithPath(m_player->GetAttackMoveDestination());
	}
}

// アタックムーブ中の射程内の敵検索
DamageTarget* WallScene::FindAttackMoveTarget()
{
	DamageTarget* result = nullptr;
	float bestDistanceSquared = FLT_MAX;
	const Vector3 clickPos = m_player->GetAttackMoveDestination();
	auto considerTarget = [&](DamageTarget* target)
	{
		if (!m_player->IsTargetInAttackRange(target))
		{
			return;
		}
		Vector3 offset = target->getPos() - clickPos;
		offset.y = 0.0f;
		const float distanceSquared = offset.LengthSquared();
		if (distanceSquared < bestDistanceSquared)
		{
			bestDistanceSquared = distanceSquared;
			result = target;
		}
	};

	//--------------------------------
	// 敵検索
	//--------------------------------
	for (auto& enemy : m_enemies)
	{
		considerTarget(enemy.get());
	}

	//--------------------------------
	// 建造物検索
	//--------------------------------
	for (auto& structure : m_structures)
	{
		if (dynamic_cast<Nexus*>(structure.get()) &&
			IsTowerAlive())
		{
			continue;
		}

		considerTarget(structure.get());
	}
	return result;
}


