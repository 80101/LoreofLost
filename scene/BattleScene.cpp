/** @file
 * @brief （概要）対戦の状態・素材の寿命と、更新・描画の入口。
 */
#include "../gameplay/session/GameSession.h"
#include "../ui/UiRuntime.h"
#include "../ui/CursorController.h"
#include "../diagnostics/DeveloperUi.h"
#include "../gameplay/battle/BattleGeometry.h"
#include "../settings/BattleSettingsDetail.h"
#include "../system/core/FrameRate.h"
#include "../system/platform/RuntimePaths.h"
#include "../system/audio/BgmManager.h"
#include "../settings/GlobalAudioSettings.h"
#include "../system/audio/MenuAudio.h"
#include "../settings/ControlMode.h"
#include "../gameplay/ai/AiTacticalEvaluator.h"
#include    <memory>
#include	<string>
#include	<array>
#include	<cstdint>
#include	<cfloat>
#include	<filesystem>
#include	<string_view>
#include	<utility>
#include	<vector>
#include	<cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iterator>
#include	"BattleScene.h"
#include	"../system/rendering/CShader.h"
#include	"../system/resources/MeshManager.h"
#include	"../system/rendering/CStaticMesh.h"
#include	"../system/rendering/CStaticMeshRenderer.h"
#include	"../system/rendering/Renderer.h"
#include	"../system/math/Transform.h"
#include	"../system/rendering/C3DShape.h"
#include	"../system/rendering/LineDrawer.h"
#include	"../system/core/CommonTypes.h"
#include	"../system/rendering/PlaneDrawer.h"
#include	"../system/imgui/imgui.h"
#include	"../system/rendering/CPlane.h"
#include	"../system/collision/Collision.h"
#include	"../gameplay/characters/Player.h"
#include	"../gameplay/world/Field.h"
#include	"../gameplay/world/Wall.h"
#include	"../system/core/RandomEngine.h"
#include	"../system/rendering/SphereDrawer.h"
#include    "../system/rendering/CylinderDrawer.h"
#include    "../system/rendering/ConeDrawer.h"
#include    "../system/rendering/BoxDrawer.h"
#include    "../system/rendering/CapsuleDrawer.h"
#include	"../system/input/InputManager.h"
#include	"../system/scene/SceneManager.h"
#include    "../system/math/Utility.h"
#include <algorithm>
#include "../gameplay/battle/MatchCombatRules.h"
#include "../gameplay/ai/AiStateMachine.h"
#include "../ui/common/ForestUi.h"

using BattleGeometry::transformBSphere;
using BattleGeometry::transformBCapsule;

// 無名名前空間
namespace {
	/** @brief （概要）草地から見分けられ、背景から浮きすぎない陣地目印の青・赤。不透明色で輪郭を保つ。 */
	const Color kPlayerTerritoryStoneColor(0.24f, 0.52f, 0.78f, 1.0f);
	const Color kEnemyTerritoryStoneColor(0.76f, 0.28f, 0.23f, 1.0f);

	/**
	 * @brief （概要）地面になじむ石の目印を描き、陣地境界を示す。
	 * @param minZ （引数）マップの手前側のZ座標。
	 * @param maxZ （引数）マップの奥側のZ座標。
	 * @param boundaryX （引数）左右の陣地を分ける境界のX座標。
	 * @param color （引数）石の表示色。中立地帯のあるマップでは境界ごとに陣営色を指定する。
	 * @param sharedBoundary （引数）trueなら1本の境界を左半分は指定色、右半分は敵の赤で描く。
	 * @details （詳細）通路と草地は一枚の地面テクスチャ内で自然に混ざる。
	 *  石の目印は見た目専用で、移動や攻撃の当たり判定には使わない。
	 */
	void DrawArenaDecoration(float minZ, float maxZ, float boundaryX, const Color& color, bool sharedBoundary = false)
	{
		const Vector3 groundRotation(PI * 0.5f, 0.0f, 0.0f);
		/// @details （詳細）境界は連続した線で描かず、地面になじむ小さな石の目印で示す。
		constexpr float markerSpacing = 34.0f;
		for (float z = minZ + 14.0f; z < maxZ - 10.0f; z += markerSpacing)
		{
			if (sharedBoundary)
			{
				/** @details （詳細）旧マップは境界が同じXにある。元の幅7を半分ずつ塗り分け、重ね描きのちらつきと境界位置のずれを防ぐ。単位はワールド単位。 */
				PlaneDrawerDraw(groundRotation, 3.5f, 13.0f, color, boundaryX - 1.75f, 1.3f, z);
				PlaneDrawerDraw(groundRotation, 3.5f, 13.0f, kEnemyTerritoryStoneColor, boundaryX + 1.75f, 1.3f, z);
			}
			else
			{
				PlaneDrawerDraw(groundRotation, 7.0f, 13.0f, color, boundaryX, 1.3f, z);
			}
		}
	}


	struct Load3DInfo {
		std::string meshid{};
		std::string filename;
		std::string texdirectoryname;
		/** @brief （概要）モデルに記録された元テクスチャを読み込むか。 */
		bool loadTextures;
		Load3DInfo(std::string id, std::string p1, std::string p2, bool useTextures = true) {
			meshid = id;
			filename = p1;
			texdirectoryname = p2;
			loadTextures = useTextures;
		}
	};

	std::string getfilename(std::string_view filestring) {
		auto u8name = std::filesystem::path(filestring).filename().u8string();
		return { reinterpret_cast<const char*>(u8name.data()), u8name.size() };
	}

	std::array<Load3DInfo, 11> g_loadmodel =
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
		"PrototypeMap.obj",
		"assets/model/PrototypeMap/PrototypeMap.obj",
		"assets/model/PrototypeMap/"),

		/** @details （詳細）ネクサスのモデルは対戦中に出現する資源の描画に使用する。 */
		Load3DInfo(
		"nexus.obj",
		"assets/model/nexus/nexus.obj",      // モデル名
		"assets/model/nexus/"),                // テクスチャのパス

		/** @details （詳細）資源の足元を囲む石。描画時は専用の石色を使う。 */
		Load3DInfo("shitou_02.FBX", "assets/model/Mesh/shitou_02.FBX", "assets/model/Mesh/", false),
		/** @details （詳細）外周の岩壁に既存の岩メッシュを使い、元テクスチャの読み込みは省略する。 */
		Load3DInfo("shitu03.FBX", "assets/model/Mesh/shitu03.FBX", "assets/model/Mesh/", false),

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

}













BattleScene::BattleScene()
{
}



void BattleScene::ApplyCameraZoomLimit()
{
	if (m_camera.GetZoomRate() >= m_spacingSettings.minimumCameraZoom) return;
	m_camera.SetZoomRate(m_spacingSettings.minimumCameraZoom - m_camera.GetZoomRate());
	const Vector3 look = m_camera.GetLookat();
	const float zoom = m_camera.GetZoomRate();
	/** @details （詳細）下限を引き上げた時だけ実位置も更新し、ゲーム入力を止めている間も設定を反映する。
	 * 下限を下げた時は勝手に拡大せず、次のホイール操作で指定距離まで寄れるようにする。 */
	m_camera.SetPosition(Vector3(look.x, 400.0f * zoom, look.z - 250.0f * zoom));
}

void BattleScene::UpdateArenaEnvironment()
{
	if (m_appliedArenaSlopeHeight == m_spacingSettings.arenaSlopeHeight &&
		m_appliedArenaSlopeWidth == m_spacingSettings.arenaSlopeWidth) return;
	/** @details （詳細）斜面の頂点だけを更新し、森の高さと影の範囲も同時に合わせる。 */
	m_arenaSkirt.SetDimensions(m_spacingSettings.arenaSlopeHeight, m_spacingSettings.arenaSlopeWidth);
	m_arenaBackdrop.SetForestHeight(m_arenaSkirt.GetForestHeight());
	const float margin = m_spacingSettings.arenaSlopeWidth * (190.0f / 210.0f);
	m_arenaBackdrop.SetOutlineBounds(Vector3(m_mapMinX - margin, 0, m_mapMinZ - margin),
		Vector3(m_mapMaxX + margin, 0, m_mapMaxZ + margin));
	m_appliedArenaSlopeHeight = m_spacingSettings.arenaSlopeHeight;
	m_appliedArenaSlopeWidth = m_spacingSettings.arenaSlopeWidth;
}

void BattleScene::draw(uint64_t deltatime)
{
	if(m_gameMenu.Paused())deltatime=0;
	UpdateArenaEnvironment();
	ApplyCameraZoomLimit();
	m_camera.Draw();
	if (m_playerHPBar) m_playerHPBar->SetViewMatrix(m_camera.GetViewMatrix());
	/** @details （詳細）同じ光の向きを照明と影の両方に設定し、見た目の方向をそろえる。 */
	const float lightAzimuth = DirectX::XMConvertToRadians(m_spacingSettings.shadowLightAzimuth);
	const float lightElevation = DirectX::XMConvertToRadians(m_spacingSettings.shadowLightElevation);
	const float horizontal = std::cos(lightElevation);
	LIGHT sceneLight = Renderer::GetLight();
	sceneLight.Direction = Vector4(std::sin(lightAzimuth) * horizontal, -std::sin(lightElevation),
		std::cos(lightAzimuth) * horizontal, 0.0f);
	Renderer::SetLight(sceneLight);
    m_characterLighting.Update(m_spacingSettings.characterLighting,Vector3(sceneLight.Direction.x,sceneLight.Direction.y,sceneLight.Direction.z),
        m_camera.GetPosition(),m_camera.GetLookat());

	/** @details （詳細）両者の現在の姿勢を光から描き、地面に落ちる影の深度を作る。 */
	bool shadowReady = false;
	if (m_spacingSettings.showDepthShadow && m_archerReady)
	{
		const Vector3 center((m_mapMinX + m_mapMaxX) * 0.5f, 0.0f, (m_mapMinZ + m_mapMaxZ) * 0.5f);
		const float extent = (std::max)(m_mapMaxX - m_mapMinX, m_mapMaxZ - m_mapMinZ) * 1.5f + 240.0f;
		if (m_shadowMap.Begin(center, extent))
		{
			/** @brief （概要）足元を中心に影用のモデルだけを拡大・縮小する。
			 *  @param pose （引数）実際のキャラクターの位置と姿勢。
			 *  @return （戻り値）影の大きさを反映した変換行列。
			 */
			const auto shadowWorld = [this](const SRT& pose)
			{
				return pose.GetMatrix() * Matrix4x4::CreateTranslation(-pose.pos) *
					Matrix4x4::CreateScale(m_spacingSettings.depthShadowScale) * Matrix4x4::CreateTranslation(pose.pos);
			};
			Matrix4x4 world = shadowWorld(m_archerSrt);
			Renderer::SetWorldMatrix(&world);
			m_archerMesh.SetArrowVisible(m_archerAnimationState == ArcherAnimationState::Attack ||
				m_archerAnimationState == ArcherAnimationState::QWindup);
			m_archerAnimation.RefreshPose();
			m_archerAnimation.Draw();
			for (auto& e : m_enemies)
			{
				auto* boss = dynamic_cast<BossEnemy*>(e.get());
				if (!boss || (e->IsDead() && m_enemyArcherAnimationState != ArcherAnimationState::Death)) continue;
				world = shadowWorld(m_enemyArcherSrt);
				Renderer::SetWorldMatrix(&world);
				m_archerMesh.SetArrowVisible(m_enemyArcherAnimationState == ArcherAnimationState::Attack ||
					m_enemyArcherAnimationState == ArcherAnimationState::QWindup);
				m_enemyArcherAnimation.RefreshPose();
				m_enemyArcherAnimation.Draw();
			}
            m_garden.DrawShadow();
			m_shadowMap.End();
			m_camera.Draw();
			shadowReady = true;
		}
	}

	// 3軸カラー
	Color axiscol[3] = {
		Color(1, 0, 0, 1),
		Color(0, 1, 0, 1),
		Color(0, 1, 1, 1)
	};

	// 3本のworld軸を描画
	//for (int cnt = 0; cnt < m_segments.size(); cnt++)
	//{
	//	Matrix4x4 worldmtx = Matrix4x4::Identity;
	//	m_segments[cnt]->SetWidth(3);
	//	m_segments[cnt]->Draw(worldmtx, Color(0, 0, 0, 1));
	//}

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

	/** @details （詳細）地形の下へ低い森を投影し、古い一枚絵の背景を置き換える。 */
	m_arenaBackdrop.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix(), false, m_spacingSettings.arenaBackdrop);
	m_arenaSkirt.Draw();

	// マップ描画
	{
		SRT srt;

		srt.pos = Vector3(0, 0, 0);
		srt.rot = Vector3(0, 0, 0);
		srt.scale = Vector3(1, 1, 1);

		Matrix4x4 world = srt.GetMatrix();

		Renderer::SetWorldMatrix(&world);

		if (shadowReady) m_shadowMap.BindGround(m_spacingSettings.depthShadowOpacity);
		else ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>("PrototypeMap.obj")->Draw();
		if (shadowReady) m_shadowMap.UnbindGround();
	}
	/** @brief （概要）通行範囲の外に岩と木を並べ、レーンの外周に森の奥行きを作る。
	 *  @details （詳細）装飾専用の描画なので、当たり判定・経路探索・陣地の境界は変更しない。
	 */
	{
		Renderer::SetDepthEnable(true);
		Renderer::SetCullMode(D3D11_CULL_BACK);
		Renderer::SetBlendState(BS_ALPHABLEND);
		const auto* rock = MeshManager::getMesh<CStaticMesh>("shitu03.FBX");
		auto* rockRenderer = MeshManager::getRenderer<CStaticMeshRenderer>("shitu03.FBX");
		if (rock && rockRenderer && !rock->GetVertices().empty())
		{
			/** @details （詳細）元モデルの単位や原点に依存せず、指定した幅・高さ・奥行きに収める。 */
			Vector3 low = rock->GetVertices().front().Position, high = low;
			for (const auto& vertex : rock->GetVertices())
			{
				const auto& p = vertex.Position;
				low.x = (std::min)(low.x, p.x); low.y = (std::min)(low.y, p.y); low.z = (std::min)(low.z, p.z);
				high.x = (std::max)(high.x, p.x); high.y = (std::max)(high.y, p.y); high.z = (std::max)(high.z, p.z);
			}
			const Vector3 size = high - low;
			const auto drawRock = [&](float x, float z, float width, float height, float depth, float yaw)
			{
				/** @details （詳細）回転後の足元の四隅も調べ、斜面に少し埋めて岩の底が宙へ浮かないようにする。 */
				float ground = m_arenaSkirt.GetGroundHeight(x, z);
				for (int sx : {-1, 1})
				for (int sz : {-1, 1})
				{
					const float dx = sx * width * 0.4f, dz = sz * depth * 0.4f;
					ground = (std::min)(ground, m_arenaSkirt.GetGroundHeight(x + dx * std::cos(yaw) + dz * std::sin(yaw),
						z - dx * std::sin(yaw) + dz * std::cos(yaw)));
				}
				const Vector3 factor(width / (std::max)(0.001f, size.x), height / (std::max)(0.001f, size.y), depth / (std::max)(0.001f, size.z));
				const Vector3 origin(-(low.x + high.x) * 0.5f, -low.y, -(low.z + high.z) * 0.5f);
				Matrix4x4 world = Matrix4x4::CreateTranslation(origin) * Matrix4x4::CreateScale(factor) *
					Matrix4x4::CreateRotationY(yaw) * Matrix4x4::CreateTranslation(x, ground - 2.0f, z);
				Renderer::SetWorldMatrix(&world);
				ShaderManager::Get<CShader>("Shader3D")->SetGPU();
				rockRenderer->DrawWithMaterial(m_environmentRockMaterial);
			};
			/** @brief （概要）外側の縦横の岩列を、四隅の緩やかな円弧でつなぐ。
			 * @details （詳細）各角を中心に15・45・75度の位置へ3個ずつ追加する。
			 * 直角の角へ岩を積むのではなく、丸みのある輪郭にする。大きさと向きを少しずつ変え、
			 * 接地は他の岩と同じdrawRockに任せるため、斜面の高さ・広さを変更しても浮かない。
			 * 装飾のみの追加で、戦闘範囲や当たり判定は変更しない。
			 */
			for (int sx : {-1, 1})
			for (int sz : {-1, 1})
			{
				const float cornerX = sx < 0 ? m_mapMinX : m_mapMaxX;
				const float cornerZ = sz < 0 ? m_mapMinZ : m_mapMaxZ;
				for (int i = 0; i < 3; ++i)
				{
					const float angle = (15.0f + i * 30.0f) * PI / 180.0f;
					const float radius = 153.0f + ((i + (sx == sz ? 1 : 0)) % 3 - 1) * 5.0f;
					const float x = cornerX + sx * std::cos(angle) * radius;
					const float z = cornerZ + sz * std::sin(angle) * radius;
					drawRock(x, z, 94.0f + (i % 2) * 8.0f, 54.0f + (i % 3) * 7.0f,
						88.0f + (i % 2) * 10.0f, sx * sz * angle + i * 0.21f);
				}
			}
			/** @details （詳細）岩壁は連続した列にせず、大きさと奥行きが異なる塊として置く。 */
			for (int side = -1; side <= 1; side += 2)
			{
				/** @brief （概要）低い位置の大きな岩を重ね、遠方に崖の輪郭を作る。 */
				for (int i = 0; i < 7; ++i)
				{
					const float t = (i + 0.32f + (i % 3) * 0.13f) / 7.0f;
					const float x = m_mapMinX - 70.0f + (m_mapMaxX - m_mapMinX + 140.0f) * t;
					const float z = (side < 0 ? m_mapMinZ : m_mapMaxZ) + side * (146.0f + (i % 3) * 13.0f);
					drawRock(x, z, 90.0f + (i % 3) * 15.0f, 52.0f + (i % 4) * 9.0f,
						75.0f + (i % 2) * 20.0f, i * 0.43f);
				}
				for (int i = 0; i < 4; ++i)
				{
					const float z = m_mapMinZ + (m_mapMaxZ - m_mapMinZ) * (i + 0.45f) / 4.0f;
					const float x = (side < 0 ? m_mapMinX : m_mapMaxX) + side * (150.0f + (i % 2) * 15.0f);
					drawRock(x, z, 80.0f, 55.0f + (i % 3) * 10.0f, 105.0f, i * 0.5f);
				}
				for (int i = 0; i < 9; ++i)
				{
					const float t = (i + 0.35f + (i % 3) * 0.15f) / 9.0f;
					const float x = m_mapMinX + (m_mapMaxX - m_mapMinX) * t;
					const float z = (side < 0 ? m_mapMinZ : m_mapMaxZ) + side * (20.0f + (i % 3) * 9.0f);
					drawRock(x, z, 55.0f + (i % 3) * 9.0f, 22.0f + (i % 4) * 8.0f, 48.0f, 0.37f * i);
					if (i % 3 != 1) drawRock(x + 20.0f, z + side * 12.0f, 33.0f, 16.0f, 30.0f, i * 0.9f);
				}
				for (int i = 0; i < 6; ++i)
				{
					const float z = m_mapMinZ + (m_mapMaxZ - m_mapMinZ) * (i + 0.35f + (i % 2) * 0.2f) / 6.0f;
					const float x = (side < 0 ? m_mapMinX : m_mapMaxX) + side * (23.0f + (i % 3) * 8.0f);
					drawRock(x, z, 48.0f, 24.0f + (i % 3) * 9.0f, 65.0f, 0.4f * i);
				}
				/** @details （詳細）道の縁は小石を点在させ、中央の戦闘スペースは空ける。 */
				for (int i = 0; i < 13; ++i)
				{
					const float x = m_mapMinX + 30.0f + (i + (i % 3) * 0.19f) * (m_mapMaxX - m_mapMinX - 60.0f) / 12.5f;
					const float z = side * (88.0f + static_cast<float>((i * 13) % 27));
					drawRock(x, z, 5.0f + i % 3, 1.8f, 4.0f + i % 4, i * 0.7f);
				}
			}
		}
		/** @brief （概要）樹冠を複数の塊で作り、外周の奥へ高さの違う木を群生させる。 */
		for (int side = -1; side <= 1; side += 2)
		{
			for (int i = 0; i < 10; ++i)
			{
				const int group = i / 2;
				const float x = m_mapMinX + (m_mapMaxX - m_mapMinX) * (group + 0.5f) / 5.0f + (i % 2 ? 15.0f : -12.0f) + (group % 2) * 9.0f;
				const float z = (side < 0 ? m_mapMinZ : m_mapMaxZ) + side * (48.0f + (i % 3) * 12.0f);
				const float h = 36.0f + (i % 4) * 7.0f;
				/** @details （詳細）根元を新しい斜面へ下げ、手前の木が戦闘画面へ大きく被らない高さにする。 */
				const float treeBaseY = m_arenaSkirt.GetGroundHeight(x, z) - 1.5f;
				CylinderDrawerDraw(2.5f + (i % 2), h, Color(0.23f, 0.17f, 0.10f, 1.0f), x, treeBaseY, z);
				SRT foliage{};
				foliage.pos = Vector3(x, treeBaseY + h * 0.75f, z);
				foliage.scale = Vector3(14.0f + (i % 3) * 2.0f, 15.0f + (i % 2) * 3.0f, 13.0f + (i % 3));
				SphereDrawerDraw(foliage, Color(0.16f, 0.23f + 0.015f * (i % 3), 0.12f, 1.0f));
				foliage.pos += Vector3((i % 2 ? 7.0f : -7.0f), 6.0f, 3.0f);
				foliage.scale *= 0.70f;
				SphereDrawerDraw(foliage, Color(0.22f, 0.29f, 0.14f, 1.0f));
				/** @details （詳細）枝先の樹冠をずらし、単一の球に見える輪郭を和らげる。 */
				foliage.pos += Vector3(i % 2 ? -12.0f : 12.0f, -4.0f, -7.0f);
				foliage.scale *= 0.82f;
				SphereDrawerDraw(foliage, Color(0.18f, 0.26f, 0.12f, 1.0f));
			}
			/** @details （詳細）低い草は道の両脇だけに置き、矢やキャラクターを隠さない。 */
			for (int i = 0; i < 20; ++i)
			{
				const float x = m_mapMinX + 20.0f + (m_mapMaxX - m_mapMinX - 40.0f) * (i + 0.2f + (i % 4) * 0.15f) / 20.0f;
				const float z = side * (116.0f + static_cast<float>((i * 19) % 34));
				const float y = m_arenaSkirt.GetGroundHeight(x, z);
				ConeDrawerDraw(3.8f, 5.0f + (i % 3), Color(0.25f, 0.38f, 0.16f, 1.0f), x, y + 0.2f, z);
			}
		}
	}
	/** @details （詳細）外周の側面と岩の上へ薄い霧を重ね、人物と戦闘表示はその後に描く。 */
	m_arenaBackdrop.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix(), true, m_spacingSettings.arenaBackdrop);
	/** @details （詳細）足元の薄い丸影で、キャラクターが地面に接している位置を示す。 */
	if (m_spacingSettings.showFootShadow)
	{
		Renderer::SetBlendState(BS_ALPHABLEND);
		const auto drawFootShadow = [this](const Vector3& position)
		{
			const float groundY = m_floorCollision.GetGroundHeight(position.x, position.z);
			SphereDrawerDrawShadow(m_spacingSettings.footShadowRadius, groundY + 0.2f, position.x, position.z,
				Color(0.0f, 0.0f, 0.0f, m_spacingSettings.footShadowOpacity));
		};
		if (m_player) drawFootShadow(m_player->getPos());
		for (const auto& e : m_enemies)
		{
			const auto* boss = dynamic_cast<BossEnemy*>(e.get());
			if (!e->IsDead() || (boss && m_enemyArcherAnimationState == ArcherAnimationState::Death))
				drawFootShadow(e->getPos());
		}
	}
    m_garden.Draw(m_matchStarted && !m_spacingMatchEnded && !m_gameMenu.Paused() &&
        !UiRuntime::WantCaptureMouse() && !ImGui::GetIO().WantTextInput);
	DrawArenaDecoration(m_mapMinZ, m_mapMaxZ, m_activeArenaMap.Left(), kPlayerTerritoryStoneColor, m_activeArenaMap.map == 0);
	if (m_activeArenaMap.map == 1) DrawArenaDecoration(m_mapMinZ, m_mapMaxZ, m_activeArenaMap.Right(), kEnemyTerritoryStoneColor);
	DrawSpacingMatch();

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

		MeshManager::getRenderer<CStaticMeshRenderer>("PrototypeMap.obj")->Draw();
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

		MeshManager::getRenderer<CStaticMeshRenderer>("PrototypeMap.obj")->Draw();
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
    /** @details （詳細）通常の人物描画だけ三点照明へ切り替える。OFF・準備失敗なら従来シェーダーで比較できる。 */
    const auto bindCharacterShader=[&](){
        if(!m_characterLighting.Bind())ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
    };
    if (m_archerReady)
    {
        Matrix4x4 world = m_archerSrt.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        bindCharacterShader();
        m_archerMesh.SetArrowVisible(m_archerAnimationState == ArcherAnimationState::Attack ||
            m_archerAnimationState == ArcherAnimationState::QWindup);
        m_archerAnimation.RefreshPose();
        /** @details （詳細）無敵の青白い輪郭は人物だけへ追加する。既存の深度・裏面カリングを戻し、壁越しの透視にはしない。 */
        /** @details （詳細）輪郭幅0.45はワールド法線方向への拡大量、RGB(0.58,0.86,1)は青白い色、0.55は最大アルファ。
         * 表示のみの調整値で、無敵判定・当たり判定の半径は変えない。
         */
        const float guardGlow=!m_practice.SpacingEffectsAllowed() ? 0.f : m_player->SuccessBonus().InvulnerabilityGlow();
        if(guardGlow>0 && !m_player->IsDead()) {
            Renderer::SetDepthEnable(true);
            Renderer::SetOutline(.45f,.58f,.86f,1.f,.55f*guardGlow);
            Renderer::SetCullMode(D3D11_CULL_FRONT);
            ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
            m_archerAnimation.Draw();
            Renderer::SetCullMode(D3D11_CULL_BACK);
            bindCharacterShader();
        }
        /** @details （詳細）自分の被弾も短い赤白の輪郭で伝え、移動や攻撃の時間は止めない。 */
        if (m_hitFeedback[0]>0 && !m_player->IsDead())
        {
            Renderer::SetDepthEnable(true);
            Renderer::SetOutline(0.65f,1.0f,0.45f,0.38f,1.0f);
            Renderer::SetCullMode(D3D11_CULL_FRONT);
            ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
            m_archerAnimation.Draw();
            Renderer::SetCullMode(D3D11_CULL_BACK);
            bindCharacterShader();
        }
        m_archerAnimation.Draw();
        m_characterLighting.Unbind();
        ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
    }
    // プレイヤーBS描画
	if(m_drawPlayerBS)
	{
		auto bc = PlayerHitCapsule();

		Color color(1, 1, 1, 0.5f);

		if (m_drawHitEnemyAttack)
		{
			color = Color(1, 0, 0, 0.5f);
		}

		CapsuleDrawerDraw(bc.startpoint, bc.endpoint, bc.radius, color);
	}

	// 敵モデル描画
	for (auto& e : m_enemies)
	{
		auto* boss = dynamic_cast<BossEnemy*>(e.get());
		if (e->IsDead() && !(boss && m_archerReady && m_enemyArcherAnimationState == ArcherAnimationState::Death))
		{
			continue;
		}

		Matrix4x4 world = e->getSRT().GetMatrix();
		if (boss && m_archerReady)
		{
			world = m_enemyArcherSrt.GetMatrix();
			Renderer::SetWorldMatrix(&world);
			Renderer::SetDepthEnable(true);
			m_archerMesh.SetArrowVisible(m_enemyArcherAnimationState == ArcherAnimationState::Attack ||
				m_enemyArcherAnimationState == ArcherAnimationState::QWindup);
			m_enemyArcherAnimation.RefreshPose();
			if (!e->IsDead() && m_hitFeedback[1]>0)
			{
				Renderer::SetOutline(0.65f,1.0f,0.92f,0.72f,1.0f);
				Renderer::SetCullMode(D3D11_CULL_FRONT);
				ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
				m_enemyArcherAnimation.Draw();
			}
			else if (!e->IsDead() && (e->IsSelected() || e->IsMouseHover()))
			{
				const float hoverWidth = e->GetMouseHoverOutlineWidth();
				// The skinned character is much smaller than the old static enemy mesh.
				const float width = e->IsSelected() ? hoverWidth +
					(e->GetCurrentSelectedOutlineWidth() - hoverWidth) * 0.25f : hoverWidth;
				Renderer::SetOutline(width, 1.0f, 0.0f, 0.0f, 1.0f);
				Renderer::SetCullMode(D3D11_CULL_FRONT);
				ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
				m_enemyArcherAnimation.Draw();
			}
			Renderer::SetCullMode(D3D11_CULL_BACK);
			bindCharacterShader();
			m_enemyArcherAnimation.Draw();
            m_characterLighting.Unbind();
            ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
			continue;
		}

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

			auto bc = EnemyHitCapsule(*e);

			Color color(1, 1, 1, 0.5f);

			if (e.get() == m_hoverEnemy)
			{
				color = Color(1, 0, 0, 1);   // 赤
			}

			CapsuleDrawerDraw(bc.startpoint, bc.endpoint, bc.radius, color);
		}
	}

	// プレイヤー攻撃モデル描画
	m_projectileTrailRenderer.Draw();
	auto* arrowRenderer = MeshManager::getRenderer<CStaticMeshRenderer>("Arrrow.obj");
	for (auto& p : m_projectiles)
	{
		const bool fromPlayer = p->IsFromPlayer();
		/** @brief （概要）モデルの大きさだけを変更し、矢の移動や当たり判定には使わない。 */
		SRT arrowSrt = p->getSRT();
		arrowSrt.scale.x *= m_spacingSettings.autoArrowModelScale;
		arrowSrt.scale.y *= m_spacingSettings.autoArrowModelScale;
		arrowSrt.scale.z *= m_spacingSettings.autoArrowModelScale;
		Matrix4x4 world = arrowSrt.GetMatrix();
		Renderer::SetBlendState(BS_ALPHABLEND);
		Renderer::SetWorldMatrix(&world);
		m_projectileTrailRenderer.SetArrowTint(fromPlayer);
		arrowRenderer->Draw();

		/** @brief （概要）拡大した矢モデルを重ね、陣営色の半透明な光を作る。 */
		Renderer::SetBlendState(BS_ADDITIVE);
		const float glowScales[] = { 1.55f * m_spacingSettings.autoArrowGlowScale,
			2.1f * m_spacingSettings.autoArrowGlowScale };
		const float glowOpacities[] = { 0.24f, 0.10f };
		for (int layer = 0; layer < 2; ++layer)
		{
			SRT glowSrt = arrowSrt;
			glowSrt.scale.x *= glowScales[layer];
			glowSrt.scale.y *= glowScales[layer];
			glowSrt.scale.z *= glowScales[layer];
			Matrix4x4 glowWorld = glowSrt.GetMatrix();
			Renderer::SetWorldMatrix(&glowWorld);
			m_projectileTrailRenderer.SetArrowGlow(fromPlayer,
				glowOpacities[layer] * m_spacingSettings.autoArrowGlowIntensity);
			arrowRenderer->Draw();
		}
	}
	Renderer::SetBlendState(BS_ALPHABLEND);
	ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	/** @brief （概要）通常攻撃の矢が実際に使う移動区間カプセルを表示する。 */
	if (m_spacingSettings.showAutoProjectileHitbox)
	{
		for (auto& p : m_projectiles)
		{
			if (p->IsDead()) continue;
			auto bc = p->GetBoundingCapsule();
			CapsuleDrawerDraw(
				bc.startpoint,
				bc.endpoint,
				bc.radius,
				Color(1.0f, 1.0f, 1.0f, 0.85f));
		}
	}


	// 敵攻撃モデル描画
	for (auto& p : m_enemyProjectiles)
	{
		SRT projectileSrt = p->getSRT();
		if (dynamic_cast<BossProjectile*>(p.get()))
		{
			// EnemyProjectileのモデル向きはボール用なので、矢と同じ前方向へ直す。
			projectileSrt.rot.y -= PI;
			projectileSrt.scale = Vector3(3.0f, 3.0f, 3.0f);
		}
		Matrix4x4 world = projectileSrt.GetMatrix();

		Renderer::SetWorldMatrix(&world);

		ShaderManager::Get<CShader>("Shader3D")->SetGPU();

		MeshManager::getRenderer<CStaticMeshRenderer>(p->GetModelName())->Draw();
	}
	// 弾の当たり判定はデバッグ表示時だけ描く。
	if (m_drawEnemyBS)
	{
		for (auto& p : m_enemyProjectiles)
		{
			auto bs = p->GetBoundingSphere();
			SphereDrawerDraw(bs.radius, Color(1, 1, 0, 0.8f),
				bs.center.x, bs.center.y, bs.center.z);
		}
	}



	// Aキーでアタックムーブの地点を選ぶ間、プレイヤーの通常攻撃射程を表示。
	// 射程画像はキャラクターより先にDrawSpacingMatchで描く。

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
	if (m_drawNavigationGrid || m_drawWalkableGrid)
	{
		/** @details （詳細）陣営の移動仕様とは独立した確認表示。表示範囲を変えても探索対象の範囲は変えない。 */
		m_navigationGrid.DrawWalkability(m_player->getPos(), 400.0f, m_drawNearbyGridOnly, m_drawWalkableGrid, m_drawNavigationGrid);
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
		if (!e || (e->IsDead() && !e->GetHPBar()->IsVisualActive()))
		{
			continue;
		}

		HPBar* hpBar = e->GetHPBar();

		hpBar->SetOffset(m_spacingSettings.enemyGaugeOffset.y, m_spacingSettings.enemyGaugeOffset.x);
		hpBar->SetGaugeScale(m_spacingSettings.enemyGaugeScale.x, m_spacingSettings.enemyGaugeScale.y);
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
	/** @details （詳細）共通HPBarの平面内位置を更新する。減少アニメーションの進行状態は保持する。 */
	m_playerHPBar->SetOffset(m_spacingSettings.playerGaugeOffset.y, m_spacingSettings.playerGaugeOffset.x);
	m_playerHPBar->SetGaugeScale(m_spacingSettings.playerGaugeScale.x, m_spacingSettings.playerGaugeScale.y);
	m_playerHPBar->draw(deltatime);



	// ============================================================
	// 2D描画
	// ============================================================

	// 通常のパーティクル描画
    m_projectileTrailRenderer.DrawQSoftLight(m_camera);
    DrawFlowerBloomLight();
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
		1.0f,
		!m_practice.SpacingEffectsAllowed() ? 0.f : m_spacingSuccess.Desaturation()
	);

}

void BattleScene::init()
{
	LoadPlayerModelSettings();
	LoadSpacingSettings();
	m_previousSceneLight = Renderer::GetLight();
	m_previousSceneLightSaved = true;

	// サウンド初期化
	m_sound.Init();
	m_sound.SetMasterVolume(m_spacingSettings.seVolume);

	// カメラ(3D)の初期化
	m_camera.Init();
	/** @details （詳細）初期カメラはワールド座標(0,400,-250)、注視点は(0,0,50)。値は初期構図用で、追従・ズーム後の位置や地形の基準高さを定義するものではない。 */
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
	if (!ShaderManager::Get<CShader>("OutlineSkinShader"))
	{
		auto shader = std::make_unique<CShader>();
		shader->Create("shader/outlineSkinVS.hlsl", "shader/outlinePS.hlsl");
		ShaderManager::Register<CShader>("OutlineSkinShader", std::move(shader));
	}

	// メッシュを生成
	/** @brief （概要）付属テクスチャに依存せず、台座に落ち着いた石色を付ける。 */
	{
		MATERIAL stone{};
		stone.Ambient = Color(0.22f, 0.23f, 0.19f, 1.0f);
		stone.Diffuse = Color(0.26f, 0.27f, 0.22f, 1.0f);
		stone.Specular = Color(0.0f, 0.0f, 0.0f, 1.0f);
		stone.Emission = Color(0.02f, 0.02f, 0.015f, 1.0f);
		stone.TextureEnable = FALSE;
		m_resourcePedestalMaterial.Create(stone);
		/** @details （詳細）地形の岩は石畳と草に近い灰褐色にし、資源台座の色とは独立させる。 */
		stone.Ambient = Color(0.27f, 0.26f, 0.21f, 1.0f);
		stone.Diffuse = Color(0.32f, 0.31f, 0.25f, 1.0f);
		stone.Emission = Color(0.015f, 0.014f, 0.009f, 1.0f);
		m_environmentRockMaterial.Create(stone);
	}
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
		mesh->Load(g_loadmodel[cnt].filename, g_loadmodel[cnt].texdirectoryname, g_loadmodel[cnt].loadTextures);

		// メッシュレンダラを生成
		std::unique_ptr<CStaticMeshRenderer> meshrenderer{};
		meshrenderer = std::make_unique<CStaticMeshRenderer>();
		meshrenderer->Init(*mesh.get());

		MeshManager::RegisterMesh<CStaticMesh>(g_loadmodel[cnt].meshid, std::move(mesh));
		MeshManager::RegisterMeshRenderer<CStaticMeshRenderer>(g_loadmodel[cnt].meshid, std::move(meshrenderer));
	}
	/** @brief （概要）石の輪の一番薄い軸を上向きにし、中心と底を配置の基準にする。 */
	if (const auto* mesh = MeshManager::getMesh<CStaticMesh>("shitou_02.FBX"); mesh && !mesh->GetVertices().empty())
	{
		const auto& vertices = mesh->GetVertices();
		Vector3 low = vertices.front().Position;
		Vector3 high = low;
		for (const auto& vertex : vertices)
		{
			low.x = (std::min)(low.x, vertex.Position.x); low.y = (std::min)(low.y, vertex.Position.y); low.z = (std::min)(low.z, vertex.Position.z);
			high.x = (std::max)(high.x, vertex.Position.x); high.y = (std::max)(high.y, vertex.Position.y); high.z = (std::max)(high.z, vertex.Position.z);
		}
		const Vector3 extent = high - low;
		m_resourcePedestalRotation = Vector3::Zero;
		if (extent.z <= extent.x && extent.z <= extent.y) m_resourcePedestalRotation.x = PI * 0.5f;
		else if (extent.x <= extent.y && extent.x <= extent.z) m_resourcePedestalRotation.z = PI * 0.5f;
		const Matrix4x4 rotation = Matrix4x4::CreateFromYawPitchRoll(m_resourcePedestalRotation.y, m_resourcePedestalRotation.x, m_resourcePedestalRotation.z);
		low = high = Vector3::Transform(vertices.front().Position, rotation);
		for (const auto& vertex : vertices)
		{
			const Vector3 p = Vector3::Transform(vertex.Position, rotation);
			low.x = (std::min)(low.x, p.x); low.y = (std::min)(low.y, p.y); low.z = (std::min)(low.z, p.z);
			high.x = (std::max)(high.x, p.x); high.y = (std::max)(high.y, p.y); high.z = (std::max)(high.z, p.z);
		}
		m_resourcePedestalLocalOffset = Vector3(-(low.x + high.x) * 0.5f, -low.y, -(low.z + high.z) * 0.5f);
	}

    // Load the player model and its state-specific animation clips.
    /** @details （詳細）共通モデルの付け替えを初期化し、対戦用に矢の接続を組み直す。 */
    m_archerMesh.ClearBoneAttachments();
    const auto loadArcherClip = [](const char* path, const char*) -> const aiAnimation*
    {
        return SharedCharacterAssets::Instance().Animation(path);
    };
    m_archerIdleAnimation = loadArcherClip(
        "assets/motion/Archer/Unarmed Idle 01.fbx", "ArcherIdle");
    m_archerRunAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Sprint Forward.fbx", "ArcherRun");
    m_archerAttackAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Draw Arrow.fbx", "ArcherAttack");
    m_archerRecoilAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Aim Recoil.fbx", "ArcherRecoil");
    m_archerDeathAnimation = loadArcherClip(
        "assets/motion/Archer/Standing Death Backward 01.fbx", "ArcherDeath");
    // モーション固有の後退角を読み取り、被弾方向と実際の倒れる方向を一致させる。
    m_deathFallLocalYaw = 0.0f;
    if (m_archerDeathAnimation)
    {
        for (unsigned int i = 0; i < m_archerDeathAnimation->mNumChannels; ++i)
        {
            const aiNodeAnim* channel = m_archerDeathAnimation->mChannels[i];
            if (!channel || std::string_view(channel->mNodeName.C_Str()) != "mixamorig:Hips" ||
                channel->mNumPositionKeys < 2) continue;
            const aiVector3D drift = channel->mPositionKeys[channel->mNumPositionKeys - 1].mValue -
                channel->mPositionKeys[0].mValue;
            if (drift.x * drift.x + drift.z * drift.z > 0.0001f)
                m_deathFallLocalYaw = std::atan2(drift.x, drift.z);
            break;
        }
    }
    // Qは通常攻撃と区別できるよう、全身を大きく使う射撃モーションを優先する。
    // 読み込めない場合は従来の弓を引き絞るモーションへ戻す。
    m_archerQChargeAnimation = loadArcherClip(
        "assets/motion/Archer/Shooting Arrow Q.fbx", "ArcherQCharge");
    // 76フレーム中、42フレーム付近が引き切って放つ直前の姿勢。
    // 発射時刻は従来どおりwindupTimerで決め、モーションの後半だけを使わない。
    m_archerQChargeEndFraction = m_archerQChargeAnimation ? 42.0f / 75.0f : 1.0f;
    if (!m_archerQChargeAnimation)
    {
        m_archerQChargeAnimation = loadArcherClip(
            "assets/motion/Archer/Standing Aim Overdraw.fbx", "ArcherQChargeOverdrawFallback");
    }
    if (!m_archerQChargeAnimation)
    {
        m_archerQChargeAnimation = loadArcherClip(
            "assets/motion/Archer/Standing Aim Idle 01.fbx", "ArcherQChargeFallback");
    }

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
		m_enemyArcherAnimation.SetAnimationMesh(&m_archerMesh);
		m_enemyArcherAnimation.Init();
		m_enemyArcherAnimation.PlayAnimation(m_archerIdleAnimation, true, 1.0f);
		m_enemyArcherAnimationState = ArcherAnimationState::Idle;
        m_archerReady = true;
    }


	// プレイヤー生成
	m_player = std::make_unique<player>(this);
	m_player->init();
	m_player->ConfigureSpacingMatch(m_spacingSettings.hp, m_spacingSettings.attackRange, m_spacingSettings.attackCycle);
	m_player->SetSpacingAttackPhaseRatios(m_spacingSettings.playerAttackPhases.prepare,
		m_spacingSettings.playerAttackPhases.commit, m_spacingSettings.playerAttackPhases.recovery);

	// プレイヤー射程生成
	m_rangeIndicator = std::make_unique<Rangeindicator>(this);
	m_rangeIndicator->init();

	// クリック位置生成
	m_moveIndicator = std::make_unique<MoveIndicator>(this);
	m_moveIndicator->init();
	m_moveIndicator->SetGround(&m_floorCollision);

	// プレイヤーHPバー生成
	m_playerHPBar = std::make_unique<HPBar>(this);
	m_playerHPBar->SetSize(90.0f, 20.0f);
	m_playerHPBar->SetOffset(3.3f, -0.25f);
	m_playerHPBar->SetTexture(
		"assets/texture/HPBar_Back.png",
		"assets/texture/HPBar_HP.png"
	);
	m_playerHPBar->SetDamageTrailRed(true);
	m_playerHPBar->init();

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

	// ボスエネミー1体生成
	{
		auto e = std::make_unique<BossEnemy>(this);

		e->init();
		e->ConfigureSpacingMatch(
			m_spacingSettings.hp,
			m_spacingSettings.attackRange,
			m_spacingSettings.enemyAttackCycle);
		e->SetSpacingAttackPhaseRatios(m_spacingSettings.enemyAttackPhases.prepare,
			m_spacingSettings.enemyAttackPhases.commit, m_spacingSettings.enemyAttackPhases.recovery);

		e->SetLocalBoundingSphere(BossLocalBS);

		Vector3 spawnPos(100.0f, 0.0f, 0.0f);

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
		e->SetPrototypePlan(spawnPos, false);
		m_aiDestination = spawnPos;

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
	// The arena is rendered behind the welcome screen. Initialize both visuals
	// and the gameplay camera before the first frame, while match time is paused.
	for (const auto& candidate : m_enemies)
	{
		if (const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get()))
		{
			m_enemyStartSrt = boss->getSRT();
			m_enemyArcherSrt = boss->getSRT();
			m_enemyArcherSrt.scale = m_archerSrt.scale;
			m_enemyArcherSrt.pos = boss->getPos() + Vector3(0.0f, m_archerGroundOffset, 0.0f);
			break;
		}
	}
	m_playerStartSrt = m_player->getSRT();
	const Vector3 playerStart = m_player->getPos();
	const float startZoom = m_camera.GetZoomRate();
	m_camera.SetPosition(Vector3(playerStart.x, 400.0f * startZoom,
		playerStart.z - 250.0f * startZoom));
	m_camera.SetLookat(Vector3(playerStart.x, 0.0f, playerStart.z));
	UpdateArcherAnimation(0.0f);
	UpdateEnemyArcherAnimation(0.0f);

    // PLAYER WBS作成
	m_player->SetWorldBoundingSphere(
		transformBSphere(
			m_player->GetLocalBoundingSphere(),
			m_player->getSRT()));

	// プレイヤのパラメータを設定
	m_projectileTrailRenderer.Initialize();
	/** @details （詳細）操作ガイドの画像は初期化時だけ読み込み、両操作方式で共有する。 */
	const char* guidePaths[]={"keycap_blank.png","mouse_buttons_atlas.png","guide_backdrop.png"};
	for (size_t i=0;i<m_controlGuideTextures.size();++i)
		m_controlGuideTextures[i].Load(std::string("assets/UI/ControlGuide/")+guidePaths[i]);
	/** @details （詳細）戦闘演出の素材は初期化時に共有読み込みし、命中ごとの読み込みを行わない。 */
	const char* feedbackPaths[]={"auto_hit_gold.png","q_hit_ice.png","resource_shard_violet.png"};
	for (size_t i=0;i<m_combatFeedbackTextures.size();++i)
		m_combatFeedbackTextures[i].Load(std::string("assets/VFX/CombatFeedback/")+feedbackPaths[i]);
	/** @details （詳細）決着時に素材を読まずに済むよう、勝敗バナーは対戦準備時に一度読み込む。 */
	m_battleEndingBanners[0].Load(std::string("assets/UI/BattleEnding/victory_banner.png"));
	m_battleEndingBanners[1].Load(std::string("assets/UI/BattleEnding/defeat_banner.png"));
	/** @details （詳細）秒読み中の読み込みを避け、装飾は対戦準備時に一度だけ取得する。 */
	m_countdownTextures[0].Load(std::string("assets/UI/BattleCountdown/countdown_frame.png"));
	m_countdownTextures[1].Load(std::string("assets/UI/BattleCountdown/start_banner.png"));
	/** @details （詳細）ぼかし用の段階は対戦準備時に一度だけ生成し、決着演出中の読み戻し・画像加工を避ける。 */
	for (size_t i=0;i<m_battleEndingSoft.size();++i)
		m_battleEndingSoft[i].Initialize(Renderer::GetDevice(),Renderer::GetDeviceContext(),m_battleEndingBanners[i].GetShaderResourceView());
	m_arenaFrame.Load(std::string("assets/UI/arena_frame.png"));
	m_attackTargetMarker.Load(std::string("assets/UI/attack_target_marker.png"));
    /** @details （詳細）移動課題では専用リングと既存の目標矢印・金枠を共用し、文字はゲーム側で描く。 */
    const char* practiceGoalPaths[]={"assets/UI/Tutorial/move_goal_ring_gold.png",
        "assets/UI/Objective/objective_arrow_gold.png","assets/UI/EnemySelection/selection_heading_plate.png"};
    for(size_t i=0;i<m_practiceGoalTextures.size();++i)m_practiceGoalTextures[i].Load(std::string(practiceGoalPaths[i]));
	/** @details （詳細）頭上UIの画像は一度だけ読み、再戦時も保持する。 */
	const char* overheadPaths[]={"frame.png","resource.png","auto_attack.png","q_skill.png"};
	for (size_t i=0;i<m_overheadStatusTextures.size();++i)
		m_overheadStatusTextures[i].Load(std::string("assets/UI/OverheadStatus/")+overheadPaths[i]);
	m_gameMenuUi.Load();
	UiRuntime::RegisterHUD([this]() {
        /** @details （詳細）練習案内と右側メニューの操作音を一つのフレームとして扱い、ホバー履歴の相互リセットを防ぐ。 */
        MenuAudio::BeginFrame(300+static_cast<int>(m_gameMenu.page),GetForegroundWindow()==Application::GetWindow());
        ImGui::BeginDisabled(m_gameMenu.Paused());DrawAttackTargetMarkers();DrawMatchHUD();DrawCombatFeedback();DrawOverheadStatus();DrawMatchOverlay();if(m_practice.Active())DrawBattlePractice();ImGui::EndDisabled();
#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
        /** @details （詳細）敵AIモニターは対戦設定と別に毎描画フレーム呼ぶ。停止中もF3を受け付け、メニューはこの後に描く。 */
        DrawAiMonitor();
#endif
        if(m_gameMenuUi.DrawBattle(m_gameMenu,!m_spacingMatchEnded))m_menuReturnTitle=true;
        MenuAudio::EndFrame(); });

	DeveloperUi::RegisterDraw([this]()
		{
			DebugPlayerModelSettings();
		});
	DeveloperUi::RegisterDraw([this]()
		{
		DebugSpacingMatch();
	});

	//// パーティクル用レンダーターゲット描画
	//DeveloperUi::RegisterDraw([this]()
	//	{
	//		DebugParticleRenderTarget();
	//	});

	//// パーティクルにブルームを掛けたレンダーターゲットを描画
	//DeveloperUi::RegisterDraw([this]()
	//	{
	//		DebugBloomRenderTarget();
	//	});


	SRT srt;

	srt.pos = Vector3(0, 0, 0);
	srt.rot = Vector3(0, 0, 0);
	srt.scale = Vector3(1, 1, 1);

	Matrix4x4 world = srt.GetMatrix();


	// 床
	CStaticMesh* floorMesh = MeshManager::getMesh<CStaticMesh>("PrototypeMap.obj");
	m_floorCollision.Build(floorMesh, world);

	// 平面モデルを壁用にも読み込み、外周から見えない境界壁を作る。
	CStaticMesh* wallMesh = MeshManager::getMesh<CStaticMesh>("PrototypeMap.obj");
	m_wallCollision.Build(wallMesh, world, true);
	m_mapMinX = FLT_MAX;
	m_mapMaxX = -FLT_MAX;
	m_mapMinZ = FLT_MAX;
	m_mapMaxZ = -FLT_MAX;
	for (const auto& vertex : floorMesh->GetVertices())
	{
		m_mapMinX = (std::min)(m_mapMinX, vertex.Position.x);
		m_mapMaxX = (std::max)(m_mapMaxX, vertex.Position.x);
		m_mapMinZ = (std::min)(m_mapMinZ, vertex.Position.z);
		m_mapMaxZ = (std::max)(m_mapMaxZ, vertex.Position.z);
	}
	/** @details （詳細）側面と遠景は一度だけ構築する。再戦時は保持し、当たり判定や陣地の境界は変えない。 */
    /** @details （詳細）花前の短い壁を外周壁へ追加してからグリッドを作る。練習も同じ壁・通行判定を使い、課題切替によるグリッド再構築を避ける。 */
    m_garden.Initialize(m_floorCollision,Vector3(m_mapMinX,0,m_mapMinZ),Vector3(m_mapMaxX,0,m_mapMaxZ),true);
    m_wallCollision.AppendWallTriangles(m_garden.WallTriangles());
	const float arenaGround = m_floorCollision.GetGroundHeight((m_mapMinX + m_mapMaxX) * 0.5f,
		(m_mapMinZ + m_mapMaxZ) * 0.5f);
	m_arenaSkirt.Initialize(Vector3(m_mapMinX, arenaGround, m_mapMinZ), Vector3(m_mapMaxX, arenaGround, m_mapMaxZ));
	m_arenaBackdrop.Initialize(Vector3(m_mapMinX - 190, arenaGround - 20, m_mapMinZ - 190),
		Vector3(m_mapMaxX + 190, arenaGround, m_mapMaxZ + 190), Matrix4x4::Identity, true);
	/** @details （詳細）森と斜面の最外周を同じ高さに揃え、下に隙間のある台座に見えるのを防ぐ。 */
	m_arenaBackdrop.SetForestHeight(m_arenaSkirt.GetForestHeight());
	UpdateArenaEnvironment();

	// グリッド
	m_navigationGrid.Build(
		m_floorCollision,
		m_wallCollision,
		m_mapMinX,
		m_mapMaxX,
		m_mapMinZ,
		m_mapMaxZ,
		20.0f,
		m_player->GetWorldBoundingSphere().radius,m_garden.Enabled());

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
	/** @details （詳細）壁クリック用の安全接続はロード中に生成し、最初のクリックに全域検査を持ち込まない。 */
	PrepareWallClickCache();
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

	/** @details （詳細）横長の画像を、長手方向がローカルZの照準へ貼る。
	 * 透明余白をUVで除き、先端を射程の終端へ、矢じりの幅をQ判定の直径へ対応させる。 */
	{
		constexpr float u0 = 120.0f / 2172.0f;
		constexpr float u1 = 2084.0f / 2172.0f;
		constexpr float v0 = 244.0f / 724.0f;
		constexpr float v1 = 480.0f / 724.0f;
		std::vector<VERTEX_3D> vertices(4);
		vertices[0].Position = Vector3(-1.0f, 0.0f, 0.0f);
		vertices[1].Position = Vector3( 1.0f, 0.0f, 0.0f);
		vertices[2].Position = Vector3(-1.0f, 0.0f, 1.0f);
		vertices[3].Position = Vector3( 1.0f, 0.0f, 1.0f);
		vertices[0].TexCoord = Vector2(u0, v0);
		vertices[1].TexCoord = Vector2(u0, v1);
		vertices[2].TexCoord = Vector2(u1, v0);
		vertices[3].TexCoord = Vector2(u1, v1);
		for (auto& vertex : vertices)
			vertex.Diffuse = Color(1,1,1,1);
		m_qAimVertices.Create(vertices);
		/** @details （詳細）内側の光は別頂点・別画像で重ねる。初回だけ作り、毎フレームの作成や書き換えを避ける。 */
		vertices[0].TexCoord=Vector2(376.0f/1774.0f,356.0f/887.0f);
		vertices[1].TexCoord=Vector2(376.0f/1774.0f,524.0f/887.0f);
		vertices[2].TexCoord=Vector2(1484.0f/1774.0f,356.0f/887.0f);
		vertices[3].TexCoord=Vector2(1484.0f/1774.0f,524.0f/887.0f);
		for(auto& vertex:vertices) vertex.Diffuse=Color(1,1,1,1);
		m_qAimFlowVertices.Create(vertices);
		m_qAimIndices.Create({0, 1, 2, 3});
		MATERIAL material{};
		material.Diffuse = Color(1, 1, 1, 1);
		material.TextureEnable = TRUE;
		m_qAimMaterial.Create(material);
		if (!ShaderManager::Contains("QAimTelegraphShader"))
		{
			auto shader = std::make_unique<CShader>();
			shader->Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");
			ShaderManager::Register("QAimTelegraphShader", std::move(shader));
		}
		m_qAimReady = m_qAimTexture.Load("assets/UI/QAim/q_aim_ice_base.png");
		m_qAimFlowReady = m_qAimFlowTexture.Load("assets/UI/QAim/q_aim_ice_flow.png");
	}
	/** @details （詳細）射程の画像と強調用メッシュは初回だけ作り、再戦で使い回す。 */
	m_playerRangeReady=m_playerRangeOutline.Load("assets/UI/AttackRange/player_range_outline.png");
	m_enemyRangeReady=m_enemyRangeOutline.Load("assets/UI/AttackRange/enemy_range_outline.png");
	m_rangeFillReady=m_rangeFillTexture.Load("assets/texture/RangeIndicator.png");
	{
		std::vector<VERTEX_3D> vertices;
		constexpr int segments=32;
		for (int i=0;i<segments;++i)
		{
			const auto vertex=[](float angle,float radius)
			{
				VERTEX_3D v{};
				const float x=std::cos(angle)*radius,z=std::sin(angle)*radius;
				v.Position=Vector3(x,0,z);
				v.TexCoord=Vector2(0.5f+x*0.5f,0.5f-z*0.5f);
				const float alpha=(std::max)(0.0f,1.0f-std::abs(angle)/0.7f);
				v.Diffuse=Color(1,1,1,alpha*0.9f);
				return v;
			};
			const float a=-0.7f+1.4f*i/segments,b=-0.7f+1.4f*(i+1)/segments;
			vertices.push_back(vertex(a,0.66f)); vertices.push_back(vertex(a,0.92f)); vertices.push_back(vertex(b,0.92f));
			vertices.push_back(vertex(a,0.66f)); vertices.push_back(vertex(b,0.92f)); vertices.push_back(vertex(b,0.66f));
		}
		m_enemyRangeHighlight.Create(vertices);
	}
	m_shadowMap.Init();
    m_characterLighting.Init();
	ResetMatch();

}

void BattleScene::dispose()
{
    m_characterLighting.Unbind();
	if(m_practice.Active())GameSession::Practice().requested=false;
	CursorController::SetGameMenuOpen(false);
	if (m_previousSceneLightSaved)
	{
		Renderer::SetLight(m_previousSceneLight);
		m_previousSceneLightSaved = false;
	}
	// サウンド
	m_sound.Uninit();

	// 現在のシーン固有のDebugUIを解除
	UiRuntime::ClearSceneCallbacks();
}



// マウス(スクリーン座標)からワールド座標を求める


// プレイヤー攻撃生成





















































































void BattleScene::ApplyArcherModelScale()
{
	const float scale = m_archerModelBaseScale * m_archerScaleMultiplier;
	m_archerSrt.scale = Vector3(scale, scale, scale);
	m_enemyArcherSrt.scale = m_archerSrt.scale;
	m_archerGroundOffset = -m_archerModelMinY * scale;
}
