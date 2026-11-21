#include "../system/FrameRate.h"
#include "../system/RuntimePaths.h"
#include "../system/BgmManager.h"
#include "../system/GlobalAudioSettings.h"
#include "../system/MenuAudio.h"
#include "../system/ControlMode.h"
#include "../system/AiTacticalEvaluator.h"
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
#include	"../system/CShader.h"
#include	"../system/MeshManager.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"
#include	"../system/renderer.h"
#include	"../system/transform.h"
#include	"../system/C3DShape.h"
#include	"../system/LineDrawer.h"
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
#include    "../system/CylinderDrawer.h"
#include    "../system/ConeDrawer.h"
#include    "../system/BoxDrawer.h"
#include    "../system/CapsuleDrawer.h"
#include	"../system/Inputmanager.h"
#include	"../system/scenemanager.h"
#include    "../system/utility.h"
#include <algorithm>
#include "../system/MatchCombatRules.h"
#include "../system/AiStateMachine.h"
#include "../system/ForestUi.h"

// 無名名前空間
namespace {
	/** @brief （概要）六倍率のUIと保存キーを同じ順番で扱うための項目表。 */
	constexpr float AiUtility::Behavior::* kBehaviorMembers[]={&AiUtility::Behavior::engage,&AiUtility::Behavior::pursue,
		&AiUtility::Behavior::resource,&AiUtility::Behavior::intercept,&AiUtility::Behavior::safety,&AiUtility::Behavior::qUse};
	constexpr const char* kBehaviorKeys[]={"Engage","Pursue","Resource","Intercept","Safety","QUse"};
	/** @brief （概要）Qの後だけ反動モーションの再生を始める位置。
	 *  @details （詳細）冒頭の弓を引き直す動きを飛ばし、引き切った姿勢に近い10/21フレームから始める。
	 *  通常攻撃の反動はこの値を使わず、従来どおり最初から再生する。
	 */
	constexpr float kQRecoilStartFraction = 10.0f / 21.0f;
	constexpr const char* kOverlaySettingNames[] = {
		"welcomeTitle", "welcomeHint", "welcomeRule", "welcomeControls", "startButton",
		"resultTitle", "victoryText", "defeatText", "scoreValue", "scoreCaption",
		"hpValue", "resourceValue", "rematchButton"
	};
	/** @brief （概要）設定ファイル内でAIタイプと六つの行動を識別する名前。 */
	constexpr const char* kAiWeightStyleNames[] = { "Standard", "Kill", "Resource", "Improved" };
	constexpr const char* kAiWeightActionNames[] = { "Attack", "Resource", "Defend", "Retreat", "Poke", "Contest" };
	constexpr float AiUtility::Weights::* kAiWeightFields[] = {
		&AiUtility::Weights::attack, &AiUtility::Weights::resource,
		&AiUtility::Weights::defend, &AiUtility::Weights::retreat, &AiUtility::Weights::poke,
		&AiUtility::Weights::contestResource
	};
	template <typename Character>
	const char* UiUtf8(const Character* text) noexcept
	{
		return reinterpret_cast<const char*>(text);
	}
	float DistanceXZ(const Vector3& a, const Vector3& b)
	{
		const float dx = a.x - b.x;
		const float dz = a.z - b.z;
		return std::sqrt(dx * dx + dz * dz);
	}
	/** @brief （概要）資源判断の設定名・表示名・範囲を一か所で定義する。
	 *  @details （詳細）保存と読込とImGuiが同じ項目を扱い、項目の追加漏れを防ぐ。
	 */
	struct ResourceDecisionField
	{
		const char* key; ///< @brief （概要）JSON内で項目を識別する英語名。
		const char* label; ///< @brief （概要）ImGuiに表示する項目名と単位。
		float AiUtility::ResourceDecision::* member; ///< @brief （概要）調整する係数を指すメンバーポインタ。
		float maximum; ///< @brief （概要）入力と読込で許可する最大値。最小値は0。
	};
	const ResourceDecisionField kResourceDecisionFields[] = {
		{ "AutoWeight", UiUtf8(u8"通常攻撃による取得（倍率）"), &AiUtility::ResourceDecision::autoWeight, 3.0f },
		{ "QWeight", UiUtf8(u8"Qによる取得（倍率）"), &AiUtility::ResourceDecision::qWeight, 3.0f },
		{ "BothBonusWeight", UiUtf8(u8"両取りの追加評価（倍率）"), &AiUtility::ResourceDecision::bothBonusWeight, 3.0f },
		{ "SpeedBonus", UiUtf8(u8"Qの到達時間の優位性（最大加点）"), &AiUtility::ResourceDecision::speedBonus, 2.0f },
		{ "RiskWeight", UiUtf8(u8"Q中の反撃リスク（減点倍率）"), &AiUtility::ResourceDecision::riskWeight, 3.0f },
		{ "ConservePenalty", UiUtf8(u8"安全な通常攻撃がある時のQ温存（減点）"), &AiUtility::ResourceDecision::conservePenalty, 2.0f },
		{ "MatchPointWeight", UiUtf8(u8"勝利直前の取得評価（加点倍率）"), &AiUtility::ResourceDecision::matchPointWeight, 3.0f }
	};
	/** @brief （概要）資源取得の七係数をまとめた調整開始用プリセット。
	 *  @details （詳細）配列の順番を保存用IDとして使う。既存IDの意味を変えないよう末尾へ追加する。
	 */
	struct ResourceDecisionPreset
	{
		const char* name; ///< @brief （概要）選択欄と適用状態に表示する名前。
		AiUtility::ResourceDecision values; ///< @brief （概要）適用ボタンでコピーする七係数。
	};
	const ResourceDecisionPreset kResourceDecisionPresets[] = {
		{ UiUtf8(u8"バランス型"), {1.00f, 1.00f, 1.00f, 0.30f, 1.00f, 0.35f, 1.00f} },
		{ UiUtf8(u8"両取り重視"), {0.80f, 0.85f, 1.60f, 0.30f, 0.80f, 0.30f, 1.20f} },
		{ UiUtf8(u8"堅実取得型"), {1.30f, 1.10f, 0.70f, 0.40f, 1.40f, 0.55f, 1.40f} },
		{ UiUtf8(u8"Q取得重視"), {0.70f, 1.45f, 1.00f, 0.55f, 1.20f, 0.15f, 1.20f} },
		{ UiUtf8(u8"勝ち切り重視"), {1.00f, 1.10f, 1.10f, 0.35f, 1.20f, 0.35f, 1.80f} }
	};
	/** @brief （概要）数値が指定したプリセットと一致するか確認する。
	 *  @param values （引数）実際に使用・保存されている七係数。
	 *  @param preset （引数）比較するプリセットID。
	 *  @return （戻り値）有効なIDで全係数が一致すればtrue。
	 *  @details （詳細）保存時の小数点以下三桁への丸め誤差だけを許容する。
	 */
	bool MatchesResourcePreset(const AiUtility::ResourceDecision& values, int preset)
	{
		if (preset < 0 || preset >= static_cast<int>(std::size(kResourceDecisionPresets))) return false;
		for (const auto& field : kResourceDecisionFields)
			if (!std::isfinite(values.*field.member) ||
				std::abs(values.*field.member - kResourceDecisionPresets[preset].values.*field.member) > 0.0005f)
				return false;
		return true;
	}
	Vector3 UnitXZ(Vector3 direction)
	{
		direction.y = 0.0f;
		if (direction.LengthSquared() < 0.0001f) return Vector3(1.0f, 0.0f, 0.0f);
		direction.Normalize();
		return direction;
	}
	/** @brief （概要）キャラクターの向きに合わせて矢の生成位置をワールド座標に変換する。
	 *  @param base （引数）キャラクターの足元の位置。
	 *  @param offset （引数）対戦設定の左右・高さ・前後のずれ。
	 *  @param yaw （引数）モデルが向いている角度。
	 *  @return （戻り値）実際に矢を生成する位置。
	 */
	Vector3 ShotSpawnPosition(const Vector3& base, const Vector3& offset, float yaw)
	{
		return base + Vector3::Transform(offset, Matrix4x4::CreateRotationY(yaw));
	}
	/** @brief （概要）Qの狙い方向に合わせて生成位置を回転する。
	 *  @param base （引数）発射するキャラクターの位置。
	 *  @param offset （引数）Q専用の生成位置のずれ。
	 *  @param direction （引数）Qの水平な発射方向。
	 *  @return （戻り値）予告線と矢が共有する開始位置。
	 */
	Vector3 QSpawnPosition(const Vector3& base, const Vector3& offset, const Vector3& direction)
	{
		return ShotSpawnPosition(base, offset, std::atan2(-direction.x, -direction.z));
	}
	float SegmentDistanceXZ(const Vector3& point, const Vector3& start, const Vector3& end)
	{
		const float dx = end.x - start.x;
		const float dz = end.z - start.z;
		const float lengthSquared = dx * dx + dz * dz;
		const float fraction = lengthSquared > 0.0001f
			? std::clamp(((point.x - start.x) * dx + (point.z - start.z) * dz) / lengthSquared, 0.0f, 1.0f)
			: 0.0f;
		const float px = start.x + dx * fraction;
		const float pz = start.z + dz * fraction;
		return std::sqrt((point.x - px) * (point.x - px) + (point.z - pz) * (point.z - pz));
	}

	/**
	 * @brief （概要）地面になじむ石の目印を描き、陣地境界を示す。
	 * @param minZ （引数）マップの手前側のZ座標。
	 * @param maxZ （引数）マップの奥側のZ座標。
	 * @param boundaryX （引数）左右の陣地を分ける境界のX座標。
	 * @details （詳細）通路と草地は一枚の地面テクスチャ内で自然に混ざる。
	 *  石の目印は見た目専用で、移動や攻撃の当たり判定には使わない。
	 */
	void DrawArenaDecoration(float minZ, float maxZ, float boundaryX)
	{
		const Vector3 groundRotation(PI * 0.5f, 0.0f, 0.0f);
		/// @details （詳細）境界は連続した線で描かず、地面になじむ小さな石の目印で示す。
		constexpr float markerSpacing = 34.0f;
		for (float z = minZ + 14.0f; z < maxZ - 10.0f; z += markerSpacing)
		{
			PlaneDrawerDraw(groundRotation, 7.0f, 13.0f,
				Color(0.40f, 0.39f, 0.34f, 1.0f), boundaryX, 1.3f, z);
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
	std::string EscapeJsonString(const std::string& value)
	{
		std::string escaped;
		for (unsigned char ch : value)
		{
			if (ch == '"' || ch == '\\') { escaped += '\\'; escaped += static_cast<char>(ch); }
			else if (ch == '\n') escaped += "\\n";
			else if (ch == '\r') escaped += "\\r";
			else if (ch == '\t') escaped += "\\t";
			else if (ch >= 0x20) escaped += static_cast<char>(ch);
		}
		return escaped;
	}
	bool ReadJsonString(const std::string& json, const std::string& key, std::string& value)
	{
		const std::size_t keyPos = json.find('"' + key + '"');
		if (keyPos == std::string::npos) return false;
		const std::size_t colon = json.find(':', keyPos + key.size() + 2);
		if (colon == std::string::npos) return false;
		std::size_t pos = json.find_first_not_of(" \t\r\n", colon + 1);
		if (pos == std::string::npos || json[pos++] != '"') return false;
		std::string parsed;
		for (; pos < json.size(); ++pos)
		{
			const char ch = json[pos];
			if (ch == '"') { value = std::move(parsed); return true; }
			if (ch == '\\' && ++pos < json.size())
			{
				switch (json[pos])
				{
				case 'n': parsed += '\n'; break;
				case 'r': parsed += '\r'; break;
				case 't': parsed += '\t'; break;
				case '"': parsed += '"'; break;
				case '\\': parsed += '\\'; break;
				default: return false;
				}
			}
			else parsed += ch;
		}
		return false;
	}
	void ReplaceTextToken(std::string& text, const char* token, int value)
	{
		const std::string replacement = std::to_string(value);
		const std::size_t tokenSize = std::strlen(token);
		std::size_t pos = 0;
		while ((pos = text.find(token, pos)) != std::string::npos)
		{
			text.replace(pos, tokenSize, replacement);
			pos += replacement.size();
		}
	}
	void NormalizeAttackPhaseRatio(BattleScene::AttackPhaseRatio& ratio)
	{
		const auto positive = [](float value) { return std::isfinite(value) ? (std::max)(0.0f, value) : 0.0f; };
		ratio.prepare = positive(ratio.prepare);
		ratio.commit = positive(ratio.commit);
		ratio.recovery = positive(ratio.recovery);
		const float total = ratio.prepare + ratio.commit + ratio.recovery;
		if (total <= 0.00001f) { ratio = {}; return; }
		ratio.prepare /= total;
		ratio.commit /= total;
		ratio.recovery = 1.0f - ratio.prepare - ratio.commit;
	}
	void SetAttackPhaseRatio(BattleScene::AttackPhaseRatio& ratio, int edited, float percent)
	{
		float* values[] = { &ratio.prepare, &ratio.commit, &ratio.recovery };
		const int firstOther = (edited + 1) % 3;
		const int secondOther = (edited + 2) % 3;
		const float remainder = 1.0f - std::clamp(percent / 100.0f, 0.0f, 1.0f);
		const float oldOthers = *values[firstOther] + *values[secondOther];
		const float firstShare = oldOthers > 0.00001f ? *values[firstOther] / oldOthers : 0.5f;
		*values[edited] = 1.0f - remainder;
		*values[firstOther] = remainder * firstShare;
		*values[secondOther] = remainder - *values[firstOther];
	}
}

float BattleScene::GetQWindupDuration() const
{
	return (std::max)(0.0f, m_spacingSettings.qWindup) *
		std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f) /
		std::clamp(m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f);
}

float BattleScene::GetQRecoveryDuration() const
{
	return (std::max)(0.0f, m_spacingSettings.qRecovery) /
		std::clamp(m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f);
}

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

BattleScene::BattleScene()
{
}

void BattleScene::update(uint64_t deltatime)
{
	/** @details （詳細）描画中に破棄せず、次の更新で練習から敵選択へ戻る。練習のHPや弾は持ち越さない。 */
	if(m_practiceExit){SceneManager::Practice().requested=false;SceneManager::Opponent().openSelection=true;SceneManager::Campaign()={};SceneManager::SetCurrentScene("TitleScene");return;}
	if(m_practiceRetry){m_practiceRetry=false;m_practice.Start();m_practicePrepared=BattlePracticeState::Step::Inactive;}
	/** @details （詳細）命中・取得・秒読み・勝敗音に同じ1対1用SE倍率を適用する。BGMは別管理する。 */
	m_sound.SetMasterVolume(m_spacingSettings.seVolume);
	/** @details （詳細）対戦時間を進める前に停止する。メニュー・BGMの共有管理だけは別途更新される。 */
	if(m_menuReturnTitle){GlobalAudio::Save();SaveSpacingSettings();SceneManager::Campaign()={};SceneManager::Opponent().openSelection=false;SceneManager::SetCurrentScene("TitleScene");return;}
	if(!m_spacingMatchEnded && !ImGui::GetIO().WantTextInput && GetForegroundWindow()==Application::GetWindow() && CInputManager::GetInstance().IsKeyTriggered(DIK_ESCAPE)){
		m_gameMenu.Escape();if(!m_gameMenu.Paused())GlobalAudio::Save();
	}
	if(m_gameMenu.Paused()){
		if(!m_menuPauseApplied){m_playerPoke.aiming=false;m_attackMoveArmed=false;m_sound.SetPaused(true);DebugUI::SetGameMenuOpen(true);m_menuPauseApplied=true;}
		return;
	}
	if(m_menuPauseApplied){m_sound.SetPaused(false);DebugUI::SetGameMenuOpen(false);m_menuPauseApplied=false;return;}
	/** @details （詳細）開戦後の0.45秒は操作・AIを止めず、プレートの退場だけを進める。 */
	if (m_matchStarted && m_campaignIntroPhase==CampaignIntroPhase::Countdown)
		m_countdown.Advance(static_cast<double>(deltatime)/1000000.0);
	UpdateCombatFeedback(static_cast<float>(deltatime)/1000000.0f);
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
		if (SceneManager::Campaign().encounterPending || SceneManager::Campaign().directBattle)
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
	if (m_spacingMatchEnded && (SceneManager::Campaign().encounterPending || SceneManager::Campaign().directBattle))
	{
		UpdateMatchEnding(deltatime);
		return;
	}
	const bool menuInputBlocked=m_gameMenu.BlockInput(CInputManager::GetInstance().IsMousePressed(CInputManager::MOUSE_LEFT) ||
		CInputManager::GetInstance().IsMousePressed(CInputManager::MOUSE_RIGHT) || CInputManager::GetInstance().IsKeyPressed(DIK_Q));
	const bool uiCapturingInput = DebugUI::WantCaptureMouse() || ImGui::GetIO().WantTextInput || menuInputBlocked || m_gameMenuUi.PointerOverMenuButton();
	if (!m_practice.Active() && (!m_spacingMatchEnded || m_matchResultReady) && (!uiCapturingInput || m_spacingMatchEnded) &&
		CInputManager::GetInstance().IsKeyTriggered(DIK_R))
	{
		if (SceneManager::Campaign().encounterPending && m_matchResultReady)
		{
			auto& campaign = SceneManager::Campaign();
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
	m_playerRangeFlash=(std::max)(0.0f,m_playerRangeFlash-static_cast<float>(deltatime)/1000000.0f);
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
	// 敵と資源のホバーは右クリックと同じ選択判定を使う。
	DamageTarget* hoveredTarget = uiCapturingInput ? nullptr : PickTarget();
	m_hoverEnemy = dynamic_cast<enemy*>(hoveredTarget);
	m_hoverResource = hoveredTarget == &m_resource;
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

	//----------------------------------
	// 操作
	//----------------------------------

	/** @details （詳細）簡単操作は常に自分を中心にし、通常操作だけ画面端移動とSpace追従を使う。 */
	const bool easyControls=ControlMode::Get()==ControlMode::Mode::Easy;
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

	//=======================================================================================
	// ヒットストップ中は更新止める
	//=======================================================================================
	if (!m_hitStop.IsActive())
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
				Vector3 clickPos = GetMouseWorldPos();
				clickPos.y += 0.5f;
				m_moveIndicator->Show(clickPos, false);

				m_player->StopAttack();

				Vector3 goal = ResolveMoveGoal(GetMouseWorldPos());

				m_pendingMoveAfterCommit = m_player->IsAttackCommitted();
				m_pendingMoveGoal = goal;
				if (!m_pendingMoveAfterCommit) MovePlayerWithPath(goal);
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
		UpdateSpacingMatch(static_cast<float>(deltatime) / 1000000.0f);
		// Q・敵陣ダメージによる決着も、通常攻撃と同じ終了演出へ入る。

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
			if (!m_debugEnemyStopped || m_practice.Active() || e->IsDead()) e->update(deltatime);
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

		//----------------------------------
		//  プレイヤー/敵　攻撃更新
		//----------------------------------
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
	DrawArenaDecoration(m_mapMinZ, m_mapMaxZ, m_activeArenaMap.Left());
	if (m_activeArenaMap.map == 1) DrawArenaDecoration(m_mapMinZ, m_mapMaxZ, m_activeArenaMap.Right());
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
    if (m_archerReady)
    {
        Matrix4x4 world = m_archerSrt.GetMatrix();
        Renderer::SetWorldMatrix(&world);
        ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
        m_archerMesh.SetArrowVisible(m_archerAnimationState == ArcherAnimationState::Attack ||
            m_archerAnimationState == ArcherAnimationState::QWindup);
        m_archerAnimation.RefreshPose();
        /** @details （詳細）自分の被弾も短い赤白の輪郭で伝え、移動や攻撃の時間は止めない。 */
        if (m_hitFeedback[0]>0 && !m_player->IsDead())
        {
            Renderer::SetDepthEnable(true);
            Renderer::SetOutline(0.65f,1.0f,0.45f,0.38f,1.0f);
            Renderer::SetCullMode(D3D11_CULL_FRONT);
            ShaderManager::Get<CShader>("OutlineSkinShader")->SetGPU();
            m_archerAnimation.Draw();
            Renderer::SetCullMode(D3D11_CULL_BACK);
            ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
        }
        m_archerAnimation.Draw();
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
			ShaderManager::Get<CShader>("Shader3DSkin")->SetGPU();
			m_enemyArcherAnimation.Draw();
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
		1.0f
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
	/** @details （詳細）頭上UIの画像は一度だけ読み、再戦時も保持する。 */
	const char* overheadPaths[]={"frame.png","resource.png","auto_attack.png","q_skill.png"};
	for (size_t i=0;i<m_overheadStatusTextures.size();++i)
		m_overheadStatusTextures[i].Load(std::string("assets/UI/OverheadStatus/")+overheadPaths[i]);
	m_gameMenuUi.Load();
	DebugUI::RegisterHUD([this]() {
        /** @details （詳細）練習案内と右側メニューの操作音を一つのフレームとして扱い、ホバー履歴の相互リセットを防ぐ。 */
        MenuAudio::BeginFrame(300+static_cast<int>(m_gameMenu.page),GetForegroundWindow()==Application::GetWindow());
        ImGui::BeginDisabled(m_gameMenu.Paused());DrawAttackTargetMarkers();DrawMatchHUD();DrawCombatFeedback();DrawOverheadStatus();DrawMatchOverlay();if(m_practice.Active())DrawBattlePractice();ImGui::EndDisabled();
        if(m_gameMenuUi.DrawBattle(m_gameMenu,!m_spacingMatchEnded))m_menuReturnTitle=true;
        MenuAudio::EndFrame(); });

	DebugUI::RedistDebugFunction([this]()
		{
			DebugPlayerModelSettings();
		});
	DebugUI::RedistDebugFunction([this]()
		{
		DebugSpacingMatch();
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
	ResetMatch();

}

void BattleScene::dispose()
{
	if(m_practice.Active())SceneManager::Practice().requested=false;
	DebugUI::SetGameMenuOpen(false);
	if (m_previousSceneLightSaved)
	{
		Renderer::SetLight(m_previousSceneLight);
		m_previousSceneLightSaved = false;
	}
	// サウンド
	m_sound.Uninit();

	// 現在のシーン固有のDebugUIを解除
	DebugUI::ClearDebugFunctions();
}



// マウス(スクリーン座標)からワールド座標を求める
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

// プレイヤー攻撃生成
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

    if (target == &m_resource && m_player->GetAttackResourceGeneration() != m_resource.GetGeneration()) return;
    SpawnAutoShot(true, target,
        ShotSpawnPosition(m_player->getPos(), m_spacingSettings.playerAutoSpawnOffset, m_player->getSRT().rot.y),
        m_player->GetAttackReleaseOffset());
}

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
    shot->SetAimHeight(target == &m_resource ? 0.0f :
        (fromPlayer ? m_spacingSettings.playerAutoAimHeight : m_spacingSettings.enemyAutoAimHeight));
    if (target) shot->SetTarget(target);
    else shot->SetPlayerTarget(m_player.get());
    shot->frameBegin = begin;
    shot->launchedAt = m_combatTime + shot->frameBegin;
    shot->order = ++m_combatOrder;
    m_projectiles.push_back(std::move(shot));
}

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

GM31::GE::Collision::BoundingCapsule BattleScene::PlayerHitCapsule() const
{
	const auto& sphere = m_player->GetWorldBoundingSphere();
	Vector3 center = sphere.center + Vector3(0.0f, m_spacingSettings.playerHitOffsetY, 0.0f);
	const Vector3 halfAxis(0.0f, m_spacingSettings.playerHitAxisLength * 0.5f, 0.0f);
	return GM31::GE::Collision::SetBoundingCapsule(center - halfAxis, center + halfAxis,
		sphere.radius * m_spacingSettings.playerHitRadiusScale);
}

GM31::GE::Collision::BoundingCapsule BattleScene::EnemyHitCapsule(const enemy& target) const
{
	const auto& sphere = target.GetWorldBoundingSphere();
	Vector3 center = sphere.center + Vector3(0.0f, m_spacingSettings.enemyHitOffsetY, 0.0f);
	const Vector3 halfAxis(0.0f, m_spacingSettings.enemyHitAxisLength * 0.5f, 0.0f);
	return GM31::GE::Collision::SetBoundingCapsule(center - halfAxis, center + halfAxis,
		sphere.radius * m_spacingSettings.enemyHitRadiusScale);
}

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

void BattleScene::MovePlayerWithPath(const Vector3& goal)
{
	m_smoothPath.clear();
	auto clearCurrentPath = [this]()
	{
		m_player->StopDestination(m_player->getPos());
		m_player->SetPath({});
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

	m_player->SetPath(path);
}

std::vector<Vector3> BattleScene::SmoothPath(const std::vector<Vector3>& path, const float& radius)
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

void BattleScene::MoveEnemyWithPath(enemy* e)
{
	Node* start = m_navigationGrid.GetNodeFromWorld(e->getPos());

	// 行動選択が決めた目的地を、経路探索が実際に歩ける経路へ変換する。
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
	if (dynamic_cast<BossEnemy*>(e)) searchRange = 2500.0f;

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
	return nullptr;
}

Vector3 BattleScene::ResolveMoveGoal(const Vector3& clickPos)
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

void BattleScene::UpdateEnemyAI(BossEnemy* boss, float dt)
{
	if (!boss || !m_player || m_spacingMatchEnded) return;
	/** @details （詳細）練習では通常AIの判断と資源狙いを止め、間合い課題の予告付きQだけを別途進める。倍率と保存値は保持する。 */
	if(m_practice.Active()){boss->SetPrototypePlan(boss->getPos(),false);boss->SetPrototypeResourceTarget(m_resource.getPos(),m_resource.GetGeneration(),false);return;}
	/** @details （詳細）開始前の選択は実行時だけ優先し、保存済みのAI切替や倍率には代入しない。 */
	const int selectedType=SceneManager::Opponent().type;
	const bool selectedOpponent=SceneManager::Campaign().directBattle && selectedType>=0 && selectedType<3;
	const bool behaviorEnabled=selectedOpponent || m_spacingSettings.aiBehaviorEnabled;
	const int behaviorType=selectedOpponent ? selectedType : m_spacingSettings.aiBehaviorType;
	const Vector3 enemyPosition = boss->getPos();
	m_aiTime += dt;
	m_aiIntentRemaining = (std::max)(0.0f, m_aiIntentRemaining - dt);
	// 観測履歴から少し前の情報を使う。入力を見た瞬間に反応するAIにしないため。
	m_aiObservations.push_back({m_aiTime, m_player->getPos(),
		m_player->GetAttackRecoveryTimeRemaining(), m_player->IsAttackWindup(), m_playerPoke.direction,
		m_playerPoke.windingUp ? (std::max)(0.1f, m_playerPoke.windupTimer) : 0.0f,
		m_playerPoke.recoveryTimer, m_playerPoke.castId,
		m_resource.getPos(), !m_resource.IsDead(), m_resourceTimer,
		m_resource.GetGeneration(), m_player->GetAttackTarget() == &m_resource, m_playerPoke.cooldownTimer});
	while (m_aiObservations.size() > 1 &&
		m_aiObservations[1].time <= m_aiTime - m_spacingSettings.aiReaction)
		m_aiObservations.pop_front();
	const AIObservation& observed = m_aiObservations.front();
	/** @details （詳細）相手の入力や最新位置を読まず、反応遅延済みの観測差分から追撃の機会を判定する。 */
	if (observed.time>m_aiLastObservedTime)
	{
		m_aiObservedVelocity=m_aiLastObservedTime>=0.0f ?
			(observed.playerPosition-m_aiLastObservedPosition)/(observed.time-m_aiLastObservedTime) : Vector3::Zero;
		m_aiLastObservedPosition=observed.playerPosition; m_aiLastObservedTime=observed.time;
	}
	const float distance = DistanceXZ(enemyPosition, observed.playerPosition);
	const bool inEnemyTerritory = enemyPosition.x < m_activeArenaMap.Left();
	const bool canAttack = boss->CanStartSpacingAttack() &&
		!m_enemyPoke.windingUp && m_enemyPoke.recoveryTimer <= 0.0f;
	const bool canPoke = boss->IsSpacingMatchReady() &&
		m_enemyPoke.cooldownTimer <= 0.0f && !m_enemyPoke.windingUp &&
		m_enemyPoke.recoveryTimer <= 0.0f;
	const float timeToHome = inEnemyTerritory
		? (m_activeArenaMap.Left() - enemyPosition.x) /
			(std::max)(1.0f, m_spacingSettings.enemyMoveSpeed) : 0.0f;
	const bool territoryDanger = m_spacingSettings.territoryPenaltyEnabled && inEnemyTerritory &&
		(m_enemyTerritoryClock.nextDamage >= 0.0 ? m_enemyTerritoryClock.nextDamage :
            m_spacingSettings.territoryGraceSeconds) - m_enemyTerritoryTimer <=
            timeToHome + m_spacingSettings.aiTerritorySafetySeconds;
	const bool playerInEnemyTerritory = observed.playerPosition.x >
		m_activeArenaMap.Right() + 25.0f;
	/** @details （詳細）中立地帯マップでは境界を越えた時点で自陣へ戻ったとみなす。 */
	const bool neutralMap = m_activeArenaMap.map == 1;
	const bool playerRetreatedHome = observed.playerPosition.x <
		m_activeArenaMap.Left() - (neutralMap ? 0.0f : 60.0f);
	const bool playerNearNeutralResource = neutralMap &&
		(observed.resourceActive || observed.resourceTimer < 1.1f) &&
		DistanceXZ(observed.playerPosition, observed.resourcePosition) <= m_spacingSettings.attackRange * 1.5f;
	const bool resourceBlocksPoke = observed.resourceActive &&
		DistanceXZ(enemyPosition, observed.resourcePosition) <= m_spacingSettings.attackRange &&
		distance > m_spacingSettings.attackRange + 55.0f;

	/** @details （詳細）Qの脅威を遅延観測から作り、緊急回避へ渡す。 */
	const Vector3 qEnd = observed.playerPosition + observed.pokeDirection * m_spacingSettings.qRange;
	const float qHitRadius = m_spacingSettings.qWidth + EnemyHitCapsule(*boss).radius + 12.0f;

	AiUtility::Context utilityContext;
	utilityContext.playerRetreating=m_aiObservedVelocity.Dot(UnitXZ(observed.playerPosition-enemyPosition))>10.0f;
	utilityContext.style = m_spacingSettings.aiStyle;
	utilityContext.distance = distance;
	utilityContext.attackRange = m_spacingSettings.attackRange;
	utilityContext.qRange = m_spacingSettings.qRange;
	utilityContext.resourceDistance = DistanceXZ(enemyPosition, observed.resourcePosition);
	utilityContext.playerResourceDistance = DistanceXZ(observed.playerPosition, observed.resourcePosition);
	utilityContext.enemyAttackCooldown = boss->GetSpacingAttackCooldown();
	utilityContext.playerAttackCooldown = observed.playerAttackCooldown;
	utilityContext.playerPokeRecovery = observed.pokeRecovery;
	utilityContext.enemyHP = boss->GetHP();
	utilityContext.playerHP = m_player->GetHP();
	utilityContext.enemyResources = m_enemyResources;
	utilityContext.playerResources = m_playerResources;
	utilityContext.canAttack = canAttack;
	utilityContext.canPoke = canPoke;
	utilityContext.resourceActive = observed.resourceActive;
	utilityContext.resourceSoon = observed.resourceTimer < 1.1f;
	utilityContext.enemyInEnemyTerritory = inEnemyTerritory;
	utilityContext.playerInEnemyTerritory = playerInEnemyTerritory;
	utilityContext.playerRetreatedHome = playerRetreatedHome;
	utilityContext.playerAttackWindup = observed.playerAttackWindup;
	utilityContext.resourceBlocksPoke = resourceBlocksPoke;
	utilityContext.playerTargetsResource = observed.playerTargetsResource;
	utilityContext.neutralMap = neutralMap;
	utilityContext.playerNearNeutralResource = playerNearNeutralResource;
	/** @details （詳細）資源を争う相手には、資源優先AIもQで進路を牽制できる。 */
	if (neutralMap && m_spacingSettings.aiStyle == 2 && playerNearNeutralResource)
		utilityContext.resourceBlocksPoke = false;
	/** @brief （概要）観測した位置に対して実際のQ判定を使い、資源単体と両取りの進路を調べる。 */
	const Vector3 playerQDirection = UnitXZ(observed.playerPosition - enemyPosition);
	const Vector3 resourceQDirection = UnitXZ(observed.resourcePosition - enemyPosition);
	Vector3 bothQDirection = resourceQDirection;
	auto observedPlayerCapsule = PlayerHitCapsule();
	const Vector3 observationOffset = observed.playerPosition - m_player->getPos();
	observedPlayerCapsule.startpoint += observationOffset;
	observedPlayerCapsule.endpoint += observationOffset;
	const auto resourceCapsule = GM31::GE::Collision::SetBoundingCapsule(
		observed.resourcePosition, observed.resourcePosition, m_resource.GetWorldBoundingSphere().radius);
	const auto testQ = [&](const Vector3& direction, bool& hitsPlayer, float& resourceFraction)
	{
		const Vector3 start = QSpawnPosition(enemyPosition, m_spacingSettings.enemyQSpawnOffset, direction);
		const Vector3 end = start + direction * m_spacingSettings.qRange;
		float playerFraction = 0.0f;
		hitsPlayer = MatchCombat::FirstContact(start, end, m_spacingSettings.qWidth, observedPlayerCapsule, playerFraction);
		return observed.resourceActive && MatchCombat::FirstContact(start, end,
			m_spacingSettings.qWidth, resourceCapsule, resourceFraction);
	};
	bool resourceRayHitsPlayer = false, playerRayHitsPlayer = false;
	float resourceFraction = 0.0f, playerRayResourceFraction = 0.0f;
	utilityContext.qCanHitResource = testQ(resourceQDirection, resourceRayHitsPlayer, resourceFraction);
	const bool playerRayHitsResource = testQ(playerQDirection, playerRayHitsPlayer, playerRayResourceFraction);
	utilityContext.qCanHitPlayer=playerRayHitsPlayer;
	utilityContext.qCanHitBoth = (utilityContext.qCanHitResource && resourceRayHitsPlayer) ||
		(playerRayHitsResource && playerRayHitsPlayer);
	if (playerRayHitsResource && playerRayHitsPlayer)
		bothQDirection = playerQDirection;
	utilityContext.enemyMoveSpeed = m_spacingSettings.enemyMoveSpeed;
	utilityContext.playerMoveSpeed = m_spacingSettings.playerMoveSpeed;
	const auto& phases = m_spacingSettings.enemyAttackPhases;
	const float phaseTotal = (std::max)(0.001f, phases.prepare + phases.commit + phases.recovery);
	const float cycle = inEnemyTerritory ? m_spacingSettings.enemyTerritoryAttackCycle : m_spacingSettings.enemyAttackCycle;
	utilityContext.enemyReleaseSeconds=cycle*(phases.prepare+phases.commit)/phaseTotal;
	/** @details （詳細）通常攻撃は接近・待ち時間・発射準備・飛行、Qはため・飛行で取得までを見積もる。 */
	utilityContext.autoResourceSeconds = (std::max)(utilityContext.enemyAttackCooldown,
		(std::max)(0.0f, utilityContext.resourceDistance - utilityContext.attackRange) /
		(std::max)(1.0f, utilityContext.enemyMoveSpeed)) + cycle * (phases.prepare + phases.commit) / phaseTotal +
		utilityContext.resourceDistance / (std::max)(1.0f, m_spacingSettings.autoProjectileSpeed);
	utilityContext.qResourceSeconds = GetQWindupDuration() + resourceFraction * m_spacingSettings.qRange /
		(std::max)(1.0f, m_spacingSettings.qProjectileSpeed);
	utilityContext.qExposureSeconds = GetQWindupDuration() + GetQRecoveryDuration();
	/** @details （詳細）同じ観測から共通評価の診断材料を作る。診断の点数は旧AIの操作へ渡さない。 */
	AiDecisionDiagnostics::Input diagnostic;
	diagnostic.observed = utilityContext;
	diagnostic.map = m_activeArenaMap;
	diagnostic.self = enemyPosition; diagnostic.player = observed.playerPosition; diagnostic.resource = observed.resourcePosition;
	diagnostic.time = m_aiTime; diagnostic.observationAge = m_aiTime - observed.time;
	diagnostic.resourceSpawnSeconds = observed.resourceTimer;
	diagnostic.autoReleaseSeconds = cycle * (phases.prepare + phases.commit) / phaseTotal;
	const auto& playerPhases = m_spacingSettings.playerAttackPhases;
	const float playerCycle = observed.playerPosition.x > m_activeArenaMap.Right() ?
		m_spacingSettings.enemyTerritoryAttackCycle : m_spacingSettings.attackCycle;
	diagnostic.playerReleaseSeconds = playerCycle * (playerPhases.prepare + playerPhases.commit) /
		(std::max)(0.001f, playerPhases.prepare + playerPhases.commit + playerPhases.recovery);
	diagnostic.autoSpeed = m_spacingSettings.autoProjectileSpeed;
	diagnostic.qWindupSeconds = GetQWindupDuration(); diagnostic.qRecoverySeconds = GetQRecoveryDuration();
	diagnostic.qCooldownSeconds = m_enemyPoke.cooldownTimer; diagnostic.qSpeed = m_spacingSettings.qProjectileSpeed;
	diagnostic.playerQCooldownSeconds = observed.pokeCooldown; diagnostic.playerQWindupSeconds = observed.pokeWindup;
	diagnostic.playerAttackCycle = playerCycle;
	diagnostic.qReuseSeconds = m_spacingSettings.qCooldown;
	diagnostic.autoDamage = FieldCampaignState::kAttackDamage; diagnostic.qDamage = m_spacingSettings.qDamage;
	diagnostic.territoryPenaltyEnabled = m_spacingSettings.territoryPenaltyEnabled;
	diagnostic.territoryDamage = m_spacingSettings.territoryDamage;
	diagnostic.territoryGraceSeconds = m_spacingSettings.territoryGraceSeconds;
	diagnostic.territoryIntervalSeconds = static_cast<float>(m_enemyTerritoryClock.interval);
	diagnostic.qResourceFlightDistance = resourceFraction * m_spacingSettings.qRange;
	diagnostic.qBothFlightDistance = (playerRayHitsResource && playerRayHitsPlayer ? playerRayResourceFraction : resourceFraction) * m_spacingSettings.qRange;
	diagnostic.qResourceDirection = resourceQDirection; diagnostic.qBothDirection = bothQDirection;
	diagnostic.qPlayerLine = playerRayHitsPlayer;
	diagnostic.observedGeneration = observed.resourceGeneration; diagnostic.currentGeneration = m_resource.GetGeneration();
	diagnostic.currentResourceActive = !m_resource.IsDead();
	diagnostic.locked = boss->IsSpacingMatchWindup() || m_enemyPoke.windingUp || m_enemyPoke.recoveryTimer > 0;
	diagnostic.lockRemainingSeconds = boss->IsSpacingMatchWindup() ? boss->GetSpacingAttackDrawDuration() *
		(1.0f - boss->GetSpacingAttackDrawProgress()) :
		(m_enemyPoke.windingUp ? m_enemyPoke.windupTimer + GetQRecoveryDuration() : m_enemyPoke.recoveryTimer);
	diagnostic.bodyRadius = EnemyHitCapsule(*boss).radius;
	diagnostic.minZ = m_mapMinZ; diagnostic.maxZ = m_mapMaxZ;
	diagnostic.territoryDanger = territoryDanger;
	diagnostic.territorySecondsLeft = inEnemyTerritory ? static_cast<float>(
		(m_enemyTerritoryClock.nextDamage >= 0 ? m_enemyTerritoryClock.nextDamage : m_spacingSettings.territoryGraceSeconds) - m_enemyTerritoryTimer) : -1;
	/** @details （詳細）旧判断方式の緊急遷移を復元する。共通評価は後段で診断用にのみ計算する。 */
	AiStateMachine::Context aiContext;
	aiContext.territoryDanger = territoryDanger;
	aiContext.pokeThreatensEnemy = observed.pokeWindup > 0.0f && observed.pokeId != m_aiLastDodgedPoke &&
		SegmentDistanceXZ(enemyPosition, observed.playerPosition, qEnd) < qHitRadius;
	diagnostic.qThreat = aiContext.pokeThreatensEnemy;
	AiStateMachine::Decision transition = m_aiStateMachine.Evaluate(aiContext, m_aiStateMachine.GetState());
	/** @details （詳細）資源が消失した攻撃前だけ中止し、確定済みの攻撃と矢の世代判定は保護する。 */
	if (boss->IsSpacingAttackPreparing() && boss->IsSpacingResourceWindup() &&
		(m_resource.IsDead() || boss->GetResourceAttackGeneration() != m_resource.GetGeneration()))
		boss->CancelSpacingAttackPreparation();
	// UIへは「何を選んだか」と「緊急判断か点数比較か」を表示する。
	const auto reasonFor = [&observed](AiStateMachine::RuleId rule, MatchIntent state) -> const char*
	{
		using Rule = AiStateMachine::RuleId;
		if (rule == Rule::QThreat)
			return UiUtf8(u8"Qの進路・壁・陣地・通常攻撃射程を見て回避する");
		if (rule == Rule::TerritoryDanger)
			return UiUtf8(u8"敵陣の滞在ダメージが迫り、自陣へ戻る");
		switch (state)
		{
		case MatchIntent::Attack: return UiUtf8(u8"点数比較でプレイヤーへの攻撃を選択");
		case MatchIntent::Retreat: return UiUtf8(u8"点数比較で距離を取る行動を選択");
		case MatchIntent::Resource: return observed.resourceActive
			? UiUtf8(u8"点数比較で資源の取得を選択")
			: UiUtf8(u8"点数比較で資源出現位置の確保を選択");
		case MatchIntent::Poke: return UiUtf8(u8"点数比較でQの牽制を選択");
		case MatchIntent::ContestResource: return UiUtf8(u8"点数比較で資源付近の妨害位置を選択");
		default: return UiUtf8(u8"点数比較で自陣の防衛を選択");
		}
	};

	// 発射までの動作中は狙いを変えず、予告された方向と実際の攻撃を一致させる。
	if (boss->IsSpacingMatchWindup() || m_enemyPoke.windingUp ||
		m_enemyPoke.recoveryTimer > 0.0f)
	{
		boss->SetPrototypePlan(m_aiDestination, false);
		CaptureAiDiagnostics(diagnostic, UiUtf8(u8"動作固定中"), false);
		return;
	}
	if (territoryDanger) m_aiIntentRemaining = 0.0f;
	// Qの予告線に当たりそうなら、通常の行動判断より先に横へ避ける。
	// 左右の候補のうち、線から離れる方を選ぶ。
	if (transition.rule == AiStateMachine::RuleId::QThreat)
	{
		const Vector3 end = qEnd;
		const float hitRadius = qHitRadius;
		m_aiLastDodgedPoke = observed.pokeId;
            // Evaluate reachable candidates, not just distance from the Q line.
            // Q avoidance is the primary cost; territory/AA/wall proximity break safe ties.
            const float bodyRadius = EnemyHitCapsule(*boss).radius;
            Vector3 best = enemyPosition;
            float bestCost = FLT_MAX;
            const auto consider = [&](const Vector3& candidate)
            {
                if (candidate.x < m_mapMinX + bodyRadius || candidate.x > m_mapMaxX - bodyRadius ||
                    candidate.z < m_mapMinZ + bodyRadius || candidate.z > m_mapMaxZ - bodyRadius ||
                    !m_navigationGrid.IsLineWalkable(enemyPosition, candidate, bodyRadius)) return;
                const float travel = DistanceXZ(enemyPosition, candidate);
                const float seconds = travel / (std::max)(1.0f, m_spacingSettings.enemyMoveSpeed);
                const Vector3 reachable = enemyPosition + (candidate - enemyPosition) *
                    (std::min)(1.0f, (observed.pokeWindup + distance /
                        (std::max)(1.0f, m_spacingSettings.qProjectileSpeed)) / (std::max)(0.001f, seconds));
                const float clearance = SegmentDistanceXZ(reachable, observed.playerPosition, end);
                float cost = (std::max)(0.0f, hitRadius - clearance) * 1000.0f + travel * 0.1f;
                if (candidate.x < m_activeArenaMap.Left())
                {
                    const float depth = m_activeArenaMap.Left() - candidate.x;
                    cost += m_spacingSettings.aiDodgeTerritoryPenalty * (1.0f + depth / 100.0f);
                    if (territoryDanger) cost += 10000.0f;
                }
                const float attackDepth = (std::max)(0.0f,
                    m_spacingSettings.attackRange - DistanceXZ(candidate, observed.playerPosition));
                cost += m_spacingSettings.aiDodgeAttackPenalty * attackDepth /
                    (std::max)(1.0f, m_spacingSettings.attackRange);
                // Prefer some room to move again after the dodge.
                if (!m_navigationGrid.IsWalkable(candidate, bodyRadius + 10.0f)) cost += 50.0f;
                if (cost < bestCost) { bestCost = cost; best = candidate; }
            };
            consider(enemyPosition);
            for (int i = 0; i < 16; ++i)
            {
                const float angle = 2.0f * PI * i / 16.0f;
                const Vector3 direction(std::cos(angle), 0, std::sin(angle));
                consider(enemyPosition + direction * m_spacingSettings.aiDodgeDistance);
                consider(enemyPosition + direction * (m_spacingSettings.aiDodgeDistance * 0.5f));
            }
            m_aiDestination = best;
			m_aiStateMachine.SetState(MatchIntent::Dodge);
			m_aiIntentRemaining = (std::max)(0.5f,
				observed.pokeWindup + m_spacingSettings.aiReaction - 0.2f);
			m_aiReason = reasonFor(transition.rule, transition.state);
			boss->SetPrototypePlan(m_aiDestination, false);
			CaptureAiDiagnostics(diagnostic, UiUtf8(u8"緊急Q回避"), false);
			return;
	}
	if (m_aiStateMachine.GetState() == MatchIntent::Dodge && observed.pokeRecovery > 0.0f)
		m_aiIntentRemaining = 0.0f;
	const bool diagnosticReevaluated = m_aiIntentRemaining <= 0.0f && !territoryDanger;
	// 判断維持中は目的地を固定する。回避後や敵陣の危険時だけ早く再判断する。
	if (m_aiIntentRemaining <= 0.0f)
	{
		if (!territoryDanger)
		{
			// 緊急条件がない時だけ、通常行動を点数で比較する。
			const int aiStyle = std::clamp(m_spacingSettings.aiStyle, 0, 3);
			const AiUtility::Weights& weights = m_spacingSettings.aiUtilityWeights[aiStyle];
			m_aiUtilityResult = behaviorEnabled ?
				AiUtility::EvaluateBehavior(utilityContext,m_aiStateMachine.GetState(),m_spacingSettings.aiBehaviors[behaviorType]) :
				AiUtility::Evaluate(utilityContext, m_aiStateMachine.GetState(), weights);
			if (!behaviorEnabled && aiStyle == 3)
			{
				AiTacticalEvaluator::Context tactical;
				tactical.enemyMoveSpeed = m_spacingSettings.enemyMoveSpeed;
				tactical.playerMoveSpeed = m_spacingSettings.playerMoveSpeed;
				tactical.projectileSpeed = m_spacingSettings.autoProjectileSpeed;
				tactical.enemyPrepareSeconds = m_spacingSettings.enemyAttackCycle * m_spacingSettings.enemyAttackPhases.prepare;
				tactical.playerPrepareSeconds = m_spacingSettings.attackCycle * m_spacingSettings.playerAttackPhases.prepare;
				tactical.playerTargetsResource = observed.playerTargetsResource;
				tactical.territoryPenaltyEnabled = m_spacingSettings.territoryPenaltyEnabled;
				AiTacticalEvaluator::Apply(utilityContext, tactical, m_aiUtilityResult, weights);
			}
			m_aiUtilityHasResult = true;
			transition = m_aiStateMachine.Evaluate(aiContext, m_aiUtilityResult.choice);
		}
		m_aiStateMachine.SetState(transition.state);
		m_aiReason = reasonFor(transition.rule, transition.state);
		if (transition.startPoke)
		{
			// 射程外からの牽制は通常攻撃とは別の行動。方向をここで固定して予告する。
			m_enemyPoke.windingUp = true;
            m_enemyPoke.activeRecovery = GetQRecoveryDuration();
            m_enemyPoke.releaseOffset = dt;
			++m_enemyPoke.castId;
			m_enemyPoke.windupTimer = GetQWindupDuration();
			m_enemyPoke.releaseTiming = std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f);
			m_enemyPoke.windupDuration = m_enemyPoke.windupTimer;
			m_enemyPoke.cooldownTimer = (std::max)(0.0f, m_spacingSettings.qCooldown);
			/** @details （詳細）Q開始時の周期を固定し、設定変更中も円の進行率が飛ばないようにする。 */
			m_enemyPoke.cooldownDuration=m_enemyPoke.cooldownTimer;
			/** @details （詳細）採点した狙いをそのまま予告・発射へ渡し、ため中は変更しない。 */
			m_enemyPoke.direction = m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Both ? bothQDirection :
				(m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Resource ? resourceQDirection : playerQDirection);
			m_aiReason = m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Both ? UiUtf8(u8"Qで相手と資源の両取りを狙う") :
				(m_aiUtilityResult.pokeAim == AiUtility::PokeAim::Resource ? UiUtf8(u8"通常攻撃との到達時間と危険を比較し、Qで資源を狙う") :
				 UiUtf8(u8"Qでプレイヤーを牽制する"));
			m_enemyPoke.start = QSpawnPosition(enemyPosition, m_spacingSettings.enemyQSpawnOffset, m_enemyPoke.direction);
			// Also set this at cast start for instant Qs with no animation phase.
			SRT enemyTransform = boss->getSRT();
			enemyTransform.rot.y = std::atan2(-m_enemyPoke.direction.x, -m_enemyPoke.direction.z);
			boss->setSRT(enemyTransform);
			m_aiIntentRemaining = m_enemyPoke.windupDuration;
			m_aiDestination = enemyPosition;
			boss->SetPrototypePlan(enemyPosition, false);
			CaptureAiDiagnostics(diagnostic, UiUtf8(u8"通常判断：Q開始"), true);
			return;
		}
		// 標準AIの間隔は維持し、追加した2タイプだけ判断時刻を少しずらす。
		const float timingVariation = behaviorEnabled || m_spacingSettings.aiStyle == 0 ? 1.0f :
			0.88f + 0.24f * (0.5f + 0.5f *
				std::sin(m_aiTime * 2.37f + static_cast<float>(m_spacingSettings.aiStyle)));
		m_aiIntentRemaining = (std::max)(0.0f, m_spacingSettings.aiCommitment * timingVariation);
		/** @details （詳細）六項目の個性では射程境界の変化を短い間隔で見直す。確定済みの動作は前段で保護する。 */
		if (behaviorEnabled) m_aiIntentRemaining=(std::min)(m_aiIntentRemaining,0.20f);
		const Vector3 away = UnitXZ(enemyPosition - observed.playerPosition);
		/** @details （詳細）相手の攻撃が使える間は射程の外へ、待ち時間中は資源に近い位置へ動く。 */
		const bool playerThreatReady = observed.playerAttackCooldown <= 0.12f;
		if (m_aiStateMachine.GetState() == MatchIntent::Retreat)
		{
			m_aiDestination = enemyPosition + away * m_spacingSettings.aiRetreatDistance;
			m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 55.0f,
				m_aiDestination.x);
			if (territoryDanger)
			{
				m_aiDestination.x = m_activeArenaMap.Left() + 55.0f;
				m_aiDestination.z = enemyPosition.z;
			}
			if (boss->GetSpacingAttackCooldown() > 0.0f)
				m_aiIntentRemaining = (std::min)(m_aiIntentRemaining, boss->GetSpacingAttackCooldown());
		}
		else if (m_aiStateMachine.GetState() == MatchIntent::Resource)
		{
			// 資源の中心ではなく射程内で止まる位置を目標にする。
			m_aiDestination = observed.resourcePosition +
				UnitXZ(enemyPosition - observed.resourcePosition) *
				(m_spacingSettings.attackRange * 0.68f);
			m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 25.0f,
				m_aiDestination.x);
		}
		else if (m_aiStateMachine.GetState() == MatchIntent::ContestResource)
		{
			/** @brief （概要）資源と取得を狙う相手の間に出て、攻撃できる位置を取る。 */
			m_aiDestination = observed.resourcePosition +
				UnitXZ(observed.playerPosition - observed.resourcePosition) * (m_spacingSettings.attackRange * 0.40f);
			if (m_spacingSettings.territoryPenaltyEnabled)
				m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 25.0f,
					m_aiDestination.x);
		}
		else
		{
			if (behaviorEnabled)
			{
				/** @details （詳細）遠い相手は追わず資源を撃てる位置へ戻る。接近中の相手には射程外で構え、反撃は攻撃状態で踏み込む。 */
				if(m_aiStateMachine.GetState()==MatchIntent::Defend)
				{
					if(distance>m_spacingSettings.attackRange+55.0f)
						m_aiDestination=observed.resourcePosition+UnitXZ(enemyPosition-observed.resourcePosition)*(m_spacingSettings.attackRange*0.85f);
					else
						m_aiDestination=observed.playerPosition+away*(m_spacingSettings.attackRange+16.0f);
					m_aiDestination.x=std::clamp(m_aiDestination.x,m_activeArenaMap.Left()+10.0f,m_mapMaxX-10.0f);
					m_aiDestination.z=std::clamp(m_aiDestination.z,m_mapMinZ+10.0f,m_mapMaxZ-10.0f);
				}
				else m_aiDestination=observed.playerPosition+away*(m_spacingSettings.attackRange-12.0f);
			}
			else
			{
			const float spacing = m_aiStateMachine.GetState() == MatchIntent::Defend && canPoke &&
				distance > m_spacingSettings.attackRange + 20.0f
				? (std::min)(m_spacingSettings.qRange - 40.0f,
					m_spacingSettings.attackRange + 60.0f)
				: m_spacingSettings.attackRange - 16.0f;
			m_aiDestination = observed.playerPosition + away * spacing;
			if (m_aiStateMachine.GetState() == MatchIntent::Defend)
				m_aiDestination.x = (std::max)(m_activeArenaMap.Left() + 25.0f,
					m_aiDestination.x);
			}
		}
		if (!behaviorEnabled && neutralMap && !territoryDanger &&
			(m_aiStateMachine.GetState() == MatchIntent::Defend ||
			 m_aiStateMachine.GetState() == MatchIntent::ContestResource ||
			 m_aiStateMachine.GetState() == MatchIntent::Resource))
		{
			/** @details （詳細）資源と相手を両方見ながら中立地帯内の目的地を決める。 */
			if ((observed.resourceActive || observed.resourceTimer < 1.1f) && !inEnemyTerritory)
			{
				const float standOff = m_spacingSettings.attackRange * 0.75f;
				m_aiDestination = observed.resourcePosition + UnitXZ(enemyPosition - observed.resourcePosition) * standOff;
				if (playerThreatReady && DistanceXZ(m_aiDestination, observed.playerPosition) < m_spacingSettings.attackRange + 15.0f)
					m_aiDestination = observed.playerPosition + UnitXZ(m_aiDestination - observed.playerPosition) *
						(m_spacingSettings.attackRange + 15.0f);
				m_aiDestination.x = std::clamp(m_aiDestination.x, m_activeArenaMap.Left() + 5.0f, m_mapMaxX - 10.0f);
				m_aiDestination.z = std::clamp(m_aiDestination.z, m_mapMinZ + 10.0f, m_mapMaxZ - 10.0f);
			}
		}
	}
	const bool attackPlayer = m_aiStateMachine.GetState() == MatchIntent::Attack ||
		(m_aiStateMachine.GetState() == MatchIntent::ContestResource && distance <= m_spacingSettings.attackRange + 10.0f) ||
		(m_aiStateMachine.GetState() == MatchIntent::Defend && !inEnemyTerritory &&
		 (!behaviorEnabled || AiUtility::CanCounter(utilityContext) || distance<m_spacingSettings.attackRange*0.65f));
	// 行動の意図と攻撃許可を渡し、移動・射程・発射はBoss側で処理する。
	boss->SetPrototypePlan(m_aiDestination, attackPlayer);
	CaptureAiDiagnostics(diagnostic, territoryDanger ? UiUtf8(u8"陣地から緊急帰還") :
		(diagnosticReevaluated ? UiUtf8(u8"通常判断：採点") : UiUtf8(u8"判断維持中")), diagnosticReevaluated);
}

AiDecisionDiagnostics::Candidates BattleScene::BuildAiCandidates(const AiDecisionDiagnostics::Input& input)
{
	auto candidates = AiDecisionDiagnostics::Build(input);
	for (auto& candidate : candidates)
	{
		if ((candidate.destination - input.self).LengthSquared() < 0.01f) continue;
		candidate.goalWalkable = m_navigationGrid.IsWalkable(candidate.destination, input.bodyRadius);
		candidate.directPath = m_navigationGrid.IsLineWalkable(input.self, candidate.destination, input.bodyRadius);
		if (!candidate.goalWalkable)
		{
			candidate.status = AiDecisionDiagnostics::Status::Rejected;
			candidate.reasons |= AiDecisionDiagnostics::InvalidGoal;
		}
	}
	return candidates;
}

void BattleScene::CaptureAiDiagnostics(const AiDecisionDiagnostics::Input& input, const char* phase, bool evaluated)
{
	/** @details （詳細）通常判断は毎回記録し、維持中の記録は0.2秒間隔に抑える。 */
	if (!evaluated && !m_aiDiagnosticHistory.empty() && m_aiDiagnosticHistory.back().phase == phase &&
		input.time - m_aiDiagnosticHistory.back().input.time < 0.2f) return;
	AiDiagnosticFrame frame;
	frame.input = input;
	frame.candidates = BuildAiCandidates(input);
	frame.situation = AiSituationEvaluator::Evaluate(input, frame.candidates);
	/** @details （詳細）採点した時刻の旧AI結果だけを固定し、判断維持中の古い点数を新しい入力の結果と誤認しない。 */
	frame.legacyScoresCurrent = evaluated && m_aiUtilityHasResult;
	if (frame.legacyScoresCurrent) frame.legacyScores = m_aiUtilityResult;
	frame.actualState = m_aiStateMachine.GetState();
	frame.actualDestination = m_aiDestination;
	frame.phase = phase; frame.reason = m_aiReason;
	m_aiDiagnosticHistory.push_back(std::move(frame));
	if (m_aiDiagnosticHistory.size() > 64)
	{
		m_aiDiagnosticHistory.pop_front();
		if (m_aiDiagnosticHistoryIndex > 0) --m_aiDiagnosticHistoryIndex;
	}
}

void BattleScene::DrawAiDiagnostics()
{
	if (!ImGui::TreeNode(UiUtf8(u8"AI判断診断（工程1～5）"))) return;
	ImGui::TextWrapped(UiUtf8(u8"実際の行動は4種類の旧判断方式です。以下の共通評価は参考表示で、操作には使いません。両者の点数は尺度が異なります。"));
	const char* sources[] = { UiUtf8(u8"実際の判断記録"), UiUtf8(u8"固定例：通常攻撃は届かずQは届く"),
		UiUtf8(u8"固定例：通常攻撃で安全に取得"), UiUtf8(u8"固定例：相手と資源が一直線"),
		UiUtf8(u8"固定例：HP1で反撃の危険"), UiUtf8(u8"固定例：あと資源1個で勝利") };
	ImGui::Combo(UiUtf8(u8"診断の入力"), &m_aiDiagnosticScenario, sources, IM_ARRAYSIZE(sources));
	AiDiagnosticFrame synthetic;
	const AiDiagnosticFrame* displayed = nullptr;
	if (m_aiDiagnosticScenario == 0 && !m_aiDiagnosticHistory.empty())
	{
		if (ImGui::Button(UiUtf8(u8"最新の記録を追う"))) m_aiDiagnosticHistoryIndex = -1;
		int index = m_aiDiagnosticHistoryIndex < 0 ? static_cast<int>(m_aiDiagnosticHistory.size()) - 1 : m_aiDiagnosticHistoryIndex;
		if (ImGui::SliderInt(UiUtf8(u8"過去の記録（最大64件）"), &index, 0, static_cast<int>(m_aiDiagnosticHistory.size()) - 1))
		{
			m_aiDiagnosticHistoryIndex = index;
			m_aiDiagnosticViewed = m_aiDiagnosticHistory[index];
		}
		displayed = m_aiDiagnosticHistoryIndex < 0 ? &m_aiDiagnosticHistory.back() : &m_aiDiagnosticViewed;
		ImGui::TextUnformatted(m_aiDiagnosticHistoryIndex < 0 ? UiUtf8(u8"表示：最新を追跡") : UiUtf8(u8"表示：過去の一件を固定（ゲームは進行します）"));
	}
	else if (m_aiDiagnosticScenario > 0)
	{
		synthetic.input = AiDecisionDiagnostics::Scenario(m_aiDiagnosticScenario - 1);
		synthetic.synthetic = true;
		auto& in = synthetic.input;
		in.observed.style = std::clamp(m_spacingSettings.aiStyle, 0, 3);
		synthetic.candidates = AiDecisionDiagnostics::Build(in);
		synthetic.situation = AiSituationEvaluator::Evaluate(in, synthetic.candidates);
		synthetic.phase = UiUtf8(u8"固定入力の共通評価（操作は実行していない）");
		synthetic.reason = UiUtf8(u8"固定例の位置・時間・射線はテスト用入力です。実際のマップや設定を変更しません。");
		displayed = &synthetic;
	}
	if (displayed && ImGui::Button(UiUtf8(u8"表示中の一件を比較基準として固定")))
	{ m_aiDiagnosticPinned = *displayed; m_aiDiagnosticHasPinned = true; }
	const auto stateName = [](MatchIntent state)
	{
		switch (state)
		{
		case MatchIntent::Attack: return UiUtf8(u8"攻撃"); case MatchIntent::Resource: return UiUtf8(u8"通常攻撃で資源取得／出現待ち");
		case MatchIntent::Poke: return UiUtf8(u8"Q"); case MatchIntent::Retreat: return UiUtf8(u8"撤退");
		case MatchIntent::ContestResource: return UiUtf8(u8"資源妨害"); case MatchIntent::Dodge: return UiUtf8(u8"回避");
		default: return UiUtf8(u8"防衛");
		}
	};
	const auto draw = [&](const AiDiagnosticFrame& frame)
	{
		using namespace AiDecisionDiagnostics;
		const auto& in = frame.input; const auto& u = in.observed;
		ImGui::Text(UiUtf8(u8"時刻 %.2f秒 / %s"), in.time, frame.phase.c_str());
		if (frame.synthetic) ImGui::TextUnformatted(UiUtf8(u8"固定例：参考評価のみ（ゲームは操作していません）"));
		else ImGui::Text(UiUtf8(u8"実際の旧AIの状態: %s / 目的地 (%.1f, %.1f)"),
			stateName(frame.actualState), frame.actualDestination.x, frame.actualDestination.z);
		ImGui::TextWrapped("%s", frame.reason.c_str());
		if (frame.legacyScoresCurrent && ImGui::TreeNode(UiUtf8(u8"実際に使った旧AIの点数")))
		{
			for (const auto& score : frame.legacyScores.scores)
			{
				if (score.available)
					ImGui::Text(UiUtf8(u8"%s: %.3f / 戦術補正 %+.3f%s"), stateName(score.state), score.value, score.tacticalAdjustment,
						score.state == frame.legacyScores.choice ? UiUtf8(u8" ← 旧AIが採点で選択") : "");
				else ImGui::Text(UiUtf8(u8"%s: 旧AIでは候補外"), stateName(score.state));
			}
			ImGui::TreePop();
		}
		else if (!frame.synthetic && !frame.legacyScoresCurrent)
			ImGui::TextUnformatted(UiUtf8(u8"この記録では旧AIの再採点を行っていません。"));
		if (ImGui::TreeNodeEx(UiUtf8(u8"判断材料"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::Text(UiUtf8(u8"観測の古さ %.2f秒 / HP 自分%d 相手%d / 資源数 自分%d 相手%d"), in.observationAge, u.enemyHP, u.playerHP, u.enemyResources, u.playerResources);
			ImGui::Text(UiUtf8(u8"位置XZ: 自分(%.1f, %.1f) 相手(%.1f, %.1f) 資源(%.1f, %.1f)"), in.self.x, in.self.z, in.player.x, in.player.z, in.resource.x, in.resource.z);
			ImGui::Text(UiUtf8(u8"通常射程 %.1f / Q射程 %.1f / 距離 相手%.1f 資源%.1f 相手から資源%.1f"), u.attackRange, u.qRange, u.distance, u.resourceDistance, u.playerResourceDistance);
			ImGui::Text(UiUtf8(u8"通常攻撃待ち 自分%.2f 相手%.2f / Q待ち %.2f / 動作固定 %d"), u.enemyAttackCooldown, u.playerAttackCooldown, in.qCooldownSeconds, in.locked);
			ImGui::Text(UiUtf8(u8"相手Q: 待ち%.2f ため残り%.2f 硬直残り%.2f / 相手が資源を攻撃対象にしている%d"), in.playerQCooldownSeconds, in.playerQWindupSeconds, u.playerPokeRecovery, u.playerTargetsResource);
			ImGui::Text(UiUtf8(u8"通常発射まで %.2f秒 / Qため %.2f秒・硬直 %.2f秒 / Q資源射線%d 両取り射線%d"), in.autoReleaseSeconds, in.qWindupSeconds, in.qRecoverySeconds, u.qCanHitResource, u.qCanHitBoth);
			ImGui::Text(UiUtf8(u8"通常ダメージ%d Qダメージ%d / Q再使用設定%.2f秒 / 相手の攻撃周期%.2f秒"), in.autoDamage, in.qDamage, in.qReuseSeconds, in.playerAttackCycle);
			ImGui::Text(UiUtf8(u8"資源 出現中%d 出現まで%.2f秒 / 識別番号 観測%d 現在%d / 現在有効%d"), u.resourceActive, in.resourceSpawnSeconds, in.observedGeneration, in.currentGeneration, in.currentResourceActive);
			ImGui::Text(UiUtf8(u8"マップ%d 境界 %.1f / %.1f / 次の陣地ダメージ %.2f秒（-1は危険陣地外） / 帰還危険%d Q脅威%d"), in.map.map, in.map.Left(), in.map.Right(), in.territorySecondsLeft, in.territoryDanger, in.qThreat);
			ImGui::TreePop();
		}
		if (ImGui::TreeNodeEx(UiUtf8(u8"工程4：個性倍率なしの共通評価"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::TextWrapped(UiUtf8(u8"評価点＝利益－危険－時間－Q消費。1HPを1点、資源を1.2点、勝利を追加6点として共通評価します。"));
			if (frame.situation.bestIndex >= 0)
			{
				const auto& candidate = frame.candidates[frame.situation.bestIndex];
				ImGui::Text(UiUtf8(u8"この観測での共通評価最高点: %s / %s"), Name(candidate.action),
					UiUtf8(u8"参考のみ・未実行"));
				if (candidate.status == Status::Waiting) ImGui::TextUnformatted(UiUtf8(u8"この候補には移動または待機が必要です。今すぐの発射指示ではありません。"));
			}
			else ImGui::TextUnformatted(UiUtf8(u8"共通評価の参考候補なし（成立する候補がない／入力が不正）"));
			if (frame.situation.emergency) ImGui::TextWrapped(UiUtf8(u8"緊急帰還またはQ回避が必要です。下の通常評価だけでは行動を決めません。"));
			if (ImGui::BeginTable("commonSituation", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
			{
				ImGui::TableSetupColumn(UiUtf8(u8"候補"), ImGuiTableColumnFlags_WidthStretch, 3);
				ImGui::TableSetupColumn(UiUtf8(u8"利益")); ImGui::TableSetupColumn(UiUtf8(u8"危険"));
				ImGui::TableSetupColumn(UiUtf8(u8"時間")); ImGui::TableSetupColumn(UiUtf8(u8"Q消費"));
				ImGui::TableSetupColumn(UiUtf8(u8"評価点")); ImGui::TableHeadersRow();
				for (std::size_t i = 0; i < frame.candidates.size(); ++i)
				{
					const auto& score = frame.situation.scores[i];
					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0);
					ImGui::TextWrapped("%s%s", Name(frame.candidates[i].action), static_cast<int>(i) == frame.situation.bestIndex ? " *" : "");
					if (!score.eligible)
					{
						ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(UiUtf8(u8"採点対象外"));
						continue;
					}
					const float values[] = { score.benefit, score.risk, score.timeCost, score.qCost, score.total };
					for (int col = 0; col < 5; ++col)
					{ ImGui::TableSetColumnIndex(col + 1); ImGui::Text("%.3f", values[col]); }
				}
				ImGui::EndTable();
			}
			ImGui::TextWrapped(UiUtf8(u8"各候補を下で展開すると内訳を確認できます。取得見込み・命中見込みは簡易指標で、実測した確率ではありません。相手の飛行中の弾、迂回、Q回避後の将来は未評価です。"));
			ImGui::TreePop();
		}
		ImGui::TextWrapped(UiUtf8(u8"新候補は物理条件だけで整理します。危険は警告として残し、性格や点数では除外しません。時間は直線移動・静止した観測対象での見積もりです。候補外の時間は参考値です。"));
		for (const auto& c : frame.candidates)
		{
			ImGui::PushID(static_cast<int>(c.action));
			const char* status = c.status == Status::Rejected ? UiUtf8(u8"候補外") : c.status == Status::Waiting ? UiUtf8(u8"移動・待機が必要") : UiUtf8(u8"開始可能");
			if (ImGui::TreeNode("candidate", "%s: %s / %.2fs", Name(c.action), status, c.completionSeconds))
			{
				ImGui::Text(UiUtf8(u8"対象: %s / 資源ID%d / 仮目的地(%.1f, %.1f) / 射撃方向(%.2f, %.2f)"), c.bothTargets ? UiUtf8(u8"相手＋資源") : c.resourceTarget ? UiUtf8(u8"資源") : c.action == Action::Retreat ? UiUtf8(u8"安全な位置") : UiUtf8(u8"相手"), c.resourceGeneration, c.destination.x, c.destination.z, c.direction.x, c.direction.z);
				ImGui::Text(UiUtf8(u8"移動%.2f 待ち%.2f 発射準備%.2f 飛行%.2f / 完了見込み%.2f秒"), c.approachSeconds, c.waitSeconds, c.releaseSeconds, c.flightSeconds, c.completionSeconds);
				const auto& score = frame.situation.scores[static_cast<std::size_t>(c.action)];
				if (score.eligible)
				{
					ImGui::Text(UiUtf8(u8"利益: 資源%.3f ダメージ%.3f 位置%.3f 勝利%.3f / 合計%.3f"), score.resourceBenefit, score.damageBenefit, score.positionBenefit, score.victoryBenefit, score.benefit);
					ImGui::Text(UiUtf8(u8"危険: 反撃%.3f 陣地%.3f 死亡%.3f 経路不明%.3f / 合計%.3f"), score.retaliationRisk, score.territoryRisk, score.deathRisk, score.pathRisk, score.risk);
					ImGui::Text(UiUtf8(u8"時間コスト%.3f Q消費%.3f / 評価点%.3f / 予測HP損失%.2f"), score.timeCost, score.qCost, score.total, score.expectedDamageTaken);
					if (c.action == Action::AutoResource || c.action == Action::ApproachResource || c.action == Action::QResource || c.action == Action::QBoth)
						ImGui::Text(UiUtf8(u8"資源取得見込み %.2f / 相手の最短取得見積もり %.2f秒"), score.resourceChance, score.playerResourceSeconds);
					if (score.raceDisadvantage) ImGui::TextUnformatted(UiUtf8(u8"注意: 相手の取得が先になる見積もり"));
					if (score.lethalRisk) ImGui::TextUnformatted(UiUtf8(u8"注意: 予測HP損失が残りHP以上"));
				}
				else ImGui::TextUnformatted(UiUtf8(u8"共通評価の採点対象外。成立条件と入力の有効性を確認してください。"));
				for (unsigned bit = 1; bit <= Dead; bit <<= 1)
					if (c.reasons & bit) ImGui::BulletText("%s", ReasonText(static_cast<Reason>(bit)));
				if (c.reasons == None) ImGui::TextUnformatted(UiUtf8(u8"候補条件を満たす"));
				if (c.retaliationRisk) ImGui::TextUnformatted(UiUtf8(u8"警告: 行動中に相手が通常攻撃で反撃できる見込み"));
				if (!c.directPath) ImGui::TextUnformatted(UiUtf8(u8"警告: 直線経路不可。迂回経路と迂回時間は未評価"));
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	};
	if (displayed) { ImGui::PushID("live"); draw(*displayed); ImGui::PopID(); }
	else ImGui::TextUnformatted(UiUtf8(u8"試合開始後に旧判断方式の判断記録を表示します。固定例は開始前でも確認できます。"));
	if (m_aiDiagnosticHasPinned && ImGui::TreeNode(UiUtf8(u8"固定した比較基準（再戦しても保持）")))
	{ ImGui::PushID("pinned"); draw(m_aiDiagnosticPinned); ImGui::PopID(); ImGui::TreePop(); }
	ImGui::TreePop();
}

void BattleScene::UpdateSpacingMatch(float dt)
{
	if (!m_player) return;
	const float step = (std::max)(0.0f, dt);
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
	m_player->SetSpacingMaxHP(m_spacingSettings.hp);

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
		boss->SetSpacingAttackInterval(boss->getPos().x < m_activeArenaMap.Left()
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

void BattleScene::DrawPlayerQAimTelegraph()
{
	if (!m_matchStarted || m_spacingMatchEnded) return;
	if (!m_qAimReady)
	{
		// Keep aiming readable if the optional texture cannot be loaded.
		SetLineWidth(m_spacingSettings.qWidth * 2.0f);
		LineDrawerDraw(m_spacingSettings.qRange, m_playerPoke.start,
			m_playerPoke.direction, Color(0.38f, 0.82f, 1.0f, m_spacingSettings.qAimOpacity*0.615f));
		SetLineWidth(3.0f);
		return;
	}

	// qWidth is the radius used by SetBoundingCapsule for the flying Q.
	// Scaling local X from -1 to +1 gives the same 2 * qWidth diameter.
	const Vector3& direction = m_playerPoke.direction;
	const float yaw = std::atan2(direction.x, direction.z);
	const float groundY = m_floorCollision.GetGroundHeight(
		m_playerPoke.start.x, m_playerPoke.start.z) + 8.0f;
	Matrix4x4 world =
		Matrix4x4::CreateScale(m_spacingSettings.qWidth, 1.0f, m_spacingSettings.qRange) *
		Matrix4x4::CreateRotationY(yaw) *
		Matrix4x4::CreateTranslation(m_playerPoke.start.x, groundY, m_playerPoke.start.z);
	Renderer::SetWorldMatrix(&world);
	// Aiming is UI: keep it visible even where the visual map sits above the
	// collision mesh. Characters are drawn afterwards and remain in front.
	Renderer::SetDepthEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);
	Renderer::SetCullMode(D3D11_CULL_NONE);
	Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	ShaderManager::Get<CShader>("QAimTelegraphShader")->SetGPU();
	m_qAimVertices.SetGPU();
	m_qAimIndices.SetGPU();
	/** @details （詳細）本体の濃さだけを描画時に反映し、内側の光の濃さとは独立させる。 */
	m_qAimMaterial.SetDiffuse(Color(1,1,1,m_spacingSettings.qAimOpacity)); m_qAimMaterial.Update();
	m_qAimMaterial.SetGPU();
	m_qAimTexture.SetGPU();
	Renderer::GetDeviceContext()->DrawIndexed(4, 0, 0);
	if(m_qAimFlowReady)
	{
		/** @details （詳細）光は根元5%から先端手前まで内側を移動し、周期の前後で薄く消す。
		 * 外枠や矢じりは動かさず、表示射程・攻撃判定・予告方向は変更しない。 */
		const float travel=0.05f+0.70f*m_qAimFlowPhase;
		const Vector3 start=m_playerPoke.start+direction*(m_spacingSettings.qRange*travel);
		Matrix4x4 flowWorld=Matrix4x4::CreateScale(m_spacingSettings.qWidth*0.24f,1.0f,m_spacingSettings.qRange*0.22f)*
			Matrix4x4::CreateRotationY(yaw)*Matrix4x4::CreateTranslation(start.x,groundY,start.z);
		Renderer::SetWorldMatrix(&flowWorld);
		m_qAimFlowVertices.SetGPU(); m_qAimFlowTexture.SetGPU();
		m_qAimMaterial.SetDiffuse(Color(1,1,1,m_spacingSettings.qAimFlowOpacity*std::sin(PI*m_qAimFlowPhase)));
		m_qAimMaterial.Update(); m_qAimMaterial.SetGPU();
		Renderer::GetDeviceContext()->DrawIndexed(4,0,0);
		m_qAimMaterial.SetDiffuse(Color(1,1,1,1)); m_qAimMaterial.Update();
	}
	/** @details （詳細）光画像が未読込の場合も共用マテリアルの不透明度を白へ戻す。 */
	m_qAimMaterial.SetDiffuse(Color(1,1,1,1)); m_qAimMaterial.Update();
	Renderer::SetCullMode(D3D11_CULL_BACK);
	Renderer::SetDepthEnable(true);
}

/** @brief （概要）両者の射程輪郭を画像で描き、操作時と危険な距離だけを強調する。
 * @details （詳細）画像の円周は中心から画像半幅の約0.79倍にあるため、表示倍率で実際の射程に合わせる。
 * 床の後、キャラクターの前に描くことで、画像が人物に重ならないようにする。 */
void BattleScene::DrawAttackRanges()
{
	if (!m_matchStarted || m_spacingMatchEnded || !m_player || m_player->IsDead()) return;
	constexpr float imageRadius=0.79f;
	const auto ground=[this](const Vector3& p) { return Vector3(p.x,m_floorCollision.GetGroundHeight(p.x,p.z)+8.0f,p.z); };
	const auto drawCircle=[&](CTexture& texture,const Vector3& p,float radius,float fraction,float opacity,float angle=0.0f)
	{
		const Vector3 center=ground(p);
		const float width=2.0f*radius/fraction;
		Matrix4x4 world=Matrix4x4::CreateScale(width,width,1)*Matrix4x4::CreateRotationX(PI*0.5f)*
			Matrix4x4::CreateRotationY(angle)*Matrix4x4::CreateTranslation(center);
		PlaneDrawerDrawTextured(world,texture,Color(1,1,1,opacity));
	};
	Renderer::SetDepthEnable(false);
	Renderer::SetCullMode(D3D11_CULL_NONE);
	Renderer::SetBlendState(BS_ALPHABLEND);
	const bool showPlayer=ControlMode::Get()==ControlMode::Mode::Easy || m_attackMoveArmed || m_playerRangeFlash>0;
	if (showPlayer)
	{
		const float radius=m_player->GetAttackRange();
		if (m_rangeFillReady && m_playerRangeFlash>0)
			drawCircle(m_rangeFillTexture,m_player->getPos(),radius,1.0f,m_spacingSettings.rangeFillOpacity*(m_playerRangeFlash/m_playerRangeFlashDuration));
		if (m_playerRangeReady) drawCircle(m_playerRangeOutline,m_player->getPos(),radius,imageRadius,m_spacingSettings.playerRangeOpacity,m_rangeRotationAngles[0]);
	}
	if (m_showEnemyAttackRange && m_enemyRangeReady)
	{
		for (const auto& candidate:m_enemies)
		{
			const auto* boss=dynamic_cast<const BossEnemy*>(candidate.get());
			if (!boss || boss->IsDead()) continue;
			const Vector3 enemyPos=boss->getPos();
			const float radius=boss->GetAttackRange();
			drawCircle(m_enemyRangeOutline,enemyPos,radius,imageRadius,m_spacingSettings.enemyRangeOpacity,m_rangeRotationAngles[1]);
			const Vector3 diff=m_player->getPos()-enemyPos;
			if (diff.x*diff.x+diff.z*diff.z>radius*radius || m_spacingSettings.enemyRangeHighlight<=0.0f) continue;
			/** @details （詳細）強調用の扇形には輪郭の回転角を加えず、常にプレイヤー側の輪郭を明るくする。 */
			const float yaw=-std::atan2(diff.z,diff.x);
			const float half=radius/imageRadius;
			Matrix4x4 world=Matrix4x4::CreateScale(half,1,half)*Matrix4x4::CreateRotationY(yaw)*Matrix4x4::CreateTranslation(ground(enemyPos));
			Renderer::SetWorldMatrix(&world);
			ShaderManager::Get<CShader>("QAimTelegraphShader")->SetGPU();
			/** @details （詳細）強調の不透明度だけを一時変更し、描画後はQの予告線用に白へ戻す。 */
			m_qAimMaterial.SetDiffuse(Color(1,1,1,m_spacingSettings.enemyRangeHighlight));
			m_qAimMaterial.Update(); m_qAimMaterial.SetGPU(); m_enemyRangeOutline.SetGPU(); m_enemyRangeHighlight.SetGPU();
			Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			Renderer::GetDeviceContext()->Draw(32*6,0);
			m_qAimMaterial.SetDiffuse(Color(1,1,1,1)); m_qAimMaterial.Update();
		}
	}
	Renderer::SetCullMode(D3D11_CULL_BACK);
	Renderer::SetDepthEnable(true);
}

void BattleScene::DrawSpacingMatch()
{
	DrawAttackRanges();
	/** @brief （概要）敵陣の残り猶予を、プレイヤーの足元の地面に沿う円弧で描く。 */
	if (m_player && !m_player->IsDead() && m_matchStarted && !m_spacingMatchEnded &&
		m_spacingSettings.territoryPenaltyEnabled && m_spacingSettings.showTerritoryRing &&
		m_playerTerritoryTimer > 0.0)
	{
		const float remaining = std::clamp(1.0f - static_cast<float>(m_playerTerritoryTimer) /
			(std::max)(0.01f, m_spacingSettings.territoryGraceSeconds), 0.0f, 1.0f);
		const Vector3 center = m_player->getPos();
		const auto& rgb = m_spacingSettings.territoryEdgeColor;
		constexpr int segments = 64;
		constexpr float radius = 27.0f;
		float opacity = std::clamp(m_spacingSettings.territoryRingOpacity, 0.0f, 1.0f);
		/** @details （詳細）猶予の残り25%に入ったら点滅を始め、期限直前ほど速くする。 */
		if (remaining <= 0.25f)
		{
			const float urgency = 1.0f - remaining / 0.25f;
			const float blinkHz = 2.0f + 6.0f * urgency;
			const float blink = 0.35f + 0.65f * (0.5f + 0.5f * std::sinf(
				static_cast<float>(m_combatTime) * 2.0f * PI * blinkHz));
			opacity *= blink;
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		SetLineWidth(2.4f);
		for (int i = 0; i < segments; ++i)
		{
			const float a0 = -PI * 0.5f + 2.0f * PI * i / segments;
			const float a1 = -PI * 0.5f + 2.0f * PI * (i + 1) / segments;
			Vector3 p0(center.x + cosf(a0) * radius, 0.0f, center.z + sinf(a0) * radius);
			Vector3 p1(center.x + cosf(a1) * radius, 0.0f, center.z + sinf(a1) * radius);
			p0.y = m_floorCollision.GetGroundHeight(p0.x, p0.z) + 8.0f;
			p1.y = m_floorCollision.GetGroundHeight(p1.x, p1.z) + 8.0f;
			const Vector3 edge = p1 - p0;
			const bool timeLeft = static_cast<float>(i) / segments < remaining;
			LineDrawerDraw(edge.Length(), p0, edge, timeLeft
				? Color(rgb[0], rgb[1], rgb[2], opacity)
				: Color(0.12f, 0.11f, 0.09f, opacity * 0.55f));
		}
		SetLineWidth(3.0f);
	}
	const bool resourceReady = !m_resource.IsDead();
	const float previewSeconds = (std::min)(m_spacingSettings.resourcePreviewSeconds,
		m_spacingSettings.resourceInterval);
	/** @brief （概要）資源の位置に石台座を常設し、地面に沿って待機時間の円を描く。 */
	{
		const Vector3 center = m_resource.getPos();
		const float groundY = m_floorCollision.GetGroundHeight(center.x, center.z);
		constexpr float pedestalScale = 15.0f;
		SRT pedestal{};
		pedestal.pos = Vector3(center.x, groundY - 0.5f, center.z) + m_resourcePedestalLocalOffset * pedestalScale;
		pedestal.scale = Vector3(pedestalScale, pedestalScale, pedestalScale);
		pedestal.rot = m_resourcePedestalRotation;
		Matrix4x4 world = pedestal.GetMatrix();
		Renderer::SetWorldMatrix(&world);
		Renderer::SetDepthEnable(true);
		Renderer::SetCullMode(D3D11_CULL_BACK);
		Renderer::SetBlendState(BS_ALPHABLEND);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		MeshManager::getRenderer<CStaticMeshRenderer>("shitou_02.FBX")->DrawWithMaterial(m_resourcePedestalMaterial);

		/** @details （詳細）取得直後から次の出現まで円を伸ばし、取得可能な間は完成状態を保つ。 */
		const float progress = resourceReady ? 1.0f : (m_resourceWaitDuration > 0.0f
			? std::clamp(1.0f - m_resourceTimer / m_resourceWaitDuration, 0.0f, 1.0f) : 0.0f);
		const float flash = resourceReady ? std::clamp(1.0f - m_resourceVisualAge / 0.45f, 0.0f, 1.0f) : 0.0f;
		constexpr int segments = 96;
		constexpr float radius = 21.0f;
		/** @details （詳細）暗い石色の幅広い縁を敷き、その上に進行分だけ金色の帯を重ねる。 */
		for (int i = 0; i < segments; ++i)
		{
			const float a0 = -PI * 0.5f + 2.0f * PI * i / segments;
			const float a1 = -PI * 0.5f + 2.0f * PI * (i + 1) / segments;
			const Vector3 p0(center.x + cosf(a0) * radius, groundY, center.z + sinf(a0) * radius);
			const Vector3 p1(center.x + cosf(a1) * radius, groundY, center.z + sinf(a1) * radius);
			const Vector3 edge = p1 - p0;
			const Vector3 midpoint = (p0 + p1) * 0.5f;
			const float yaw = std::atan2(-edge.z, edge.x);
			const Vector3 rotation(PI * 0.5f, yaw, 0.0f);
			const float segmentGround = m_floorCollision.GetGroundHeight(midpoint.x, midpoint.z);
			PlaneDrawerDraw(rotation, edge.Length() * 1.08f, 5.0f,
				Color(0.10f, 0.09f, 0.07f, 0.95f), midpoint.x, segmentGround + 1.7f, midpoint.z);

			/** @details （詳細）端の区間も時間に比例して伸ばし、取得可能時には短く明るくする。 */
			const float filled = std::clamp(progress * segments - static_cast<float>(i), 0.0f, 1.0f);
			if (filled > 0.0f)
			{
				const Vector3 goldCenter = p0 + edge * (filled * 0.5f);
				const float goldGround = m_floorCollision.GetGroundHeight(goldCenter.x, goldCenter.z);
				PlaneDrawerDraw(rotation, edge.Length() * filled * 1.04f, 3.3f + flash * 0.7f,
					Color(0.78f + flash * 0.22f, 0.50f + flash * 0.36f, 0.10f + flash * 0.32f, 0.96f),
					goldCenter.x, goldGround + 1.9f, goldCenter.z);
			}
		}
	}
	if (resourceReady || (previewSeconds > 0.0f && m_resourceTimer <= previewSeconds))
	{
		const Vector3 center = m_resource.getPos();
		const float previewProgress = resourceReady ? 1.0f :
			std::clamp(1.0f - m_resourceTimer / previewSeconds, 0.0f, 1.0f);
		const float previewEased = 1.0f - (1.0f - previewProgress) * (1.0f - previewProgress) * (1.0f - previewProgress);
		const float growthProgress = !resourceReady || m_spacingSettings.resourceAppearSeconds <= 0.0f ?
			(resourceReady ? 1.0f : 0.0f) :
			std::clamp(m_resourceVisualAge / m_spacingSettings.resourceAppearSeconds, 0.0f, 1.0f);
		const float growthEased = 1.0f - (1.0f - growthProgress) * (1.0f - growthProgress) * (1.0f - growthProgress);
		SRT resourceSrt{};
		resourceSrt.pos = center + Vector3(0.0f,
			m_spacingSettings.resourceModelOffsetY - m_spacingSettings.resourceRiseDistance * (1.0f - previewEased), 0.0f);
		const float visibleScale = m_spacingSettings.resourceModelScale *
			m_spacingSettings.resourcePreviewScale * previewEased +
			m_spacingSettings.resourceModelScale * (1.0f - m_spacingSettings.resourcePreviewScale) * growthEased;
		resourceSrt.scale = Vector3(visibleScale, visibleScale, visibleScale);
		resourceSrt.rot = Vector3::Zero;
		Matrix4x4 resourceWorld = resourceSrt.GetMatrix();
		Renderer::SetWorldMatrix(&resourceWorld);
		if (resourceReady && (m_hoverResource || m_resourceSelectedTimer > 0.0f))
		{
			constexpr float selectedDuration = 0.45f;
			const float progress = 1.0f - m_resourceSelectedTimer / selectedDuration;
			const float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
			const float width = m_resourceSelectedTimer > 0.0f ?
				1.5f + (0.8f - 1.5f) * eased : 0.8f;
			Renderer::SetOutline(width, 1.0f, 0.0f, 0.0f, 1.0f);
			Renderer::SetDepthEnable(true);
			Renderer::SetCullMode(D3D11_CULL_FRONT);
			ShaderManager::Get<CShader>("OutlineShader")->SetGPU();
			MeshManager::getRenderer<CStaticMeshRenderer>("nexus.obj")->Draw();
		}
		Renderer::SetDepthEnable(true);
		Renderer::SetCullMode(D3D11_CULL_BACK);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
		MeshManager::getRenderer<CStaticMeshRenderer>("nexus.obj")->Draw();
	}
	if (m_spacingSettings.showQTelegraph)
	{
		if (m_playerPoke.aiming || m_playerPoke.windingUp)
			DrawPlayerQAimTelegraph();
	}
	/** @brief （概要）敵のQため中に、発射方向を薄い炎色で予告する。 */
	if (m_enemyPoke.windingUp)
	{
		const float progress = m_enemyPoke.windupDuration > 0.0f
			? std::clamp(1.0f - m_enemyPoke.windupTimer / m_enemyPoke.windupDuration, 0.0f, 1.0f)
			: 1.0f;
		Vector3 warningStart = m_enemyPoke.start;
		warningStart.y = m_floorCollision.GetGroundHeight(warningStart.x, warningStart.z) + 8.0f;
		Renderer::SetBlendState(BS_ALPHABLEND);
		SetLineWidth(1.5f + progress * 1.5f);
		LineDrawerDraw(m_spacingSettings.qRange, warningStart, m_enemyPoke.direction,
			Color(1.0f, 0.34f, 0.08f, 0.14f + progress * 0.22f));
		SetLineWidth(3.0f);
	}
	if (m_spacingSettings.showQProjectile)
	{
		auto* qArrowRenderer = MeshManager::getRenderer<CStaticMeshRenderer>("Arrrow.obj");
		/** @brief （概要）周囲を回りながらQの矢へ集まる小さな魔力を描く。 */
		const auto drawConvergingEnergy = [this](const PokeState& charge, bool fromPlayer)
		{
			if (!charge.windingUp) return;
			const float progress = charge.windupDuration > 0.0f
				? std::clamp(1.0f - charge.windupTimer / charge.windupDuration, 0.0f, 1.0f)
				: 1.0f;
			const float time = static_cast<float>(m_combatTime);
			const Color energyColor = fromPlayer
				? Color(0.38f, 0.82f, 1.0f, 1.0f)
				: Color(1.0f, 0.28f, 0.06f, 1.0f);
			Renderer::SetBlendState(BS_ADDITIVE);
			Renderer::SetDepthEnable(true);
			for (int i = 0; i < 10; ++i)
			{
				const float seed = static_cast<float>(i) * 2.39996f;
				const float travel = std::fmod(time * (1.1f + progress * 0.7f) +
					static_cast<float>(i) * 0.137f, 1.0f);
				const float angle = seed + travel * 2.8f + time * 0.18f;
				const float remaining = 1.0f - travel;
				const float radius = 48.0f * remaining + 2.0f;
				const float lift = std::sin(seed + travel * 5.0f + time * 0.7f) * 17.0f * remaining;

				SRT mote{};
				mote.pos = charge.start + Vector3(std::cos(angle) * radius, lift, std::sin(angle) * radius);
				const float size = 1.0f + 1.5f * travel + 0.35f * progress;
				mote.scale = Vector3(size, size, size);
				const float alpha = (0.18f + 0.42f * progress) * remaining;
				SphereDrawerDraw(mote, Color(energyColor.x, energyColor.y, energyColor.z, alpha));
			}
			Renderer::SetBlendState(BS_ALPHABLEND);
		};
		/** @brief （概要）集まった魔力の量に合わせて、矢と周囲の光を少しずつ大きくする。 */
		const auto drawChargingArrow = [this, qArrowRenderer](const PokeState& charge, bool fromPlayer)
		{
			if (!charge.windingUp) return;
			const float progress = charge.windupDuration > 0.0f
				? std::clamp(1.0f - charge.windupTimer / charge.windupDuration, 0.0f, 1.0f)
				: 1.0f;
			// ため始めはほぼ見えない大きさにし、魔力が集まるほど通常サイズへ近づける。
			const float gatheredPower = progress * progress;
			const float chargeScale = 0.025f + 0.775f * gatheredPower;
			SRT arrowSrt{};
			arrowSrt.pos = charge.start;
			arrowSrt.rot = Vector3(0.0f,
				std::atan2(-charge.direction.x, -charge.direction.z) - PI * 0.5f, 0.0f);
			const float scale = 3.0f * m_spacingSettings.qArrowModelScale * chargeScale;
			arrowSrt.scale = Vector3(scale, scale, scale);
			Renderer::SetBlendState(BS_ALPHABLEND);
			Matrix4x4 arrowWorld = arrowSrt.GetMatrix();
			Renderer::SetWorldMatrix(&arrowWorld);
			m_projectileTrailRenderer.SetQArrowTint(fromPlayer);
			qArrowRenderer->Draw();

			Renderer::SetBlendState(BS_ADDITIVE);
			const float glowScales[] = { 1.2f + 0.45f * gatheredPower, 1.6f + 0.65f * gatheredPower };
			const float glowOpacities[] = { 0.02f + 0.14f * gatheredPower, 0.01f + 0.07f * gatheredPower };
			for (int layer = 0; layer < 2; ++layer)
			{
				SRT glowSrt = arrowSrt;
				glowSrt.scale.x *= glowScales[layer];
				glowSrt.scale.y *= glowScales[layer];
				glowSrt.scale.z *= glowScales[layer];
				Matrix4x4 glowWorld = glowSrt.GetMatrix();
				Renderer::SetWorldMatrix(&glowWorld);
				m_projectileTrailRenderer.SetQArrowGlow(fromPlayer, glowOpacities[layer]);
				qArrowRenderer->Draw();
			}
		};
		drawConvergingEnergy(m_playerPoke, true);
		drawConvergingEnergy(m_enemyPoke, false);
		drawChargingArrow(m_playerPoke, true);
		drawChargingArrow(m_enemyPoke, false);
		for (const PokeShot& shot : m_pokeShots)
		{
			const float shotAge = static_cast<float>((std::max)(0.0, m_combatTime - shot.launchedAt));
			SRT arrowSrt{};
			arrowSrt.pos = shot.position;
			arrowSrt.rot = Vector3(0.0f,
				std::atan2(-shot.direction.x, -shot.direction.z) - PI * 0.5f, 0.0f);
			const float qArrowScale = 3.0f * m_spacingSettings.qArrowModelScale;
			arrowSrt.scale = Vector3(qArrowScale, qArrowScale, qArrowScale);
			Matrix4x4 world = arrowSrt.GetMatrix();
			Renderer::SetWorldMatrix(&world);
			Renderer::SetBlendState(BS_ALPHABLEND);
			m_projectileTrailRenderer.SetQArrowTint(shot.fromPlayer);
			qArrowRenderer->Draw();
			/** @brief （概要）矢の発射直後に、圧縮した魔力がほどける短い光の輪を描く。 */
			const float burstProgress = std::clamp(shotAge / 0.14f, 0.0f, 1.0f);
			const float burstFade = 1.0f - burstProgress;
			if (burstFade > 0.0f)
			{
				const Color burstColor = shot.fromPlayer
					? Color(0.38f, 0.82f, 1.0f, 1.0f)
					: Color(1.0f, 0.28f, 0.06f, 1.0f);
				const Vector3 launchPoint = shot.position - shot.direction * (shot.speed * shotAge);
				const float ringRadius = 2.0f + 14.0f * burstProgress;
				Renderer::SetBlendState(BS_ADDITIVE);
				for (int spark = 0; spark < 8; ++spark)
				{
					const float angle = static_cast<float>(spark) * (PI * 0.25f);
					SRT mote{};
					mote.pos = launchPoint + Vector3(std::cos(angle) * ringRadius,
						std::sin(angle * 2.0f) * ringRadius * 0.25f,
						std::sin(angle) * ringRadius);
					const float size = 1.4f * burstFade;
					mote.scale = Vector3(size, size, size);
					SphereDrawerDraw(mote, Color(burstColor.x, burstColor.y, burstColor.z,
						0.55f * burstFade));
				}
			}

			/** @brief （概要）Qの矢に氷色または炎色の二層の光を重ねて特別な攻撃と分かるようにする。 */
			Renderer::SetBlendState(BS_ADDITIVE);
			const float glowScales[] = { 1.65f, 2.25f };
			const float launchGlow = 1.0f + 0.8f * burstFade;
			const float glowOpacities[] = { 0.32f * launchGlow, 0.14f * launchGlow };
			for (int layer = 0; layer < 2; ++layer)
			{
				SRT glowSrt = arrowSrt;
				glowSrt.scale.x *= glowScales[layer];
				glowSrt.scale.y *= glowScales[layer];
				glowSrt.scale.z *= glowScales[layer];
				Matrix4x4 glowWorld = glowSrt.GetMatrix();
				Renderer::SetWorldMatrix(&glowWorld);
				m_projectileTrailRenderer.SetQArrowGlow(shot.fromPlayer, glowOpacities[layer]);
				qArrowRenderer->Draw();
			}
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	}
	/** @brief （概要）Qの実際の移動区間と判定半径を白いカプセルで表示する。 */
	if (m_spacingSettings.showQHitbox)
	{
		for (const PokeShot& shot : m_pokeShots)
		{
			Vector3 axis = shot.position - shot.previousPosition;
			const float axisLength = axis.Length() * m_spacingSettings.qHitboxDisplayLengthScale;
			if (axis.LengthSquared() < 1.0e-8f) axis = shot.direction;
			axis.Normalize();
			const Matrix4x4 correction =
				Matrix4x4::CreateRotationY(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayYawDegrees)) *
				Matrix4x4::CreateRotationX(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayPitchDegrees));
			axis = Vector3::Transform(axis, correction);
			const Vector3 center = (shot.previousPosition + shot.position) * 0.5f;
			const Vector3 halfAxis = axis * (axisLength * 0.5f);
			CapsuleDrawerDraw(center - halfAxis, center + halfAxis,
				shot.radius * m_spacingSettings.qHitboxDisplayRadiusScale,
				Color(1.0f, 1.0f, 1.0f, 0.85f));
		}
	}
	if (!m_spacingMatchEnded && (m_spacingSettings.showAutoAttackTelegraph || m_spacingSettings.showResourceAttackTelegraph))
	{
		if (m_player && m_player->IsAttackWindup() && m_player->GetAttackTarget() &&
			(m_player->GetAttackTarget() == &m_resource ?
				m_spacingSettings.showResourceAttackTelegraph : m_spacingSettings.showAutoAttackTelegraph))
		{
			Vector3 toTarget = m_player->GetAttackTarget()->getPos() - m_player->getPos();
			toTarget.y = 0.0f;
			LineDrawerDraw(toTarget.Length(), m_player->getPos() + Vector3(0.0f, 42.0f, 0.0f),
				toTarget, Color(1.0f, 0.8f, 0.2f, 0.9f));
		}
		for (const auto& candidate : m_enemies)
		{
			const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
			if (boss && boss->IsSpacingMatchWindup() &&
				(boss->IsSpacingResourceWindup() ?
					m_spacingSettings.showResourceAttackTelegraph : m_spacingSettings.showAutoAttackTelegraph))
			{
				Vector3 aim = boss->GetAttackTargetPosition() - boss->getPos();
				aim.y = 0.0f;
				LineDrawerDraw(aim.Length(), boss->getPos() + Vector3(0.0f, 42.0f, 0.0f),
					aim, Color(1.0f, 0.4f, 0.2f, 0.9f));
			}
		}
	}

	/** @brief （概要）調整用の矢を試合中の弾とは別に固定位置へ描く。
	 *  @details （詳細）設定値を見た目へ即時反映し、モデルと判定を動かさず確認できるようにする。
	 */
	if (m_spacingSettings.showAutoArrowPreview || m_spacingSettings.showQArrowPreview)
	{
		const float centerX = (m_mapMinX + m_mapMaxX) * 0.5f;
		const float previewZ = m_mapMaxZ - 55.0f;
		const Vector3 previewDirection(1.0f, 0.0f, 0.0f);
		const float previewGroundY = m_floorCollision.GetGroundHeight(centerX, previewZ);
		auto* previewArrowRenderer = MeshManager::getRenderer<CStaticMeshRenderer>("Arrrow.obj");

		/** @brief （概要）陣営色と光を反映し、静止状態の矢モデルを一つ描く。
		 *  @param position （引数）固定表示するワールド座標。
		 *  @param fromPlayer （引数）プレイヤー側の見た目ならtrue。
		 *  @param qArrow （引数）Q用の氷・炎色を使うならtrue。
		 */
		const auto drawPreviewArrow = [&](const Vector3& position, bool fromPlayer, bool qArrow)
		{
			SRT previewSrt{};
			previewSrt.pos = position;
			previewSrt.rot.y = std::atan2(-previewDirection.x, -previewDirection.z) - PI * 0.5f;
			const float modelScale = qArrow ? 3.0f * m_spacingSettings.qArrowModelScale
				: 3.0f * m_spacingSettings.autoArrowModelScale;
			previewSrt.scale = Vector3(modelScale, modelScale, modelScale);
			Matrix4x4 previewWorld = previewSrt.GetMatrix();
			Renderer::SetBlendState(BS_ALPHABLEND);
			Renderer::SetWorldMatrix(&previewWorld);
			if (qArrow) m_projectileTrailRenderer.SetQArrowTint(fromPlayer);
			else m_projectileTrailRenderer.SetArrowTint(fromPlayer);
			previewArrowRenderer->Draw();

			Renderer::SetBlendState(BS_ADDITIVE);
			const float outerScales[] = { 1.55f, 2.1f };
			for (int layer = 0; layer < 2; ++layer)
			{
				SRT glowSrt = previewSrt;
				const float glowScale = qArrow ? (layer == 0 ? 1.65f : 2.25f)
					: outerScales[layer] * m_spacingSettings.autoArrowGlowScale;
				glowSrt.scale *= glowScale;
				Matrix4x4 glowWorld = glowSrt.GetMatrix();
				Renderer::SetWorldMatrix(&glowWorld);
				const float opacity = qArrow ? (layer == 0 ? 0.32f : 0.14f) :
					(layer == 0 ? 0.24f : 0.10f) * m_spacingSettings.autoArrowGlowIntensity;
				if (qArrow) m_projectileTrailRenderer.SetQArrowGlow(fromPlayer, opacity);
				else m_projectileTrailRenderer.SetArrowGlow(fromPlayer, opacity);
				previewArrowRenderer->Draw();
			}
		};

		const float spacing = 46.0f;
		if (m_spacingSettings.showAutoArrowPreview)
		{
			const Vector3 playerPosition(centerX - spacing * 1.5f, previewGroundY + 75.0f, previewZ);
			const Vector3 enemyPosition(centerX - spacing * 0.5f, previewGroundY + 75.0f, previewZ);
			drawPreviewArrow(playerPosition, true, false);
			drawPreviewArrow(enemyPosition, false, false);

			if (m_spacingSettings.showAutoProjectileHitbox)
			{
				const float previewTravel = m_spacingSettings.autoProjectileSpeed / 60.0f;
				for (const Vector3& start : { playerPosition, enemyPosition })
					CapsuleDrawerDraw(start, start + previewDirection * previewTravel,
						m_spacingSettings.autoProjectileHitRadius, Color(1.0f, 1.0f, 1.0f, 0.85f));
			}
		}

		if (m_spacingSettings.showQArrowPreview)
		{
			const Vector3 playerPosition(centerX + spacing * 0.5f, previewGroundY + 75.0f, previewZ);
			const Vector3 enemyPosition(centerX + spacing * 1.5f, previewGroundY + 75.0f, previewZ);
			drawPreviewArrow(playerPosition, true, true);
			drawPreviewArrow(enemyPosition, false, true);

			if (m_spacingSettings.showQHitbox)
			{
				const Matrix4x4 correction =
					Matrix4x4::CreateRotationY(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayYawDegrees)) *
					Matrix4x4::CreateRotationX(DirectX::XMConvertToRadians(m_spacingSettings.qHitboxDisplayPitchDegrees));
				const Vector3 axis = Vector3::Transform(previewDirection, correction);
				const float previewTravel = m_spacingSettings.qProjectileSpeed / 60.0f *
					m_spacingSettings.qHitboxDisplayLengthScale;
				const Vector3 halfAxis = axis * (previewTravel * 0.5f);
				const float radius = m_spacingSettings.qWidth * m_spacingSettings.qHitboxDisplayRadiusScale;
				for (const Vector3& center : { playerPosition, enemyPosition })
					CapsuleDrawerDraw(center - halfAxis, center + halfAxis, radius,
						Color(1.0f, 1.0f, 1.0f, 0.85f));
			}
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		ShaderManager::Get<CShader>("Shader3D")->SetGPU();
	}
}

bool BattleScene::LoadSpacingSettings()
{
	std::ifstream input(RuntimePaths::Settings("spacing_match_settings.json"), std::ios::binary);
	if (!input) return false;
	const std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
	/** @details （詳細）旧JSONにキーがない場合は現在の初期値を保ち、他の保存済み調整値には触れない。 */
	auto& countdown=m_spacingSettings.countdown;
	ReadJsonFloat(json,"battleSeVolume",m_spacingSettings.seVolume);
	m_spacingSettings.seVolume=std::isfinite(m_spacingSettings.seVolume) ? std::clamp(m_spacingSettings.seVolume,0.f,1.f) : 1.f;
	ReadJsonFloat(json,"battleCountdownX",countdown.countdownX);
	ReadJsonFloat(json,"battleCountdownY",countdown.countdownY);
	ReadJsonFloat(json,"battleCountdownScale",countdown.countdownScale);
	ReadJsonFloat(json,"battleStartX",countdown.startX);
	ReadJsonFloat(json,"battleStartY",countdown.startY);
	ReadJsonFloat(json,"battleStartScale",countdown.startScale);
	ReadJsonFloat(json,"battleCountdownDigitPopStrength",countdown.digitPopStrength);
	ReadJsonFloat(json,"battleCountdownLightStrength",countdown.countdownLightStrength);
	ReadJsonFloat(json,"battleStartLightStrength",countdown.startLightStrength);
	ReadJsonFloat(json,"battleCountdownVolume",countdown.countdownVolume);
	ReadJsonFloat(json,"battleStartVolume",countdown.startVolume);
	countdown=countdown.Validated();
	/** @details （詳細）新しい項目のない旧設定では、従来の勝敗演出の見た目と時間を保つ。 */
	for (int side=0;side<2;++side)
	{
		auto& settings=m_spacingSettings.battleEnding[side];
		const std::string prefix=side==0 ? "battleEndingVictory" : "battleEndingDefeat";
		ReadJsonFloat(json,(prefix+"BlurStrength").c_str(),settings.blurStrength);
		ReadJsonFloat(json,(prefix+"PopScale").c_str(),settings.popScale);
		ReadJsonFloat(json,(prefix+"EnterSeconds").c_str(),settings.enterSeconds);
		ReadJsonFloat(json,(prefix+"HoldSeconds").c_str(),settings.holdSeconds);
		ReadJsonFloat(json,(prefix+"ExitSeconds").c_str(),settings.exitSeconds);
		ReadJsonFloat(json,(prefix+"Volume").c_str(),settings.volume);
		settings=settings.Validated(side==0);
	}
	/** @details （詳細）操作方式別の配置を復元する。欠落項目・非有限値は既定値を保つ。 */
	for (int mode=0;mode<2;++mode)
	{
		auto& layout=m_spacingSettings.controlGuides[mode];
		const std::string prefix="controlGuide"+std::to_string(mode);
		const auto read=[&](const std::string& suffix,float& value,float low,float high)
		{
			float saved=value;
			if (ReadJsonFloat(json,(prefix+suffix).c_str(),saved) && std::isfinite(saved)) value=std::clamp(saved,low,high);
		};
		const auto flag=[&](const std::string& suffix,bool& value)
		{
			float saved=value ? 1.f : 0.f;
			read(suffix,saved,0,1); value=saved>=0.5f;
		};
		flag("Visible",layout.visible);
		read("X",layout.offset.x,-2000,2000); read("Y",layout.offset.y,-2000,2000);
		read("Scale",layout.scale,0.25f,2.5f);
		flag("BackgroundVisible",layout.backgroundVisible);
		read("BackgroundX",layout.backgroundOffset.x,-2000,2000); read("BackgroundY",layout.backgroundOffset.y,-2000,2000);
		read("BackgroundWidth",layout.backgroundSize.x,0.1f,4); read("BackgroundHeight",layout.backgroundSize.y,0.1f,4);
		for (int i=0;i<4;++i)
		{
			auto& part=layout.parts[i];
			const std::string key="Part"+std::to_string(i);
			flag(key+"Visible",part.visible);
			read(key+"X",part.offset.x,-2000,2000); read(key+"Y",part.offset.y,-2000,2000);
			read(key+"Scale",part.scale,0.25f,3);
			/** @details （詳細）旧配置は共通補正として残し、新しい個別補正がなければ見た目を維持する。 */
			read(key+"IconX",part.iconOffset.x,-2000,2000); read(key+"IconY",part.iconOffset.y,-2000,2000);
			read(key+"IconScale",part.iconScale,0.25f,3);
			read(key+"TextX",part.textOffset.x,-2000,2000); read(key+"TextY",part.textOffset.y,-2000,2000);
			read(key+"TextScale",part.textScale,0.25f,3);
			read(key+"PlusScale",part.plusScale,0.25f,4);
			/** @details （詳細）個別位置のない旧設定では補正ゼロを保ち、従来の並びと共通位置を引き継ぐ。 */
			read(key+"AKeyX",part.aKeyOffset.x,-2000,2000); read(key+"AKeyY",part.aKeyOffset.y,-2000,2000);
			read(key+"PlusX",part.plusOffset.x,-2000,2000); read(key+"PlusY",part.plusOffset.y,-2000,2000);
			read(key+"LeftMouseX",part.leftMouseOffset.x,-2000,2000); read(key+"LeftMouseY",part.leftMouseOffset.y,-2000,2000);
		}
	}
	/** @details （詳細）項目のない旧設定は既定値を保ち、保存値は有限値と有効範囲を確認する。 */
	for (int side=0;side<2;++side)
	{
		auto& layout=m_spacingSettings.overheadLayout[side];
		const std::string key="overheadLayout"+std::to_string(side);
		float x=0,y=0,origin=0,bounds=0;
		if (ReadJsonFloat(json,(key+"X").c_str(),x) && std::isfinite(x)) layout.offset.x=std::clamp(x,-1000.0f,1000.0f);
		if (ReadJsonFloat(json,(key+"Y").c_str(),y) && std::isfinite(y)) layout.offset.y=std::clamp(y,-1000.0f,1000.0f);
		if (ReadJsonFloat(json,(key+"Origin").c_str(),origin) && std::isfinite(origin)) layout.showOrigin=origin>=0.5f;
		if (ReadJsonFloat(json,(key+"Bounds").c_str(),bounds) && std::isfinite(bounds)) layout.showBounds=bounds>=0.5f;
	}
	for (int side=0;side<2;++side) for (int part=0;part<4;++part)
	{
		auto& item=m_spacingSettings.overhead[side][part];
		const std::string key="overhead"+std::to_string(side)+"Part"+std::to_string(part);
		float visible=item.visible ? 1.0f : 0.0f;
		if (ReadJsonFloat(json,(key+"Visible").c_str(),visible) && std::isfinite(visible)) item.visible=visible>=0.5f;
		const auto read=[&](const char* suffix,float& value,float fallback,float low,float high)
		{
			float saved=value;
			if (ReadJsonFloat(json,(key+suffix).c_str(),saved)) value=std::isfinite(saved) ? std::clamp(saved,low,high) : fallback;
		};
		read("X",item.offset.x,0,-1000,1000); read("Y",item.offset.y,0,-1000,1000);
		read("Scale",item.scale,1,0.25f,3);
		/** @details （詳細）旧設定は縦横とも1倍。背景金枠だけで使用する値を独立して復元する。 */
		if (part==3) { read("WidthScale",item.frameSize.x,1,0.1f,5); read("HeightScale",item.frameSize.y,1,0.1f,5); }
	}
	for (std::size_t i = 0; i < m_spacingSettings.overlay.size(); ++i)
	{
		auto& line = m_spacingSettings.overlay[i];
		const std::string base = std::string("overlay_") + kOverlaySettingNames[i];
		ReadJsonString(json, base + "_text", line.text);
		for (int channel = 0; channel < 4; ++channel)
		{
			const std::string key = base + "_" + "rgba"[channel];
			ReadJsonFloat(json, key.c_str(), line.color[channel]);
			line.color[channel] = std::clamp(line.color[channel], 0.0f, 1.0f);
		}
	}
	float value = 0.0f;
	if (ReadJsonFloat(json, "showTerritoryRing", value)) m_spacingSettings.showTerritoryRing = value >= 0.5f;
	if (ReadJsonFloat(json, "showTerritoryEdgeWarning", value)) m_spacingSettings.showTerritoryEdgeWarning = value >= 0.5f;
	ReadJsonFloat(json, "territoryWarningR", m_spacingSettings.territoryWarningColor[0]);
	ReadJsonFloat(json, "territoryWarningG", m_spacingSettings.territoryWarningColor[1]);
	ReadJsonFloat(json, "territoryWarningB", m_spacingSettings.territoryWarningColor[2]);
	ReadJsonFloat(json, "territoryEdgeR", m_spacingSettings.territoryEdgeColor[0]);
	ReadJsonFloat(json, "territoryEdgeG", m_spacingSettings.territoryEdgeColor[1]);
	ReadJsonFloat(json, "territoryEdgeB", m_spacingSettings.territoryEdgeColor[2]);
	ReadJsonFloat(json, "territoryRingOpacity", m_spacingSettings.territoryRingOpacity);
	ReadJsonFloat(json, "territoryEdgeOpacity", m_spacingSettings.territoryEdgeOpacity);
	for (int channel = 0; channel < 3; ++channel)
	{
		m_spacingSettings.territoryWarningColor[channel] = std::clamp(m_spacingSettings.territoryWarningColor[channel], 0.0f, 1.0f);
		m_spacingSettings.territoryEdgeColor[channel] = std::clamp(m_spacingSettings.territoryEdgeColor[channel], 0.0f, 1.0f);
	}
	m_spacingSettings.territoryRingOpacity = std::clamp(m_spacingSettings.territoryRingOpacity, 0.0f, 1.0f);
	m_spacingSettings.territoryEdgeOpacity = std::clamp(m_spacingSettings.territoryEdgeOpacity, 0.0f, 1.0f);
	/** @details （詳細）古い保存データに影の項目がなければ既定値を使う。 */
	if (ReadJsonFloat(json, "showDepthShadow", value)) m_spacingSettings.showDepthShadow = value >= 0.5f;
	if (ReadJsonFloat(json, "showFootShadow", value)) m_spacingSettings.showFootShadow = value >= 0.5f;
	const auto readShadowFloat = [&](const char* key, float& setting, float minimum, float maximum)
	{
		float loaded = setting;
		if (ReadJsonFloat(json, key, loaded) && std::isfinite(loaded))
			setting = std::clamp(loaded, minimum, maximum);
	};
	readShadowFloat("depthShadowOpacity", m_spacingSettings.depthShadowOpacity, 0.0f, 1.0f);
	readShadowFloat("minimumCameraZoom", m_spacingSettings.minimumCameraZoom, 0.1f, 1.0f);
	/** @details （詳細）未保存の旧設定では初期位置を使い、数値が壊れている場合も既定値を維持する。 */
	readShadowFloat("playerGaugeOffsetX", m_spacingSettings.playerGaugeOffset.x, -50.0f, 50.0f);
	readShadowFloat("playerGaugeOffsetY", m_spacingSettings.playerGaugeOffset.y, -50.0f, 50.0f);
	readShadowFloat("enemyGaugeOffsetX", m_spacingSettings.enemyGaugeOffset.x, -50.0f, 50.0f);
	readShadowFloat("enemyGaugeOffsetY", m_spacingSettings.enemyGaugeOffset.y, -50.0f, 50.0f);
	readShadowFloat("playerGaugeWidth", m_spacingSettings.playerGaugeScale.x, 0.05f, 1.5f);
	readShadowFloat("playerGaugeHeight", m_spacingSettings.playerGaugeScale.y, 0.05f, 1.5f);
	readShadowFloat("enemyGaugeWidth", m_spacingSettings.enemyGaugeScale.x, 0.05f, 1.5f);
	readShadowFloat("enemyGaugeHeight", m_spacingSettings.enemyGaugeScale.y, 0.05f, 1.5f);
	readShadowFloat("depthShadowScale", m_spacingSettings.depthShadowScale, 0.5f, 2.0f);
	readShadowFloat("footShadowOpacity", m_spacingSettings.footShadowOpacity, 0.0f, 1.0f);
	readShadowFloat("footShadowRadius", m_spacingSettings.footShadowRadius, 1.0f, 60.0f);
	readShadowFloat("shadowLightAzimuth", m_spacingSettings.shadowLightAzimuth, -180.0f, 180.0f);
	readShadowFloat("shadowLightElevation", m_spacingSettings.shadowLightElevation, 20.0f, 90.0f);
	/** @details （詳細）未保存の旧設定では現在のアリーナ背景を初期値として使う。 */
	if (ReadJsonFloat(json, "arenaShowForest", value)) m_spacingSettings.arenaBackdrop.showForest = value >= 0.5f;
	if (ReadJsonFloat(json, "arenaShowShadow", value)) m_spacingSettings.arenaBackdrop.showShadow = value >= 0.5f;
	if (ReadJsonFloat(json, "arenaShowMist", value)) m_spacingSettings.arenaBackdrop.showMist = value >= 0.5f;
	readShadowFloat("arenaForestBrightness", m_spacingSettings.arenaBackdrop.brightness, 0.0f, 2.0f);
	readShadowFloat("arenaForestScale", m_spacingSettings.arenaBackdrop.forestScale, 0.25f, 4.0f);
	readShadowFloat("arenaShadowOpacity", m_spacingSettings.arenaBackdrop.shadowOpacity, 0.0f, 1.0f);
	readShadowFloat("arenaMistDensity", m_spacingSettings.arenaBackdrop.mistDensity, 0.0f, 2.0f);
	readShadowFloat("arenaSlopeHeight", m_spacingSettings.arenaSlopeHeight, 1.0f, 150.0f);
	readShadowFloat("arenaSlopeWidth", m_spacingSettings.arenaSlopeWidth, 40.0f, 400.0f);
	ReadJsonFloat(json, "hudScale", m_spacingSettings.hudScale);
	m_spacingSettings.hudScale = std::clamp(m_spacingSettings.hudScale, 0.5f, 1.25f);
	const auto readHudOffset = [&](const char* key, float& offset)
	{
		ReadJsonFloat(json, key, offset);
		offset = std::clamp(offset, -100.0f, 100.0f);
	};
	readHudOffset("hudPlayerOffsetX", m_spacingSettings.hudPlayerOffsetX);
	readHudOffset("hudPlayerOffsetY", m_spacingSettings.hudPlayerOffsetY);
	readHudOffset("hudEnemyOffsetX", m_spacingSettings.hudEnemyOffsetX);
	readHudOffset("hudEnemyOffsetY", m_spacingSettings.hudEnemyOffsetY);
	/** @details （詳細）以前の設定ファイルにQ表示の項目がない時は初期値を使う。 */
	readHudOffset("qHudOffsetX", m_spacingSettings.qHudOffsetX);
	readHudOffset("qHudOffsetY", m_spacingSettings.qHudOffsetY);
	float savedQHudScale = m_spacingSettings.qHudScale;
	if (ReadJsonFloat(json, "qHudScale", savedQHudScale) && std::isfinite(savedQHudScale))
		m_spacingSettings.qHudScale = std::clamp(savedQHudScale, 0.5f, 2.0f);
	/** @details （詳細）旧形式のHP設定は新しい初期値500に移行する。 */
	if (ReadJsonFloat(json, "hp", value)) m_spacingSettings.hp = static_cast<int>(value <= 20 ? 500 : value);
	ReadJsonFloat(json, "playerMoveSpeed", m_spacingSettings.playerMoveSpeed);
	ReadJsonFloat(json, "enemyMoveSpeed", m_spacingSettings.enemyMoveSpeed);
	ReadJsonFloat(json, "autoProjectileSpeed", m_spacingSettings.autoProjectileSpeed);
	ReadJsonFloat(json, "autoArrowModelScale", m_spacingSettings.autoArrowModelScale);
	ReadJsonFloat(json, "autoProjectileHitRadius", m_spacingSettings.autoProjectileHitRadius);
	ReadJsonFloat(json, "autoArrowGlowScale", m_spacingSettings.autoArrowGlowScale);
	ReadJsonFloat(json, "autoArrowGlowIntensity", m_spacingSettings.autoArrowGlowIntensity);
	if (ReadJsonFloat(json, "showAutoArrowPreview", value)) m_spacingSettings.showAutoArrowPreview = value >= 0.5f;
	/** @brief （概要）保存された矢の生成位置を読む。古い設定に項目がなければ既定値を使う。 */
	const auto readSpawnOffset = [&](const char* prefix, Vector3& offset)
	{
		const std::string base(prefix);
		ReadJsonFloat(json, (base + "X").c_str(), offset.x);
		ReadJsonFloat(json, (base + "Y").c_str(), offset.y);
		ReadJsonFloat(json, (base + "Z").c_str(), offset.z);
		for (float* axis : { &offset.x, &offset.y, &offset.z })
			*axis = std::isfinite(*axis) ? std::clamp(*axis, -200.0f, 200.0f) : 0.0f;
	};
	readSpawnOffset("playerAutoSpawn", m_spacingSettings.playerAutoSpawnOffset);
	readSpawnOffset("enemyAutoSpawn", m_spacingSettings.enemyAutoSpawnOffset);
	readSpawnOffset("playerQSpawn", m_spacingSettings.playerQSpawnOffset);
	readSpawnOffset("enemyQSpawn", m_spacingSettings.enemyQSpawnOffset);
	ReadJsonFloat(json, "playerAutoAimHeight", m_spacingSettings.playerAutoAimHeight);
	ReadJsonFloat(json, "enemyAutoAimHeight", m_spacingSettings.enemyAutoAimHeight);
	ReadJsonFloat(json, "attackRange", m_spacingSettings.attackRange);
	/** @details （詳細）旧設定に項目がない場合は、構造体に定義した既定値を保持する。 */
	ReadJsonFloat(json, "playerRangeOpacity", m_spacingSettings.playerRangeOpacity);
	ReadJsonFloat(json, "enemyRangeOpacity", m_spacingSettings.enemyRangeOpacity);
	ReadJsonFloat(json, "rangeFillOpacity", m_spacingSettings.rangeFillOpacity);
	ReadJsonFloat(json, "rangeFillSeconds", m_spacingSettings.rangeFillSeconds);
	ReadJsonFloat(json, "enemyRangeHighlight", m_spacingSettings.enemyRangeHighlight);
	/** @details （詳細）旧設定に回転項目がなければ、プレイヤー25秒・敵35秒の初期値を使う。 */
	for (std::size_t side=0;side<m_spacingSettings.rangeRotation.size();++side)
	{
		auto& rotation=m_spacingSettings.rangeRotation[side];
		const std::string prefix=side==0 ? "playerRangeRotation" : "enemyRangeRotation";
		float enabled=rotation.enabled ? 1.0f : 0.0f,clockwise=rotation.clockwise ? 1.0f : 0.0f;
		if (ReadJsonFloat(json,(prefix+"Enabled").c_str(),enabled) && std::isfinite(enabled)) rotation.enabled=enabled>=0.5f;
		if (ReadJsonFloat(json,(prefix+"Clockwise").c_str(),clockwise) && std::isfinite(clockwise)) rotation.clockwise=clockwise>=0.5f;
		ReadJsonFloat(json,(prefix+"Seconds").c_str(),rotation.seconds);
		rotation.seconds=std::isfinite(rotation.seconds) ? std::clamp(rotation.seconds,5.0f,120.0f) : (side==0 ? 25.0f : 35.0f);
	}
	ReadJsonFloat(json, "playerHitRadiusScale", m_spacingSettings.playerHitRadiusScale);
	ReadJsonFloat(json, "enemyHitRadiusScale", m_spacingSettings.enemyHitRadiusScale);
	ReadJsonFloat(json, "playerHitAxisLength", m_spacingSettings.playerHitAxisLength);
	ReadJsonFloat(json, "enemyHitAxisLength", m_spacingSettings.enemyHitAxisLength);
	ReadJsonFloat(json, "playerHitOffsetY", m_spacingSettings.playerHitOffsetY);
	ReadJsonFloat(json, "enemyHitOffsetY", m_spacingSettings.enemyHitOffsetY);
	if (ReadJsonFloat(json, "showPlayerHitCapsule", value)) m_drawPlayerBS = value >= 0.5f;
	if (ReadJsonFloat(json, "showEnemyHitCapsule", value)) m_drawEnemyBS = value >= 0.5f;
	ReadJsonFloat(json, "attackCycle", m_spacingSettings.attackCycle);
	m_spacingSettings.enemyAttackCycle = m_spacingSettings.attackCycle;
	ReadJsonFloat(json, "enemyAttackCycle", m_spacingSettings.enemyAttackCycle);
	ReadJsonFloat(json, "enemyTerritoryAttackCycle", m_spacingSettings.enemyTerritoryAttackCycle);
	float legacyPrepare = 0.12f;
	float legacyCommit = 0.08f;
	float legacyRecovery = 0.20f;
	ReadJsonFloat(json, "attackPrepare", legacyPrepare);
	ReadJsonFloat(json, "attackCommit", legacyCommit);
	ReadJsonFloat(json, "attackRecovery", legacyRecovery);
	const AttackPhaseRatio legacyRatio{legacyPrepare, legacyCommit, legacyRecovery};
	const bool playerRatiosSaved =
		ReadJsonFloat(json, "playerAttackPrepareRatio", m_spacingSettings.playerAttackPhases.prepare) &&
		ReadJsonFloat(json, "playerAttackCommitRatio", m_spacingSettings.playerAttackPhases.commit) &&
		ReadJsonFloat(json, "playerAttackRecoveryRatio", m_spacingSettings.playerAttackPhases.recovery);
	const bool enemyRatiosSaved =
		ReadJsonFloat(json, "enemyAttackPrepareRatio", m_spacingSettings.enemyAttackPhases.prepare) &&
		ReadJsonFloat(json, "enemyAttackCommitRatio", m_spacingSettings.enemyAttackPhases.commit) &&
		ReadJsonFloat(json, "enemyAttackRecoveryRatio", m_spacingSettings.enemyAttackPhases.recovery);
	if (!playerRatiosSaved) m_spacingSettings.playerAttackPhases = legacyRatio;
	if (!enemyRatiosSaved) m_spacingSettings.enemyAttackPhases = legacyRatio;
	NormalizeAttackPhaseRatio(m_spacingSettings.playerAttackPhases);
	NormalizeAttackPhaseRatio(m_spacingSettings.enemyAttackPhases);
	ReadJsonFloat(json, "aiReaction", m_spacingSettings.aiReaction);
	ReadJsonFloat(json, "aiCommitment", m_spacingSettings.aiCommitment);
	if (ReadJsonFloat(json, "aiStyle", value)) m_spacingSettings.aiStyle = static_cast<int>(value);
	if (ReadJsonFloat(json, "aiController", value) && std::isfinite(value) && value >= 0 && value <= 2 && std::floor(value) == value)
		m_spacingSettings.aiController = 0;
	if (ReadJsonFloat(json, "aiPersonality", value) && std::isfinite(value) && value >= 0 && value <= 2 && std::floor(value) == value)
		m_spacingSettings.aiPersonality = static_cast<int>(value);
	ReadJsonFloat(json, "aiPersonalityTolerance", m_spacingSettings.aiPersonalityTolerance);
	m_spacingSettings.aiPersonalityTolerance = AiPersonalitySelector::ClampTolerance(m_spacingSettings.aiPersonalityTolerance);
	/** @details （詳細）古い保存データに個性項目がなければ初期設定を維持する。優先順位は全個性分を独立して復元する。 */
	for (std::size_t type = 0; type < m_spacingSettings.aiPersonalityProfiles.size(); ++type)
	{
		auto& profile = m_spacingSettings.aiPersonalityProfiles[type];
		for (std::size_t rank = 0; rank < profile.priorities.size(); ++rank)
		{
			const std::string key = "aiPersonality" + std::to_string(type) + "Priority" + std::to_string(rank);
			if (ReadJsonFloat(json, key.c_str(), value) && std::isfinite(value) && value >= 0 &&
				value < static_cast<int>(AiPersonalitySelector::Criterion::Count) && std::floor(value) == value)
				profile.priorities[rank] = static_cast<AiPersonalitySelector::Criterion>(static_cast<int>(value));
		}
		AiPersonalitySelector::Sanitize(profile, static_cast<int>(type));
	}
	/** @details （詳細）新キーがない旧設定でも六項目の初期値で開始し、旧倍率は比較用として別々に保持する。 */
	float behaviorValue=1;
	if (ReadJsonFloat(json,"aiBehaviorEnabled",behaviorValue) && std::isfinite(behaviorValue)) m_spacingSettings.aiBehaviorEnabled=behaviorValue>=0.5f;
	if (ReadJsonFloat(json,"aiBehaviorType",behaviorValue) && std::isfinite(behaviorValue))
		m_spacingSettings.aiBehaviorType=static_cast<int>(std::clamp(behaviorValue,0.0f,2.0f));
	for (int type=0;type<3;++type) for (int field=0;field<6;++field)
	{
		float& coefficient=m_spacingSettings.aiBehaviors[type].*kBehaviorMembers[field];
		const std::string key="aiBehavior"+std::to_string(type)+kBehaviorKeys[field];
		if(ReadJsonFloat(json,key.c_str(),behaviorValue)) coefficient=std::isfinite(behaviorValue) ? std::clamp(behaviorValue,0.5f,2.0f) : AiUtility::BehaviorPreset(type).*kBehaviorMembers[field];
	}
	for (std::size_t style = 0; style < m_spacingSettings.aiUtilityWeights.size(); ++style)
	{
		for (std::size_t action = 0; action < std::size(kAiWeightFields); ++action)
		{
			float& weight = m_spacingSettings.aiUtilityWeights[style].*kAiWeightFields[action];
			const std::string key = std::string("aiUtility") + kAiWeightStyleNames[style] + kAiWeightActionNames[action] + "Weight";
			if (ReadJsonFloat(json, key.c_str(), weight))
				weight = std::isfinite(weight) ? std::clamp(weight, 0.1f, 3.0f) : 1.0f;
		}
		/** @details （詳細）古い保存データに項目がなければ従来の係数を使用する。 */
		for (const auto& field : kResourceDecisionFields)
		{
			float& coefficient = m_spacingSettings.aiUtilityWeights[style].resourceDecision.*field.member;
			const std::string key = std::string("aiResourceDecision") + kAiWeightStyleNames[style] + field.key;
			if (ReadJsonFloat(json, key.c_str(), coefficient))
				coefficient = std::isfinite(coefficient) ? std::clamp(coefficient, 0.0f, field.maximum) :
					AiUtility::ResourceDecision{}.*field.member;
		}
		/** @details （詳細）数値を正として復元する。名前と数値が食い違う保存データはカスタムとして扱う。 */
		int& preset = m_spacingSettings.aiResourcePresets[style];
		const std::string presetKey = std::string("aiResourceDecision") + kAiWeightStyleNames[style] + "Preset";
		if (ReadJsonFloat(json, presetKey.c_str(), value))
			preset = std::isfinite(value) && value >= 0.0f && value < std::size(kResourceDecisionPresets) &&
				std::floor(value) == value ? static_cast<int>(value) : -1;
		else
		{
			preset = -1;
			for (int candidate = 0; candidate < static_cast<int>(std::size(kResourceDecisionPresets)); ++candidate)
				if (MatchesResourcePreset(m_spacingSettings.aiUtilityWeights[style].resourceDecision, candidate))
				{ preset = candidate; break; }
		}
		if (!MatchesResourcePreset(m_spacingSettings.aiUtilityWeights[style].resourceDecision, preset)) preset = -1;
	}
	ReadJsonFloat(json, "aiRetreatDistance", m_spacingSettings.aiRetreatDistance);
	ReadJsonFloat(json, "aiDodgeDistance", m_spacingSettings.aiDodgeDistance);
	ReadJsonFloat(json, "resourceInterval", m_spacingSettings.resourceInterval);
	ReadJsonFloat(json, "resourceModelScale", m_spacingSettings.resourceModelScale);
	ReadJsonFloat(json, "resourceModelOffsetY", m_spacingSettings.resourceModelOffsetY);
	ReadJsonFloat(json, "resourceRiseDistance", m_spacingSettings.resourceRiseDistance);
	ReadJsonFloat(json, "resourcePreviewSeconds", m_spacingSettings.resourcePreviewSeconds);
	ReadJsonFloat(json, "resourcePreviewScale", m_spacingSettings.resourcePreviewScale);
	ReadJsonFloat(json, "resourceAppearSeconds", m_spacingSettings.resourceAppearSeconds);
	ReadJsonFloat(json, "qWindup", m_spacingSettings.qWindup);
	ReadJsonFloat(json, "qAnimationSpeed", m_spacingSettings.qAnimationSpeed);
	ReadJsonFloat(json, "qReleaseTiming", m_spacingSettings.qReleaseTiming);
	ReadJsonFloat(json, "qRecovery", m_spacingSettings.qRecovery);
	ReadJsonFloat(json, "qRecoilAnimationSpeed", m_spacingSettings.qRecoilAnimationSpeed);
	ReadJsonFloat(json, "qTransitionSeconds", m_spacingSettings.qTransitionSeconds);
	ReadJsonFloat(json, "attackTransitionSeconds", m_spacingSettings.attackTransitionSeconds);
	ReadJsonFloat(json, "attackEntryTransitionSeconds", m_spacingSettings.attackEntryTransitionSeconds);
	ReadJsonFloat(json, "qEntryTransitionSeconds", m_spacingSettings.qEntryTransitionSeconds);
	ReadJsonFloat(json, "locomotionTransitionSeconds", m_spacingSettings.locomotionTransitionSeconds);
	ReadJsonFloat(json, "qCooldown", m_spacingSettings.qCooldown);
	ReadJsonFloat(json, "qRange", m_spacingSettings.qRange);
	ReadJsonFloat(json, "qProjectileSpeed", m_spacingSettings.qProjectileSpeed);
	ReadJsonFloat(json, "qArrowModelScale", m_spacingSettings.qArrowModelScale);
	if (ReadJsonFloat(json, "showQArrowPreview", value)) m_spacingSettings.showQArrowPreview = value >= 0.5f;
	ReadJsonFloat(json, "qWidth", m_spacingSettings.qWidth);
	ReadJsonFloat(json, "qHitboxDisplayRadiusScale", m_spacingSettings.qHitboxDisplayRadiusScale);
	ReadJsonFloat(json, "qHitboxDisplayLengthScale", m_spacingSettings.qHitboxDisplayLengthScale);
	ReadJsonFloat(json, "qHitboxDisplayYawDegrees", m_spacingSettings.qHitboxDisplayYawDegrees);
	ReadJsonFloat(json, "qHitboxDisplayPitchDegrees", m_spacingSettings.qHitboxDisplayPitchDegrees);
	if (ReadJsonFloat(json, "qDamage", value)) m_spacingSettings.qDamage = static_cast<int>(value <= 5 ? 100 : value);
	if (ReadJsonFloat(json, "showQTelegraph", value)) m_spacingSettings.showQTelegraph = value >= 0.5f;
	/** @details （詳細）保存項目がない旧設定では、従来の照準画像と光の見た目を初期値として使う。 */
	ReadJsonFloat(json,"qAimOpacity",m_spacingSettings.qAimOpacity);
	ReadJsonFloat(json,"qAimFlowSpeed",m_spacingSettings.qAimFlowSpeed);
	ReadJsonFloat(json,"qAimFlowOpacity",m_spacingSettings.qAimFlowOpacity);
	if (ReadJsonFloat(json, "showQProjectile", value)) m_spacingSettings.showQProjectile = value >= 0.5f;
	if (ReadJsonFloat(json, "showQHitbox", value)) m_spacingSettings.showQHitbox = value >= 0.5f;
	if (ReadJsonFloat(json, "showAutoProjectileHitbox", value)) m_spacingSettings.showAutoProjectileHitbox = value >= 0.5f;
	if (ReadJsonFloat(json, "showAutoAttackTelegraph", value)) m_spacingSettings.showAutoAttackTelegraph = value >= 0.5f;
	if (ReadJsonFloat(json, "showResourceAttackTelegraph", value)) m_spacingSettings.showResourceAttackTelegraph = value >= 0.5f;
	if (ReadJsonFloat(json, "showAttackTargetMarker", value)) m_spacingSettings.showAttackTargetMarker = value >= 0.5f;
	if (ReadJsonFloat(json, "showEnemyAttackTargetMarker", value)) m_spacingSettings.showEnemyAttackTargetMarker = value >= 0.5f;
	if (ReadJsonFloat(json, "territoryPenaltyEnabled", value)) m_spacingSettings.territoryPenaltyEnabled = value >= 0.5f;
	ReadJsonFloat(json, "territoryGraceSeconds", m_spacingSettings.territoryGraceSeconds);
	ReadJsonFloat(json, "aiDodgeAttackPenalty", m_spacingSettings.aiDodgeAttackPenalty);
	ReadJsonFloat(json, "aiDodgeTerritoryPenalty", m_spacingSettings.aiDodgeTerritoryPenalty);
	ReadJsonFloat(json, "aiTerritorySafetySeconds", m_spacingSettings.aiTerritorySafetySeconds);
	ReadJsonFloat(json, "territoryDamageInterval", m_spacingSettings.territoryDamageInterval);
	if (ReadJsonFloat(json, "territoryDamage", value)) m_spacingSettings.territoryDamage = static_cast<int>(value <= 5 ? 100 : value);
	ReadJsonFloat(json, "territoryBoundaryX", m_spacingSettings.territoryBoundaryX);
	if (ReadJsonFloat(json, "arenaMap", value)) m_spacingSettings.arenaMap.map = value >= 0.5f ? 1 : 0;
	ReadJsonFloat(json, "arenaLeftFraction", m_spacingSettings.arenaMap.leftFraction);
	ReadJsonFloat(json, "arenaRightFraction", m_spacingSettings.arenaMap.rightFraction);
	m_spacingSettings.arenaMap.leftFraction = std::clamp(m_spacingSettings.arenaMap.leftFraction, 0.0f, 0.5f);
	m_spacingSettings.arenaMap.rightFraction = std::clamp(m_spacingSettings.arenaMap.rightFraction, 0.5f, 1.0f);
	m_spacingSettings.hp = std::clamp(m_spacingSettings.hp, 100, 2000);
	m_spacingSettings.playerMoveSpeed = std::clamp(m_spacingSettings.playerMoveSpeed, 50.0f, 500.0f);
	m_spacingSettings.enemyMoveSpeed = std::clamp(m_spacingSettings.enemyMoveSpeed, 50.0f, 500.0f);
	m_spacingSettings.autoProjectileSpeed = std::clamp(m_spacingSettings.autoProjectileSpeed, 100.0f, 1800.0f);
	m_spacingSettings.autoArrowModelScale = std::isfinite(m_spacingSettings.autoArrowModelScale)
		? std::clamp(m_spacingSettings.autoArrowModelScale, 0.25f, 3.0f) : 1.0f;
	m_spacingSettings.autoProjectileHitRadius = std::isfinite(m_spacingSettings.autoProjectileHitRadius)
		? std::clamp(m_spacingSettings.autoProjectileHitRadius, 0.5f, 50.0f) : 5.0f;
	m_spacingSettings.autoArrowGlowScale = std::isfinite(m_spacingSettings.autoArrowGlowScale)
		? std::clamp(m_spacingSettings.autoArrowGlowScale, 0.0f, 3.0f) : 1.0f;
	m_spacingSettings.autoArrowGlowIntensity = std::isfinite(m_spacingSettings.autoArrowGlowIntensity)
		? std::clamp(m_spacingSettings.autoArrowGlowIntensity, 0.0f, 3.0f) : 1.0f;
	m_spacingSettings.playerAutoAimHeight = std::clamp(m_spacingSettings.playerAutoAimHeight, 0.0f, 120.0f);
	m_spacingSettings.enemyAutoAimHeight = std::clamp(m_spacingSettings.enemyAutoAimHeight, 0.0f, 120.0f);
	m_spacingSettings.aiReaction = std::clamp(m_spacingSettings.aiReaction, 0.0f, 0.6f);
	m_spacingSettings.aiCommitment = std::clamp(m_spacingSettings.aiCommitment, 0.1f, 1.5f);
	m_spacingSettings.aiStyle = std::clamp(m_spacingSettings.aiStyle, 0, 3);
	m_spacingSettings.aiController = std::clamp(m_spacingSettings.aiController, 0, 2);
	m_spacingSettings.aiRetreatDistance = std::clamp(m_spacingSettings.aiRetreatDistance, 20.0f, 300.0f);
	m_spacingSettings.aiDodgeDistance = std::clamp(m_spacingSettings.aiDodgeDistance, 20.0f, 250.0f);
	m_spacingSettings.resourceInterval = std::clamp(m_spacingSettings.resourceInterval, 0.5f, 30.0f);
	m_spacingSettings.resourceModelScale = std::clamp(m_spacingSettings.resourceModelScale, 0.1f, 2.0f);
	m_spacingSettings.resourceModelOffsetY = std::clamp(m_spacingSettings.resourceModelOffsetY, -100.0f, 100.0f);
	m_spacingSettings.resourceRiseDistance = std::clamp(m_spacingSettings.resourceRiseDistance, 0.0f, 150.0f);
	m_spacingSettings.resourcePreviewSeconds = std::clamp(m_spacingSettings.resourcePreviewSeconds, 0.0f, 10.0f);
	m_spacingSettings.resourcePreviewScale = std::clamp(m_spacingSettings.resourcePreviewScale, 0.05f, 1.0f);
	m_spacingSettings.resourceAppearSeconds = std::clamp(m_spacingSettings.resourceAppearSeconds, 0.0f, 3.0f);
	m_spacingSettings.attackRange = std::clamp(m_spacingSettings.attackRange, 50.0f, 500.0f);
	/** @details （詳細）壊れた設定値や非有限値は初期値へ戻し、時間は0除算しない範囲へ収める。 */
	const auto validRangeSetting=[](float value,float fallback,float low,float high)
	{ return std::isfinite(value) ? std::clamp(value,low,high) : fallback; };
	m_spacingSettings.playerRangeOpacity=validRangeSetting(m_spacingSettings.playerRangeOpacity,0.75f,0.0f,1.0f);
	m_spacingSettings.enemyRangeOpacity=validRangeSetting(m_spacingSettings.enemyRangeOpacity,0.45f,0.0f,1.0f);
	m_spacingSettings.rangeFillOpacity=validRangeSetting(m_spacingSettings.rangeFillOpacity,0.16f,0.0f,1.0f);
	m_spacingSettings.rangeFillSeconds=validRangeSetting(m_spacingSettings.rangeFillSeconds,0.4f,0.05f,3.0f);
	m_spacingSettings.enemyRangeHighlight=validRangeSetting(m_spacingSettings.enemyRangeHighlight,1.0f,0.0f,1.0f);
	/** @details （詳細）非有限値を初期値へ戻し、不透明度と速度をUIと同じ範囲へ制限する。 */
	m_spacingSettings.qAimOpacity=validRangeSetting(m_spacingSettings.qAimOpacity,0.78f,0.0f,1.0f);
	m_spacingSettings.qAimFlowSpeed=validRangeSetting(m_spacingSettings.qAimFlowSpeed,1.0f,0.0f,4.0f);
	m_spacingSettings.qAimFlowOpacity=validRangeSetting(m_spacingSettings.qAimFlowOpacity,0.22f,0.0f,1.0f);
	m_spacingSettings.playerHitRadiusScale = std::clamp(m_spacingSettings.playerHitRadiusScale, 0.25f, 2.0f);
	m_spacingSettings.enemyHitRadiusScale = std::clamp(m_spacingSettings.enemyHitRadiusScale, 0.25f, 2.0f);
	m_spacingSettings.playerHitAxisLength = std::clamp(m_spacingSettings.playerHitAxisLength, 0.0f, 120.0f);
	m_spacingSettings.enemyHitAxisLength = std::clamp(m_spacingSettings.enemyHitAxisLength, 0.0f, 120.0f);
	m_spacingSettings.playerHitOffsetY = std::clamp(m_spacingSettings.playerHitOffsetY, -60.0f, 60.0f);
	m_spacingSettings.enemyHitOffsetY = std::clamp(m_spacingSettings.enemyHitOffsetY, -60.0f, 60.0f);
	m_spacingSettings.attackCycle = std::clamp(m_spacingSettings.attackCycle, 0.2f, 3.0f);
	m_spacingSettings.enemyAttackCycle = std::clamp(m_spacingSettings.enemyAttackCycle, 0.2f, 3.0f);
	m_spacingSettings.enemyTerritoryAttackCycle = std::clamp(m_spacingSettings.enemyTerritoryAttackCycle, 0.2f, 5.0f);
	m_spacingSettings.qWindup = std::clamp(m_spacingSettings.qWindup, 0.0f, 2.5f);
	m_spacingSettings.qAnimationSpeed = std::clamp(m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f);
	m_spacingSettings.qReleaseTiming = std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f);
	m_spacingSettings.qRecovery = std::clamp(m_spacingSettings.qRecovery, 0.0f, 3.0f);
	m_spacingSettings.qRecoilAnimationSpeed = std::clamp(m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f);
	m_spacingSettings.qTransitionSeconds = std::clamp(m_spacingSettings.qTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.attackTransitionSeconds = std::clamp(m_spacingSettings.attackTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.attackEntryTransitionSeconds = std::clamp(m_spacingSettings.attackEntryTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.qEntryTransitionSeconds = std::clamp(m_spacingSettings.qEntryTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.locomotionTransitionSeconds = std::clamp(m_spacingSettings.locomotionTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.qCooldown = std::clamp(m_spacingSettings.qCooldown, 0.0f, 10.0f);
	m_spacingSettings.qRange = std::clamp(m_spacingSettings.qRange, 50.0f, 600.0f);
	m_spacingSettings.qProjectileSpeed = std::clamp(m_spacingSettings.qProjectileSpeed, 100.0f, 1800.0f);
	m_spacingSettings.qArrowModelScale = std::isfinite(m_spacingSettings.qArrowModelScale)
		? std::clamp(m_spacingSettings.qArrowModelScale, 0.25f, 3.0f) : 1.0f;
	m_spacingSettings.qWidth = std::clamp(m_spacingSettings.qWidth, 1.0f, 100.0f);
	m_spacingSettings.qHitboxDisplayRadiusScale = std::isfinite(m_spacingSettings.qHitboxDisplayRadiusScale)
		? std::clamp(m_spacingSettings.qHitboxDisplayRadiusScale, 0.1f, 3.0f) : 1.0f;
	m_spacingSettings.qHitboxDisplayLengthScale = std::isfinite(m_spacingSettings.qHitboxDisplayLengthScale)
		? std::clamp(m_spacingSettings.qHitboxDisplayLengthScale, 0.1f, 5.0f) : 1.0f;
	m_spacingSettings.qHitboxDisplayYawDegrees = std::isfinite(m_spacingSettings.qHitboxDisplayYawDegrees)
		? std::clamp(m_spacingSettings.qHitboxDisplayYawDegrees, -180.0f, 180.0f) : 0.0f;
	m_spacingSettings.qHitboxDisplayPitchDegrees = std::isfinite(m_spacingSettings.qHitboxDisplayPitchDegrees)
		? std::clamp(m_spacingSettings.qHitboxDisplayPitchDegrees, -180.0f, 180.0f) : 0.0f;
	m_spacingSettings.qDamage = std::clamp(m_spacingSettings.qDamage, 1, 500);
	m_spacingSettings.territoryGraceSeconds = std::clamp(m_spacingSettings.territoryGraceSeconds, 0.0f, 20.0f);
	m_spacingSettings.aiDodgeAttackPenalty = std::clamp(m_spacingSettings.aiDodgeAttackPenalty, 0.0f, 1000.0f);
	m_spacingSettings.aiDodgeTerritoryPenalty = std::clamp(m_spacingSettings.aiDodgeTerritoryPenalty, 0.0f, 1000.0f);
	m_spacingSettings.aiTerritorySafetySeconds = std::clamp(m_spacingSettings.aiTerritorySafetySeconds, 0.0f, 3.0f);
	m_spacingSettings.territoryDamageInterval = std::clamp(m_spacingSettings.territoryDamageInterval, 0.1f, 10.0f);
	m_spacingSettings.territoryDamage = std::clamp(m_spacingSettings.territoryDamage, 1, 500);
	return true;
}

bool BattleScene::SaveSpacingSettings() const
{
	const auto settingsPath = RuntimePaths::Settings("spacing_match_settings.json");
	std::ofstream output(RuntimePaths::TemporarySettings(settingsPath), std::ios::binary | std::ios::trunc);
	if (!output) return false;
	/** @details （詳細）位置の小数調整を保存後も保つため、小数点以下6桁で書き出す。 */
	output << std::fixed << std::setprecision(6)
		<< "{\n";
	/** @details （詳細）秒読み・開戦の表示設定も、既存の対戦設定と同じ一時ファイルへ保存する。 */
	const auto countdown=m_spacingSettings.countdown.Validated();
	output<<"  \"battleSeVolume\": "<<(std::isfinite(m_spacingSettings.seVolume) ? std::clamp(m_spacingSettings.seVolume,0.f,1.f) : 1.f)<<",\n";
	output<<"  \"battleCountdownX\": "<<countdown.countdownX<<",\n"
		<<"  \"battleCountdownY\": "<<countdown.countdownY<<",\n"
		<<"  \"battleCountdownScale\": "<<countdown.countdownScale<<",\n"
		<<"  \"battleStartX\": "<<countdown.startX<<",\n"
		<<"  \"battleStartY\": "<<countdown.startY<<",\n"
		<<"  \"battleStartScale\": "<<countdown.startScale<<",\n"
		<<"  \"battleCountdownDigitPopStrength\": "<<countdown.digitPopStrength<<",\n"
		<<"  \"battleCountdownLightStrength\": "<<countdown.countdownLightStrength<<",\n"
		<<"  \"battleStartLightStrength\": "<<countdown.startLightStrength<<",\n"
		<<"  \"battleCountdownVolume\": "<<countdown.countdownVolume<<",\n"
		<<"  \"battleStartVolume\": "<<countdown.startVolume<<",\n";
	/** @details （詳細）勝利と敗北を独立したキーで保存し、AIや他のUIの調整値も従来どおり一緒に保存する。 */
	for (int side=0;side<2;++side)
	{
		const auto settings=m_spacingSettings.battleEnding[side].Validated(side==0);
		const std::string prefix=side==0 ? "battleEndingVictory" : "battleEndingDefeat";
		output<<"  \""<<prefix<<"BlurStrength\": "<<settings.blurStrength<<",\n"
			<<"  \""<<prefix<<"PopScale\": "<<settings.popScale<<",\n"
			<<"  \""<<prefix<<"EnterSeconds\": "<<settings.enterSeconds<<",\n"
			<<"  \""<<prefix<<"HoldSeconds\": "<<settings.holdSeconds<<",\n"
			<<"  \""<<prefix<<"ExitSeconds\": "<<settings.exitSeconds<<",\n"
			<<"  \""<<prefix<<"Volume\": "<<settings.volume<<",\n";
	}
	/** @details （詳細）簡単操作・通常操作の配置を独立したキーでまとめて保存する。 */
	for (int mode=0;mode<2;++mode)
	{
		const auto& layout=m_spacingSettings.controlGuides[mode];
		const std::string prefix="controlGuide"+std::to_string(mode);
		const auto write=[&](const std::string& suffix,float value)
		{
			output<<"  \""<<prefix<<suffix<<"\": "<<value<<",\n";
		};
		write("Visible",layout.visible ? 1.f : 0.f);
		write("X",layout.offset.x); write("Y",layout.offset.y); write("Scale",layout.scale);
		write("BackgroundVisible",layout.backgroundVisible ? 1.f : 0.f);
		write("BackgroundX",layout.backgroundOffset.x); write("BackgroundY",layout.backgroundOffset.y);
		write("BackgroundWidth",layout.backgroundSize.x); write("BackgroundHeight",layout.backgroundSize.y);
		for (int i=0;i<4;++i)
		{
			const auto& part=layout.parts[i];
			const std::string key="Part"+std::to_string(i);
			write(key+"Visible",part.visible ? 1.f : 0.f);
			write(key+"X",part.offset.x); write(key+"Y",part.offset.y); write(key+"Scale",part.scale);
			write(key+"IconX",part.iconOffset.x); write(key+"IconY",part.iconOffset.y); write(key+"IconScale",part.iconScale);
			write(key+"TextX",part.textOffset.x); write(key+"TextY",part.textOffset.y); write(key+"TextScale",part.textScale);
			write(key+"PlusScale",part.plusScale);
			write(key+"AKeyX",part.aKeyOffset.x); write(key+"AKeyY",part.aKeyOffset.y);
			write(key+"PlusX",part.plusOffset.x); write(key+"PlusY",part.plusOffset.y);
			write(key+"LeftMouseX",part.leftMouseOffset.x); write(key+"LeftMouseY",part.leftMouseOffset.y);
		}
	}
	for (int side=0;side<2;++side)
	{
		const auto& layout=m_spacingSettings.overheadLayout[side];
		const std::string key="overheadLayout"+std::to_string(side);
		output<<"  \""<<key<<"X\": "<<layout.offset.x<<",\n"
			<<"  \""<<key<<"Y\": "<<layout.offset.y<<",\n"
			<<"  \""<<key<<"Origin\": "<<(layout.showOrigin ? 1 : 0)<<",\n"
			<<"  \""<<key<<"Bounds\": "<<(layout.showBounds ? 1 : 0)<<",\n";
	}
	for (int side=0;side<2;++side) for (int part=0;part<4;++part)
	{
		const auto& item=m_spacingSettings.overhead[side][part];
		const std::string key="overhead"+std::to_string(side)+"Part"+std::to_string(part);
		output<<"  \""<<key<<"Visible\": "<<(item.visible ? 1 : 0)<<",\n"
			<<"  \""<<key<<"X\": "<<item.offset.x<<",\n"
			<<"  \""<<key<<"Y\": "<<item.offset.y<<",\n"
			<<"  \""<<key<<"Scale\": "<<item.scale<<",\n";
		if (part==3)
			output<<"  \""<<key<<"WidthScale\": "<<item.frameSize.x<<",\n"
				<<"  \""<<key<<"HeightScale\": "<<item.frameSize.y<<",\n";
	}
	for (std::size_t i = 0; i < m_spacingSettings.overlay.size(); ++i)
	{
		const auto& line = m_spacingSettings.overlay[i];
		const std::string base = std::string("overlay_") + kOverlaySettingNames[i];
		output << "  \"" << base << "_text\": \"" << EscapeJsonString(line.text) << "\",\n";
		for (int channel = 0; channel < 4; ++channel)
			output << "  \"" << base << "_" << "rgba"[channel] << "\": " << line.color[channel] << ",\n";
	}
	output
		<< "  \"minimumCameraZoom\": " << m_spacingSettings.minimumCameraZoom << ",\n"
		<< "  \"playerGaugeOffsetX\": " << m_spacingSettings.playerGaugeOffset.x << ",\n"
		<< "  \"playerGaugeOffsetY\": " << m_spacingSettings.playerGaugeOffset.y << ",\n"
		<< "  \"enemyGaugeOffsetX\": " << m_spacingSettings.enemyGaugeOffset.x << ",\n"
		<< "  \"enemyGaugeOffsetY\": " << m_spacingSettings.enemyGaugeOffset.y << ",\n"
		<< "  \"playerGaugeWidth\": " << m_spacingSettings.playerGaugeScale.x << ",\n"
		<< "  \"playerGaugeHeight\": " << m_spacingSettings.playerGaugeScale.y << ",\n"
		<< "  \"enemyGaugeWidth\": " << m_spacingSettings.enemyGaugeScale.x << ",\n"
		<< "  \"enemyGaugeHeight\": " << m_spacingSettings.enemyGaugeScale.y << ",\n"
		<< "  \"arenaShowForest\": " << (m_spacingSettings.arenaBackdrop.showForest ? 1 : 0) << ",\n"
		<< "  \"arenaShowShadow\": " << (m_spacingSettings.arenaBackdrop.showShadow ? 1 : 0) << ",\n"
		<< "  \"arenaShowMist\": " << (m_spacingSettings.arenaBackdrop.showMist ? 1 : 0) << ",\n"
		<< "  \"arenaForestBrightness\": " << m_spacingSettings.arenaBackdrop.brightness << ",\n"
		<< "  \"arenaForestScale\": " << m_spacingSettings.arenaBackdrop.forestScale << ",\n"
		<< "  \"arenaShadowOpacity\": " << m_spacingSettings.arenaBackdrop.shadowOpacity << ",\n"
		<< "  \"arenaMistDensity\": " << m_spacingSettings.arenaBackdrop.mistDensity << ",\n"
		<< "  \"arenaSlopeHeight\": " << m_spacingSettings.arenaSlopeHeight << ",\n"
		<< "  \"arenaSlopeWidth\": " << m_spacingSettings.arenaSlopeWidth << ",\n"
		<< "  \"showTerritoryRing\": " << (m_spacingSettings.showTerritoryRing ? 1 : 0) << ",\n"
		<< "  \"showTerritoryEdgeWarning\": " << (m_spacingSettings.showTerritoryEdgeWarning ? 1 : 0) << ",\n"
		<< "  \"territoryWarningR\": " << m_spacingSettings.territoryWarningColor[0] << ",\n"
		<< "  \"territoryWarningG\": " << m_spacingSettings.territoryWarningColor[1] << ",\n"
		<< "  \"territoryWarningB\": " << m_spacingSettings.territoryWarningColor[2] << ",\n"
		<< "  \"territoryEdgeR\": " << m_spacingSettings.territoryEdgeColor[0] << ",\n"
		<< "  \"territoryEdgeG\": " << m_spacingSettings.territoryEdgeColor[1] << ",\n"
		<< "  \"territoryEdgeB\": " << m_spacingSettings.territoryEdgeColor[2] << ",\n"
		<< "  \"territoryRingOpacity\": " << m_spacingSettings.territoryRingOpacity << ",\n"
		<< "  \"territoryEdgeOpacity\": " << m_spacingSettings.territoryEdgeOpacity << ",\n"
		<< "  \"showDepthShadow\": " << (m_spacingSettings.showDepthShadow ? 1 : 0) << ",\n"
		<< "  \"depthShadowOpacity\": " << m_spacingSettings.depthShadowOpacity << ",\n"
		<< "  \"depthShadowScale\": " << m_spacingSettings.depthShadowScale << ",\n"
		<< "  \"showFootShadow\": " << (m_spacingSettings.showFootShadow ? 1 : 0) << ",\n"
		<< "  \"footShadowOpacity\": " << m_spacingSettings.footShadowOpacity << ",\n"
		<< "  \"footShadowRadius\": " << m_spacingSettings.footShadowRadius << ",\n"
		<< "  \"shadowLightAzimuth\": " << m_spacingSettings.shadowLightAzimuth << ",\n"
		<< "  \"shadowLightElevation\": " << m_spacingSettings.shadowLightElevation << ",\n"
		<< "  \"hudScale\": " << m_spacingSettings.hudScale << ",\n"
		<< "  \"hudPlayerOffsetX\": " << m_spacingSettings.hudPlayerOffsetX << ",\n"
		<< "  \"hudPlayerOffsetY\": " << m_spacingSettings.hudPlayerOffsetY << ",\n"
		<< "  \"hudEnemyOffsetX\": " << m_spacingSettings.hudEnemyOffsetX << ",\n"
		<< "  \"hudEnemyOffsetY\": " << m_spacingSettings.hudEnemyOffsetY << ",\n"
		<< "  \"qHudOffsetX\": " << m_spacingSettings.qHudOffsetX << ",\n"
		<< "  \"qHudOffsetY\": " << m_spacingSettings.qHudOffsetY << ",\n"
		<< "  \"qHudScale\": " << m_spacingSettings.qHudScale << ",\n"
		<< "  \"hp\": " << m_spacingSettings.hp << ",\n"
		<< "  \"playerMoveSpeed\": " << m_spacingSettings.playerMoveSpeed << ",\n"
		<< "  \"enemyMoveSpeed\": " << m_spacingSettings.enemyMoveSpeed << ",\n"
		<< "  \"autoProjectileSpeed\": " << m_spacingSettings.autoProjectileSpeed << ",\n"
		<< "  \"autoArrowModelScale\": " << m_spacingSettings.autoArrowModelScale << ",\n"
		<< "  \"autoProjectileHitRadius\": " << m_spacingSettings.autoProjectileHitRadius << ",\n"
		<< "  \"autoArrowGlowScale\": " << m_spacingSettings.autoArrowGlowScale << ",\n"
		<< "  \"autoArrowGlowIntensity\": " << m_spacingSettings.autoArrowGlowIntensity << ",\n"
		<< "  \"showAutoArrowPreview\": " << (m_spacingSettings.showAutoArrowPreview ? 1 : 0) << ",\n"
		<< "  \"playerAutoSpawnX\": " << m_spacingSettings.playerAutoSpawnOffset.x << ",\n"
		<< "  \"playerAutoSpawnY\": " << m_spacingSettings.playerAutoSpawnOffset.y << ",\n"
		<< "  \"playerAutoSpawnZ\": " << m_spacingSettings.playerAutoSpawnOffset.z << ",\n"
		<< "  \"enemyAutoSpawnX\": " << m_spacingSettings.enemyAutoSpawnOffset.x << ",\n"
		<< "  \"enemyAutoSpawnY\": " << m_spacingSettings.enemyAutoSpawnOffset.y << ",\n"
		<< "  \"enemyAutoSpawnZ\": " << m_spacingSettings.enemyAutoSpawnOffset.z << ",\n"
		<< "  \"playerQSpawnX\": " << m_spacingSettings.playerQSpawnOffset.x << ",\n"
		<< "  \"playerQSpawnY\": " << m_spacingSettings.playerQSpawnOffset.y << ",\n"
		<< "  \"playerQSpawnZ\": " << m_spacingSettings.playerQSpawnOffset.z << ",\n"
		<< "  \"enemyQSpawnX\": " << m_spacingSettings.enemyQSpawnOffset.x << ",\n"
		<< "  \"enemyQSpawnY\": " << m_spacingSettings.enemyQSpawnOffset.y << ",\n"
		<< "  \"enemyQSpawnZ\": " << m_spacingSettings.enemyQSpawnOffset.z << ",\n"
		<< "  \"playerAutoAimHeight\": " << m_spacingSettings.playerAutoAimHeight << ",\n"
		<< "  \"enemyAutoAimHeight\": " << m_spacingSettings.enemyAutoAimHeight << ",\n"
		<< "  \"attackRange\": " << m_spacingSettings.attackRange << ",\n"
		<< "  \"playerRangeOpacity\": " << m_spacingSettings.playerRangeOpacity << ",\n"
		<< "  \"enemyRangeOpacity\": " << m_spacingSettings.enemyRangeOpacity << ",\n"
		<< "  \"rangeFillOpacity\": " << m_spacingSettings.rangeFillOpacity << ",\n"
		<< "  \"rangeFillSeconds\": " << m_spacingSettings.rangeFillSeconds << ",\n"
		<< "  \"enemyRangeHighlight\": " << m_spacingSettings.enemyRangeHighlight << ",\n"
		<< "  \"playerRangeRotationEnabled\": " << (m_spacingSettings.rangeRotation[0].enabled ? 1 : 0) << ",\n"
		<< "  \"playerRangeRotationClockwise\": " << (m_spacingSettings.rangeRotation[0].clockwise ? 1 : 0) << ",\n"
		<< "  \"playerRangeRotationSeconds\": " << m_spacingSettings.rangeRotation[0].seconds << ",\n"
		<< "  \"enemyRangeRotationEnabled\": " << (m_spacingSettings.rangeRotation[1].enabled ? 1 : 0) << ",\n"
		<< "  \"enemyRangeRotationClockwise\": " << (m_spacingSettings.rangeRotation[1].clockwise ? 1 : 0) << ",\n"
		<< "  \"enemyRangeRotationSeconds\": " << m_spacingSettings.rangeRotation[1].seconds << ",\n"
		<< "  \"playerHitRadiusScale\": " << m_spacingSettings.playerHitRadiusScale << ",\n"
		<< "  \"enemyHitRadiusScale\": " << m_spacingSettings.enemyHitRadiusScale << ",\n"
		<< "  \"playerHitAxisLength\": " << m_spacingSettings.playerHitAxisLength << ",\n"
		<< "  \"enemyHitAxisLength\": " << m_spacingSettings.enemyHitAxisLength << ",\n"
		<< "  \"playerHitOffsetY\": " << m_spacingSettings.playerHitOffsetY << ",\n"
		<< "  \"enemyHitOffsetY\": " << m_spacingSettings.enemyHitOffsetY << ",\n"
		<< "  \"showPlayerHitCapsule\": " << (m_drawPlayerBS ? 1 : 0) << ",\n"
		<< "  \"showEnemyHitCapsule\": " << (m_drawEnemyBS ? 1 : 0) << ",\n"
		<< "  \"attackCycle\": " << m_spacingSettings.attackCycle << ",\n"
		<< "  \"enemyAttackCycle\": " << m_spacingSettings.enemyAttackCycle << ",\n"
		<< "  \"enemyTerritoryAttackCycle\": " << m_spacingSettings.enemyTerritoryAttackCycle << ",\n"
		<< "  \"playerAttackPrepareRatio\": " << m_spacingSettings.playerAttackPhases.prepare << ",\n"
		<< "  \"playerAttackCommitRatio\": " << m_spacingSettings.playerAttackPhases.commit << ",\n"
		<< "  \"playerAttackRecoveryRatio\": " << m_spacingSettings.playerAttackPhases.recovery << ",\n"
		<< "  \"enemyAttackPrepareRatio\": " << m_spacingSettings.enemyAttackPhases.prepare << ",\n"
		<< "  \"enemyAttackCommitRatio\": " << m_spacingSettings.enemyAttackPhases.commit << ",\n"
		<< "  \"enemyAttackRecoveryRatio\": " << m_spacingSettings.enemyAttackPhases.recovery << ",\n"
		<< "  \"aiReaction\": " << m_spacingSettings.aiReaction << ",\n"
		<< "  \"aiCommitment\": " << m_spacingSettings.aiCommitment << ",\n"
		<< "  \"aiStyle\": " << m_spacingSettings.aiStyle << ",\n"
		<< "  \"aiController\": " << m_spacingSettings.aiController << ",\n"
		<< "  \"aiPersonality\": " << std::clamp(m_spacingSettings.aiPersonality, 0, 2) << ",\n"
		<< "  \"aiPersonalityTolerance\": " << AiPersonalitySelector::ClampTolerance(m_spacingSettings.aiPersonalityTolerance) << ",\n";
	for (std::size_t type = 0; type < m_spacingSettings.aiPersonalityProfiles.size(); ++type)
	{
		auto profile = m_spacingSettings.aiPersonalityProfiles[type];
		AiPersonalitySelector::Sanitize(profile, static_cast<int>(type));
		for (std::size_t rank = 0; rank < profile.priorities.size(); ++rank)
			output << "  \"aiPersonality" << type << "Priority" << rank << "\": " << static_cast<int>(profile.priorities[rank]) << ",\n";
	}
	output<<"  \"aiBehaviorEnabled\": "<<(m_spacingSettings.aiBehaviorEnabled ? 1 : 0)<<",\n"
		<<"  \"aiBehaviorType\": "<<m_spacingSettings.aiBehaviorType<<",\n";
	for(int type=0;type<3;++type) for(int field=0;field<6;++field)
		output<<"  \"aiBehavior"<<type<<kBehaviorKeys[field]<<"\": "<<(m_spacingSettings.aiBehaviors[type].*kBehaviorMembers[field])<<",\n";
	for (std::size_t style = 0; style < m_spacingSettings.aiUtilityWeights.size(); ++style)
	{
		for (std::size_t action = 0; action < std::size(kAiWeightFields); ++action)
		{
			output << "  \"aiUtility" << kAiWeightStyleNames[style] << kAiWeightActionNames[action]
				<< "Weight\": " << m_spacingSettings.aiUtilityWeights[style].*kAiWeightFields[action] << ",\n";
		}
		for (const auto& field : kResourceDecisionFields)
			output << "  \"aiResourceDecision" << kAiWeightStyleNames[style] << field.key << "\": "
				<< m_spacingSettings.aiUtilityWeights[style].resourceDecision.*field.member << ",\n";
		const int preset = m_spacingSettings.aiResourcePresets[style];
		output << "  \"aiResourceDecision" << kAiWeightStyleNames[style] << "Preset\": "
			<< (MatchesResourcePreset(m_spacingSettings.aiUtilityWeights[style].resourceDecision, preset) ? preset : -1) << ",\n";
	}
	output
		<< "  \"aiRetreatDistance\": " << m_spacingSettings.aiRetreatDistance << ",\n"
		<< "  \"aiDodgeDistance\": " << m_spacingSettings.aiDodgeDistance << ",\n"
		<< "  \"resourceInterval\": " << m_spacingSettings.resourceInterval << ",\n"
		<< "  \"resourceModelScale\": " << m_spacingSettings.resourceModelScale << ",\n"
		<< "  \"resourceModelOffsetY\": " << m_spacingSettings.resourceModelOffsetY << ",\n"
		<< "  \"resourceRiseDistance\": " << m_spacingSettings.resourceRiseDistance << ",\n"
		<< "  \"resourcePreviewSeconds\": " << m_spacingSettings.resourcePreviewSeconds << ",\n"
		<< "  \"resourcePreviewScale\": " << m_spacingSettings.resourcePreviewScale << ",\n"
		<< "  \"resourceAppearSeconds\": " << m_spacingSettings.resourceAppearSeconds << ",\n"
		<< "  \"qWindup\": " << m_spacingSettings.qWindup << ",\n"
		<< "  \"qAnimationSpeed\": " << m_spacingSettings.qAnimationSpeed << ",\n"
		<< "  \"qReleaseTiming\": " << m_spacingSettings.qReleaseTiming << ",\n"
		<< "  \"qRecovery\": " << m_spacingSettings.qRecovery << ",\n"
		<< "  \"qRecoilAnimationSpeed\": " << m_spacingSettings.qRecoilAnimationSpeed << ",\n"
		<< "  \"qTransitionSeconds\": " << m_spacingSettings.qTransitionSeconds << ",\n"
		<< "  \"attackTransitionSeconds\": " << m_spacingSettings.attackTransitionSeconds << ",\n"
		<< "  \"attackEntryTransitionSeconds\": " << m_spacingSettings.attackEntryTransitionSeconds << ",\n"
		<< "  \"qEntryTransitionSeconds\": " << m_spacingSettings.qEntryTransitionSeconds << ",\n"
		<< "  \"locomotionTransitionSeconds\": " << m_spacingSettings.locomotionTransitionSeconds << ",\n"
		<< "  \"qCooldown\": " << m_spacingSettings.qCooldown << ",\n"
		<< "  \"qRange\": " << m_spacingSettings.qRange << ",\n"
		<< "  \"qProjectileSpeed\": " << m_spacingSettings.qProjectileSpeed << ",\n"
		<< "  \"qArrowModelScale\": " << m_spacingSettings.qArrowModelScale << ",\n"
		<< "  \"showQArrowPreview\": " << (m_spacingSettings.showQArrowPreview ? 1 : 0) << ",\n"
		<< "  \"qWidth\": " << m_spacingSettings.qWidth << ",\n"
		<< "  \"qHitboxDisplayRadiusScale\": " << m_spacingSettings.qHitboxDisplayRadiusScale << ",\n"
		<< "  \"qHitboxDisplayLengthScale\": " << m_spacingSettings.qHitboxDisplayLengthScale << ",\n"
		<< "  \"qHitboxDisplayYawDegrees\": " << m_spacingSettings.qHitboxDisplayYawDegrees << ",\n"
		<< "  \"qHitboxDisplayPitchDegrees\": " << m_spacingSettings.qHitboxDisplayPitchDegrees << ",\n"
		<< "  \"qDamage\": " << m_spacingSettings.qDamage << ",\n"
		<< "  \"showQTelegraph\": " << (m_spacingSettings.showQTelegraph ? 1 : 0) << ",\n"
		<< "  \"qAimOpacity\": " << m_spacingSettings.qAimOpacity << ",\n"
		<< "  \"qAimFlowSpeed\": " << m_spacingSettings.qAimFlowSpeed << ",\n"
		<< "  \"qAimFlowOpacity\": " << m_spacingSettings.qAimFlowOpacity << ",\n"
		<< "  \"showQProjectile\": " << (m_spacingSettings.showQProjectile ? 1 : 0) << ",\n"
		<< "  \"showQHitbox\": " << (m_spacingSettings.showQHitbox ? 1 : 0) << ",\n"
		<< "  \"showAutoProjectileHitbox\": " << (m_spacingSettings.showAutoProjectileHitbox ? 1 : 0) << ",\n"
		<< "  \"showAutoAttackTelegraph\": " << (m_spacingSettings.showAutoAttackTelegraph ? 1 : 0) << ",\n"
		<< "  \"showResourceAttackTelegraph\": " << (m_spacingSettings.showResourceAttackTelegraph ? 1 : 0) << ",\n"
		<< "  \"showAttackTargetMarker\": " << (m_spacingSettings.showAttackTargetMarker ? 1 : 0) << ",\n"
		<< "  \"showEnemyAttackTargetMarker\": " << (m_spacingSettings.showEnemyAttackTargetMarker ? 1 : 0) << ",\n"
		<< "  \"territoryPenaltyEnabled\": " << (m_spacingSettings.territoryPenaltyEnabled ? 1 : 0) << ",\n"
		<< "  \"territoryGraceSeconds\": " << m_spacingSettings.territoryGraceSeconds << ",\n"
		<< "  \"aiDodgeAttackPenalty\": " << m_spacingSettings.aiDodgeAttackPenalty << ",\n"
		<< "  \"aiDodgeTerritoryPenalty\": " << m_spacingSettings.aiDodgeTerritoryPenalty << ",\n"
		<< "  \"aiTerritorySafetySeconds\": " << m_spacingSettings.aiTerritorySafetySeconds << ",\n"
		<< "  \"territoryDamageInterval\": " << m_spacingSettings.territoryDamageInterval << ",\n"
		<< "  \"territoryDamage\": " << m_spacingSettings.territoryDamage << ",\n"
		<< "  \"arenaMap\": " << m_spacingSettings.arenaMap.map << ",\n"
		<< "  \"arenaLeftFraction\": " << m_spacingSettings.arenaMap.leftFraction << ",\n"
		<< "  \"arenaRightFraction\": " << m_spacingSettings.arenaMap.rightFraction << ",\n"
		<< "  \"territoryBoundaryX\": " << m_spacingSettings.territoryBoundaryX << "\n"
		<< "}\n";
	return RuntimePaths::CommitSettings(output, settingsPath);
}

/** @brief （概要）描画回数やFPSに依存せず、一時的な戦闘反応を進める。
 * @param seconds （引数）前回更新から経過した秒数。 */
void BattleScene::UpdateCombatFeedback(float seconds)
{
	if (!std::isfinite(seconds) || seconds<=0) return;
	for (auto& sprite:m_feedbackSprites) sprite.age+=seconds;
	m_feedbackSprites.erase(std::remove_if(m_feedbackSprites.begin(),m_feedbackSprites.end(),
		[](const FeedbackSprite& s){return s.age>=s.lifetime;}),m_feedbackSprites.end());
	for (auto& timer:m_hitFeedback) timer=(std::max)(0.0f,timer-seconds);
	for (auto& side:m_resourceFeedback) for (auto& timer:side) timer=(std::max)(0.0f,timer-seconds);
	m_qUnavailableFeedback=(std::max)(0.0f,m_qUnavailableFeedback-seconds);
	m_qMissFeedback=(std::max)(0.0f,m_qMissFeedback-seconds);
}

/** @brief （概要）命中結果に対応した少数の画像演出を登録する。
 * @param kind （引数）0は通常命中、1はQ命中、2は資源片、3は空振りの消散。
 * @param position （引数）開始するワールド座標。
 * @param direction （引数）弾の方向。
 * @param fromPlayer （引数）攻撃者・取得者がプレイヤーか。 */
void BattleScene::AddCombatFeedback(int kind,const Vector3& position,const Vector3& direction,bool fromPlayer)
{
	const int count=kind==2 ? 5 : 1;
	for (int i=0;i<count;++i)
	{
		/** @details （詳細）連続命中でも演出が際限なく増えないよう、古い表示から上限96枚へ収める。 */
		if (m_feedbackSprites.size()>=96) m_feedbackSprites.erase(m_feedbackSprites.begin());
		FeedbackSprite sprite;
		sprite.kind=kind; sprite.position=position; sprite.direction=direction; sprite.fromPlayer=fromPlayer;
		sprite.lifetime=kind==2 ? 0.44f+i*0.035f : (kind==3 ? 0.3f : 0.24f);
		sprite.variant=i;
		m_feedbackSprites.push_back(sprite);
	}
}

/** @brief （概要）命中光、取得者へ向かう紫の欠片、Qの消散を現在のカメラで投影する。
 * @details （詳細）頭上UIより先に描き、カメラ移動中もワールド位置へ追従する。判定や移動は変更しない。 */
void BattleScene::DrawCombatFeedback()
{
	if (!m_player || !m_matchStarted) return;
	auto* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<=0 || viewport->Size.y<=0) return;
	const Matrix4x4 view=m_camera.GetViewMatrix(),vp=view*m_camera.GetProjMatrix();
	const Matrix4x4 billboard=utility::CaliculateBillBoardMtx(view);
	const Vector3 right(billboard._11,billboard._12,billboard._13);
	/** @brief （概要）カメラの背面・描画範囲外の奥行きを除いてワールド座標を画面へ写す。
	 * @param p （引数）ワールド座標。
	 * @param out （引数）変換した画面座標の出力先。
	 * @return （戻り値）有効な投影ならtrue。 */
	const auto project=[&](const Vector3& p,ImVec2& out)
	{
		const Vector4 clip=Vector4::Transform(Vector4(p.x,p.y,p.z,1),vp);
		if (clip.w<=0.0001f || clip.z<0 || clip.z>clip.w) return false;
		out=ImVec2(viewport->Pos.x+(clip.x/clip.w+1)*viewport->Size.x*.5f,
			viewport->Pos.y+(1-clip.y/clip.w)*viewport->Size.y*.5f);
		return std::isfinite(out.x) && std::isfinite(out.y);
	};
	const BossEnemy* boss=nullptr;
	for (const auto& e:m_enemies) if ((boss=dynamic_cast<const BossEnemy*>(e.get()))) break;
	auto* draw=ImGui::GetForegroundDrawList(viewport);
	draw->PushClipRect(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),true);
	/** @brief （概要）画像の縦横比を保った矩形を中心回転させて描く。
	 * @param texture （引数）透過付きの画像。
	 * @param center （引数）画面上の中心。
	 * @param width （引数）画面上の横幅。
	 * @param aspect （引数）高さを横幅で割った比。
	 * @param angle （引数）画面内の回転角度。
	 * @param alpha （引数）表示の不透明度。 */
	const auto quad=[&](CTexture& texture,ImVec2 center,float width,float aspect,float angle,float alpha)
	{
		if (!texture.GetShaderResourceView()) return;
		const float c=std::cos(angle),s=std::sin(angle),h=width*aspect;
		const auto point=[&](float x,float y){return ImVec2(center.x+x*c-y*s,center.y+x*s+y*c);};
		draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture.GetShaderResourceView()),
			point(-width*.5f,-h*.5f),point(width*.5f,-h*.5f),point(width*.5f,h*.5f),point(-width*.5f,h*.5f),
			ImVec2(0,0),ImVec2(1,0),ImVec2(1,1),ImVec2(0,1),IM_COL32(255,255,255,static_cast<int>(255*std::clamp(alpha,0.0f,1.0f))));
	};
	for (const auto& sprite:m_feedbackSprites)
	{
		const float t=std::clamp(sprite.age/sprite.lifetime,0.0f,1.0f);
		Vector3 position=sprite.position;
		if (sprite.kind==2)
		{
			if (!sprite.fromPlayer && !boss) continue;
			const Vector3 target=(sprite.fromPlayer ? m_player->getPos() : boss->getPos())+Vector3(0,22,0);
			const float f=std::clamp((t-.16f)/.84f,0.0f,1.0f),ease=f*f*(3-2*f);
			const float angle=sprite.variant*(2*PI/5);
			const Vector3 burst(std::cos(angle)*11,6+sprite.variant*1.5f,std::sin(angle)*11);
			position=Vector3::Lerp(sprite.position+burst*(std::min)(1.f,t/.16f),target,ease);
			position.y+=std::sin(PI*f)*8;
		}
		ImVec2 center,edge,direction;
		if (!project(position,center)) continue;
		const float worldWidth=sprite.kind==2 ? 28.f : (sprite.kind==0 ? 65.f : 90.f);
		if (!project(position+right*worldWidth,edge)) continue;
		float width=std::abs(edge.x-center.x);
		width=(std::min)(width,260.f*viewport->Size.y/720.f);
		if (width<1) continue;
		float angle=0;
		if (project(position+sprite.direction*20, direction))
			angle=std::atan2(direction.y-center.y,direction.x-center.x);
		if (sprite.kind==2)
			quad(m_combatFeedbackTextures[2],center,width*(1-.25f*t),1,(sprite.variant-2)*.3f+t*.6f,(std::min)(1.f,(1-t)*5));
		else if (sprite.kind==3)
		{
			/** @details （詳細）空振りは衝撃光を出さず、既存のQの流光を細い3本へほどいて消す。 */
			for (int i=-1;i<=1;++i)
			{
				const float spread=i*width*.12f*t;
				quad(m_qAimFlowTexture,ImVec2(center.x-std::sin(angle)*spread,center.y+std::cos(angle)*spread),
					width*(1-.55f*t),.07f,angle,.42f*(1-t));
			}
		}
		else
		{
			const float alpha=(1-t)*(1-t);
			quad(m_combatFeedbackTextures[sprite.kind],center,width*(.75f+.35f*t),sprite.kind==1 ? 962.f/1635 : 1,angle,alpha);
			if (sprite.kind==1)
				draw->AddText(ImGui::GetFont(),14.f*viewport->Size.y/720.f,ImVec2(center.x+8,center.y-18-10*t),
					IM_COL32(164,224,255,static_cast<int>(230*alpha)),"Q");
		}
	}
	/** @details （詳細）頭上Qを非表示にした設定でも準備中・空振りを区別できるよう、自分の上に短く補足する。 */
	if (!m_spacingSettings.overhead[0][2].visible && (m_qUnavailableFeedback>0 || m_qMissFeedback>0))
	{
		ImVec2 p;
		if (project(m_player->getPos()+Vector3(0,38,0),p))
		{
			const bool waiting=m_qUnavailableFeedback>0;
			const char* text=waiting ? UiUtf8(u8"Q 準備中") : UiUtf8(u8"Q 空振り");
			const float alpha=(waiting ? m_qUnavailableFeedback : m_qMissFeedback)/.65f;
			const float size=14.f*viewport->Size.y/720.f;
			const auto extent=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0,text);
			draw->AddText(ImGui::GetFont(),size,ImVec2(p.x-extent.x*.5f,p.y),
				waiting ? IM_COL32(255,222,145,static_cast<int>(255*alpha)) : IM_COL32(144,205,235,static_cast<int>(220*alpha)),text);
		}
	}
	draw->PopClipRect();
}

/** @brief （概要）HPバーの真上に資源5個と通常攻撃・Qの待ち時間を一列で表示する。
 * @details （詳細）HPバーと同じビルボード平面を投影し、カメラの移動・ズームに合わせて位置と大きさを求める。
 * 通常攻撃は開始時に確定した周期、Qは使用開始時の待ち時間を基準に円を進める。 */
void BattleScene::DrawOverheadStatus()
{
	/** @details （詳細）対戦開始前もカウントダウン中は両者の資源と待ち時間を表示する。
	 * 暗転や開始案内の段階では隠し、戦闘の更新開始タイミングは変えない。 */
	const bool countdown=!m_matchStarted && m_campaignIntroPhase==CampaignIntroPhase::Countdown &&
		(SceneManager::Campaign().directBattle || SceneManager::Campaign().encounterPending);
	if ((!m_matchStarted && !countdown) || !m_player) return;
	const ImGuiViewport* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<=0 || viewport->Size.y<=0) return;
	for (const auto& texture:m_overheadStatusTextures) if (!texture.GetShaderResourceView()) return;
	const Matrix4x4 view=m_camera.GetViewMatrix();
	const Matrix4x4 vp=view*m_camera.GetProjMatrix();
	const Matrix4x4 billboard=utility::CaliculateBillBoardMtx(view);
	const Vector3 right(billboard._11,billboard._12,billboard._13);
	const Vector3 up(billboard._21,billboard._22,billboard._23);
	const auto project=[&](const Vector3& p,ImVec2& result)
	{
		const Vector4 clip=Vector4::Transform(Vector4(p.x,p.y,p.z,1),vp);
		if (clip.w<=0.0001f || clip.z<0 || clip.z>clip.w) return false;
		result=ImVec2(viewport->Pos.x+(clip.x/clip.w+1)*viewport->Size.x*0.5f,
			viewport->Pos.y+(1-clip.y/clip.w)*viewport->Size.y*0.5f);
		return std::isfinite(result.x) && std::isfinite(result.y);
	};
	ImDrawList* draw=ImGui::GetForegroundDrawList();
	draw->PushClipRect(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),true);
	const auto drawStatus=[&](const HPBar* bar,int resources,float autoRemaining,float autoCycle,const PokeState& q,bool playerSide)
	{
		if (!bar) return;
		const Vector3 center=bar->GetPosition();
		ImVec2 left,rightEdge,top;
		if (!project(center-right*(bar->GetWidth()*0.5f),left) ||
			!project(center+right*(bar->GetWidth()*0.5f),rightEdge) ||
			!project(center+up*(bar->GetHeight()*0.5f),top)) return;
		const float barWidth=std::abs(rightEdge.x-left.x);
		if (barWidth<1) return;
		/** @details （詳細）HPバーへ被弾用の縁は重ねず、資源取得の強調に使う陣営だけを識別する。 */
		const int side=playerSide ? 0 : 1;
		const float rowWidth=barWidth*1.12f;
		const float iconSize=rowWidth*0.19f, gemSize=rowWidth*0.083f;
		const float middle=(left.x+rightEdge.x)*0.5f;
		const auto& layout=m_spacingSettings.overheadLayout[playerSide ? 0 : 1];
		const float rowY=top.y-iconSize-2.0f+layout.offset.y;
		const float x0=middle-rowWidth*0.5f+layout.offset.x;
		const auto& parts=m_spacingSettings.overhead[playerSide ? 0 : 1];
		const bool hasContents=parts[0].visible || parts[1].visible || parts[2].visible;
		/** @details （詳細）基準はHPバーの真上。全体補正をすべてのパーツへ共通に加える。 */
		if (layout.showOrigin)
		{
			const ImVec2 p(middle+layout.offset.x,top.y-2+layout.offset.y);
			draw->AddLine(ImVec2(p.x-7,p.y),ImVec2(p.x+7,p.y),IM_COL32(255,240,100,255),2);
			draw->AddLine(ImVec2(p.x,p.y-7),ImVec2(p.x,p.y+7),IM_COL32(255,240,100,255),2);
		}
		if (!hasContents && !parts[3].visible) return;
		/** @details （詳細）画像内の透明余白をUVで除き、枠・宝石・アイコンの配置を見た目に合わせる。 */
		const auto image=[&](int index,ImVec2 a,ImVec2 b,ImVec2 uv0,ImVec2 uv1,ImU32 color)
		{
			draw->AddImage(reinterpret_cast<ImTextureID>(m_overheadStatusTextures[index].GetShaderResourceView()),a,b,uv0,uv1,color);
			if (layout.showBounds) draw->AddRect(a,b,index==0 ? IM_COL32(255,210,80,255) : IM_COL32(90,230,255,255),0.0f,ImDrawFlags_None,1.0f);
		};
		if (parts[3].visible)
		{
			/** @details （詳細）背景の基準寸法は固定する。内容の移動や非表示で背景は変化しない。 */
			const auto& frame=parts[3];
			const ImVec2 low(x0,rowY),high(x0+rowWidth,rowY+iconSize);
			const ImVec2 center((low.x+high.x)*0.5f+frame.offset.x,(low.y+high.y)*0.5f+frame.offset.y);
			/** @details （詳細）中心位置を保ち、全体倍率に横幅・縦幅の個別倍率を掛ける。 */
			const ImVec2 half((high.x-low.x)*0.5f*frame.scale*frame.frameSize.x,(high.y-low.y)*0.5f*frame.scale*frame.frameSize.y);
			image(0,ImVec2(center.x-half.x,center.y-half.y),ImVec2(center.x+half.x,center.y+half.y),
				ImVec2(195.0f/2172,237.0f/724),ImVec2(1974.0f/2172,483.0f/724),IM_COL32_WHITE);
		}
		for (int i=0;parts[0].visible && i<5;++i)
		{
			const float baseSize=gemSize*parts[0].scale;
			const float flash=std::clamp(m_resourceFeedback[side][i]/0.75f,0.0f,1.0f);
			const float size=baseSize*(1.0f+0.35f*flash);
			const float x=x0+rowWidth*(0.09f+i*0.078f*parts[0].scale)+parts[0].offset.x;
			const float y=rowY+(iconSize-baseSize)*0.5f+parts[0].offset.y;
			const ImVec2 center(x+baseSize*.5f,y+baseSize*.5f);
			if (flash>0) draw->AddCircleFilled(center,size*.75f,IM_COL32(171,73,255,static_cast<int>(65*flash)),20);
			image(1,ImVec2(center.x-size*.5f,center.y-size*.5f),ImVec2(center.x+size*.5f,center.y+size*.5f),
				ImVec2(618.0f/1536,357.0f/1024),ImVec2(918.0f/1536,660.0f/1024),
				i<resources ? IM_COL32_WHITE : IM_COL32(75,68,80,220));
			if (flash>0) draw->AddQuad(ImVec2(center.x,center.y-size*.58f),ImVec2(center.x+size*.58f,center.y),
				ImVec2(center.x,center.y+size*.58f),ImVec2(center.x-size*.58f,center.y),IM_COL32(255,222,141,static_cast<int>(240*flash)),1.5f);
		}
		const ImU32 activeColor=playerSide ? IM_COL32(89,221,246,255) : IM_COL32(255,125,86,255);
		const auto drawCooldown=[&](int index,float x,float remaining,float duration,bool locked,bool showNumber)
		{
			const auto& item=parts[index-1];
			if (!item.visible) return;
			const float size=iconSize*item.scale;
			x+=item.offset.x;
			const float y=rowY+(iconSize-size)*0.5f+item.offset.y;
			const ImVec2 a(x,y),b(x+size,y+size),c(x+size*0.5f,y+size*0.5f);
			const bool waiting=remaining>0.001f || locked;
			image(index,a,b,index==2 ? ImVec2(405.0f/1536,150.0f/1024) : ImVec2(153.0f/1262,132.0f/1246),
				index==2 ? ImVec2(1116.0f/1536,864.0f/1024) : ImVec2(1077.0f/1262,1062.0f/1246),
				waiting ? IM_COL32(150,150,150,255) : IM_COL32_WHITE);
			const float r=size*0.48f,thickness=(std::max)(1.0f,size*0.085f);
			/** @details （詳細）準備中は金色、空振りは青い薄い輪で区別し、残り秒数の描画は保つ。 */
			if (playerSide && index==3 && (m_qUnavailableFeedback>0 || m_qMissFeedback>0))
			{
				const bool unavailable=m_qUnavailableFeedback>0;
				const float flash=std::clamp((unavailable ? m_qUnavailableFeedback : m_qMissFeedback)/0.65f,0.0f,1.0f);
				const ImU32 color=unavailable ? IM_COL32(255,219,139,static_cast<int>(255*flash)) : IM_COL32(128,198,236,static_cast<int>(205*flash));
				draw->AddCircle(c,r*(1.05f+0.3f*(1-flash)),color,32,2.0f);
				const char* notice=unavailable ? UiUtf8(u8"準備中") : UiUtf8(u8"空振り");
				const float fontSize=std::clamp(size*.36f,10.0f,16.0f);
				const auto extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,notice);
				/** @details （詳細）HPバー側へ文字を重ねないよう、Qアイコンの上へ通知を配置する。 */
				const ImVec2 noticePosition(c.x-extent.x*.5f,a.y-fontSize-4);
				draw->AddText(ImGui::GetFont(),fontSize,ImVec2(noticePosition.x+1,noticePosition.y+1),
					IM_COL32(5,12,14,static_cast<int>(210*flash)),notice);
				draw->AddText(ImGui::GetFont(),fontSize,noticePosition,color,notice);
			}
			/** @details （詳細）アイコン画像に文字を焼き込まず、Qで発動するスキルだと分かるようにする。 */
			if (index==3 && size>=12)
			{
				const float labelSize=(std::max)(8.0f,size*0.32f);
				draw->AddText(ImGui::GetFont(),labelSize,ImVec2(a.x+size*0.10f,a.y),IM_COL32(255,240,201,255),"Q");
			}
			draw->AddCircle(c,r,IM_COL32(26,30,28,230),32,thickness);
			const float progress=remaining>0 ? 1-std::clamp(remaining/(std::max)(0.001f,duration),0.0f,1.0f) : (locked ? 0.0f : 1.0f);
			if (progress>=0.999f) draw->AddCircle(c,r,activeColor,32,thickness);
			else if (progress>0) { draw->PathArcTo(c,r,-PI*0.5f,-PI*0.5f+2*PI*progress,32); draw->PathStroke(activeColor,0,thickness); }
			if (showNumber && remaining>0.05f && size>=12)
			{
				const std::string text=std::to_string(static_cast<int>(std::ceil(remaining)));
				const float fontSize=(std::max)(9.0f,size*0.49f);
				const ImVec2 extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,text.c_str());
				const ImVec2 p(c.x-extent.x*0.5f,c.y-extent.y*0.5f);
				draw->AddText(ImGui::GetFont(),fontSize,ImVec2(p.x+1,p.y+1),IM_COL32(0,0,0,255),text.c_str());
				draw->AddText(ImGui::GetFont(),fontSize,p,IM_COL32_WHITE,text.c_str());
			}
		};
		drawCooldown(2,x0+rowWidth*0.58f,autoRemaining,autoCycle,false,false);
		drawCooldown(3,x0+rowWidth*0.79f,q.cooldownTimer,q.cooldownDuration,q.aiming || q.windingUp || q.recoveryTimer>0,true);
	};
	if (!m_player->IsDead()) drawStatus(m_playerHPBar.get(),m_playerResources,m_player->GetSpacingAttackCooldown(),m_player->GetSpacingAttackCycle(),m_playerPoke,true);
	for (const auto& candidate:m_enemies)
	{
		auto* boss=dynamic_cast<BossEnemy*>(candidate.get());
		if (boss && !boss->IsDead()) drawStatus(boss->GetHPBar(),m_enemyResources,boss->GetSpacingAttackCooldown(),boss->GetSpacingAttackCycle(),m_enemyPoke,false);
	}
	draw->PopClipRect();
}

void BattleScene::DrawAttackTargetMarkers()
{
	if (!m_matchStarted || m_spacingMatchEnded ||
		!m_player || m_player->IsDead()) return;
	if (!m_spacingSettings.showAttackTargetMarker && !m_spacingSettings.showEnemyAttackTargetMarker) return;
	constexpr ImU32 playerColor = IM_COL32(255, 211, 92, 235);
	constexpr ImU32 enemyColor = IM_COL32(255, 96, 132, 235);
	const auto drawResourceMarker = [&](ImU32 color, float extraPadding)
	{
		const auto& sphere = m_resource.GetWorldBoundingSphere();
		DrawAttackTargetMarker(sphere.center + Vector3(0.0f, m_spacingSettings.resourceModelOffsetY, 0.0f),
			Vector3(sphere.radius, sphere.radius, sphere.radius), color, extraPadding);
	};
	const DamageTarget* target = m_spacingSettings.showAttackTargetMarker
		? m_player->GetActiveAttackTargetForDisplay() : nullptr;
	// ホバーではなく攻撃命令に追従。確定済みの一射は発射まで元の対象を示す。
	// 表示側ではポインタを保持せず、現在のシーンに存在する対象だけを参照する。
	const enemy* targetEnemy = nullptr;
	if (target && target != &m_resource)
	{
		for (const auto& candidate : m_enemies)
			if (candidate.get() == target) { targetEnemy = candidate.get(); break; }
		if (!targetEnemy) target = nullptr;
	}
	if (target && target->IsDead()) target = nullptr;
	if (target == &m_resource)
	{
		drawResourceMarker(playerColor, 0.0f);
	}
	else if (target)
	{
		const auto& sphere = target->GetWorldBoundingSphere();
		const float radius = sphere.radius * m_spacingSettings.enemyHitRadiusScale;
		DrawAttackTargetMarker(sphere.center + Vector3(0.0f, m_spacingSettings.enemyHitOffsetY, 0.0f),
			Vector3(radius, radius + m_spacingSettings.enemyHitAxisLength * 0.5f, radius), playerColor);
	}

	if (!m_spacingSettings.showEnemyAttackTargetMarker) return;
	for (const auto& candidate : m_enemies)
	{
		const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
		if (!boss || boss->IsDead()) continue;
		// AIの意図名ではなく、発射処理と同じ優先順位・対象世代で表示する。
		switch (boss->GetSpacingAttackTargetForDisplay(m_resource.GetGeneration()))
		{
		case BossEnemy::SpacingAttackTarget::Player:
		{
			const auto& sphere = m_player->GetWorldBoundingSphere();
			const float radius = sphere.radius * m_spacingSettings.playerHitRadiusScale;
			DrawAttackTargetMarker(sphere.center + Vector3(0.0f, m_spacingSettings.playerHitOffsetY, 0.0f),
				Vector3(radius, radius + m_spacingSettings.playerHitAxisLength * 0.5f, radius), enemyColor);
			break;
		}
		case BossEnemy::SpacingAttackTarget::Resource:
			// 同じ資源を狙う時はAIの枠を外側に描き、片方の色が隠れるのを防ぐ。
			if (!m_resource.IsDead()) drawResourceMarker(enemyColor, target == &m_resource ? 8.0f : 0.0f);
			break;
		case BossEnemy::SpacingAttackTarget::None:
			break;
		}
	}
}

void BattleScene::DrawAttackTargetMarker(const Vector3& center, const Vector3& extent, uint32_t color, float extraPadding)
{
	auto* texture = m_attackTargetMarker.GetShaderResourceView();
	if (!texture) return;
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	if (viewport->Size.x <= 0.0f || viewport->Size.y <= 0.0f) return;
	const Matrix4x4 viewProjection = m_camera.GetViewMatrix() * m_camera.GetProjMatrix();
	const auto project = [&](const Vector3& position, ImVec2& screen)
	{
		const Vector4 clip = Vector4::Transform(Vector4(position.x, position.y, position.z, 1.0f), viewProjection);
		if (clip.w <= 0.0001f || clip.z < 0.0f || clip.z > clip.w) return false;
		screen = ImVec2(viewport->Pos.x + (clip.x / clip.w + 1.0f) * viewport->Size.x * 0.5f,
			viewport->Pos.y + (1.0f - clip.y / clip.w) * viewport->Size.y * 0.5f);
		return true;
	};
	// カメラ移動・ズームに合わせて対象の範囲を投影する。小さく見える時も枠は読める大きさに保つ。
	ImVec2 screenCenter;
	if (!project(center, screenCenter)) return;
	float halfWidth = 0.0f, halfHeight = 0.0f;
	for (int corner = 0; corner < 8; ++corner)
	{
		ImVec2 point;
		if (!project(center + Vector3((corner & 1) ? extent.x : -extent.x,
			(corner & 2) ? extent.y : -extent.y, (corner & 4) ? extent.z : -extent.z), point)) return;
		halfWidth = (std::max)(halfWidth, std::abs(point.x - screenCenter.x));
		halfHeight = (std::max)(halfHeight, std::abs(point.y - screenCenter.y));
	}
	const float uiScale = std::clamp(viewport->Size.y / 900.0f, 0.6f, 2.0f);
	halfWidth = (std::max)(24.0f * uiScale, halfWidth + 6.0f * uiScale) + extraPadding * uiScale;
	halfHeight = (std::max)(24.0f * uiScale, halfHeight + 6.0f * uiScale) + extraPadding * uiScale;
	const ImVec2 topLeft(screenCenter.x - halfWidth, screenCenter.y - halfHeight);
	const ImVec2 bottomRight(screenCenter.x + halfWidth, screenCenter.y + halfHeight);
	ImDrawList* draw = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
	draw->PushClipRect(viewport->Pos,
		ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y), true);
	const ImTextureID image = reinterpret_cast<ImTextureID>(texture);
	const float shadow = 1.5f * uiScale;
	draw->AddImage(image, ImVec2(topLeft.x + shadow, topLeft.y + shadow),
		ImVec2(bottomRight.x + shadow, bottomRight.y + shadow), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(20, 12, 5, 200));
	draw->AddImage(image, topLeft, bottomRight, ImVec2(0, 0), ImVec2(1, 1), color);
	draw->PopClipRect();
}

void BattleScene::DrawMatchHUD()
{
	if (!m_player) return;
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	if (viewport->Size.x <= 0.0f || viewport->Size.y <= 0.0f) return;
	const float scale = (std::min)(1.25f,
		(std::min)(viewport->Size.x / 900.0f, viewport->Size.y / 600.0f)) * m_spacingSettings.hudScale;
	ImDrawList* draw = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
	/** @brief （概要）敵陣の危険を、画面の四辺から内側へ薄くなる色で伝える。 */
	if (m_spacingSettings.territoryPenaltyEnabled && m_playerTerritoryTimer > 0.0f)
	{
		const float remaining = std::clamp(1.0f - static_cast<float>(m_playerTerritoryTimer) /
			(std::max)(0.01f, m_spacingSettings.territoryGraceSeconds), 0.0f, 1.0f);
		const auto& c = m_spacingSettings.territoryEdgeColor;
		if (m_spacingSettings.showTerritoryEdgeWarning)
		{
			/** @details （詳細）侵入直後は薄くし、猶予が尽きる瞬間に設定濃度へ到達させる。 */
			const float dangerProgress = 1.0f - remaining;
			const int alpha = static_cast<int>(255.0f *
				std::clamp(m_spacingSettings.territoryEdgeOpacity, 0.0f, 1.0f) * dangerProgress);
			const ImU32 outer = IM_COL32(static_cast<int>(c[0] * 255), static_cast<int>(c[1] * 255),
				static_cast<int>(c[2] * 255), alpha);
			const ImU32 inner = IM_COL32(static_cast<int>(c[0] * 255), static_cast<int>(c[1] * 255),
				static_cast<int>(c[2] * 255), 0);
			const float left = viewport->Pos.x;
			const float top = viewport->Pos.y;
			const float right = left + viewport->Size.x;
			const float bottom = top + viewport->Size.y;
			const float width = (std::min)(140.0f * scale, (std::min)(viewport->Size.x, viewport->Size.y) * 0.22f);
			draw->AddRectFilledMultiColor(ImVec2(left, top), ImVec2(right, top + width), outer, outer, inner, inner);
			draw->AddRectFilledMultiColor(ImVec2(left, bottom - width), ImVec2(right, bottom), inner, inner, outer, outer);
			draw->AddRectFilledMultiColor(ImVec2(left, top), ImVec2(left + width, bottom), outer, inner, inner, outer);
			draw->AddRectFilledMultiColor(ImVec2(right - width, top), ImVec2(right, bottom), inner, outer, outer, inner);
		}
	}
	if (!m_spacingMatchEnded) DrawControlGuide();
}

/** @brief （概要）文字を画像に焼き込まず、操作方式と現在の入力状態に合わせてガイドを描画する。
 * @details （詳細）入力を受け取らない描画だけのUIとし、頭上のHP・クールダウン表示やゲーム操作を妨げない。 */
void BattleScene::DrawControlGuide()
{
	const bool easy=(ControlMode::Get()==ControlMode::Mode::Easy);
	const auto& layout=m_spacingSettings.controlGuides[easy ? 0 : 1];
	if (!layout.visible) return;
	auto* vp=ImGui::GetMainViewport();
	const float unit=(std::min)(vp->Size.x/1280.0f,vp->Size.y/720.0f)*layout.scale;
	if (unit<=0) return;
	const ImVec2 root(vp->Pos.x+vp->Size.x*0.5f+layout.offset.x*unit,
		vp->Pos.y+vp->Size.y-42*unit+layout.offset.y*unit);
	auto* draw=ImGui::GetBackgroundDrawList(vp);
	draw->PushClipRect(vp->Pos,ImVec2(vp->Pos.x+vp->Size.x,vp->Pos.y+vp->Size.y),true);
	/** @brief （概要）透過余白を除いた素材を、指定した矩形と色で描く。
	 * @param texture （引数）一度読み込んだ共有画像。
	 * @param center （引数）画像の画面上の中心。
	 * @param size （引数）表示寸法。
	 * @param uv0 （引数）切り出し領域の左上。
	 * @param uv1 （引数）切り出し領域の右下。
	 * @param color （引数）画像へ乗算する色と透明度。 */
	const auto image=[&](CTexture& texture,ImVec2 center,ImVec2 size,ImVec2 uv0,ImVec2 uv1,ImU32 color)
	{
		if (auto* srv=texture.GetShaderResourceView()) draw->AddImage(reinterpret_cast<ImTextureID>(srv),
			ImVec2(center.x-size.x*0.5f,center.y-size.y*0.5f),
			ImVec2(center.x+size.x*0.5f,center.y+size.y*0.5f),uv0,uv1,color);
	};
	if (layout.backgroundVisible) image(m_controlGuideTextures[2],
		ImVec2(root.x+layout.backgroundOffset.x*unit,root.y+layout.backgroundOffset.y*unit),
		ImVec2(1040*layout.backgroundSize.x*unit,76*layout.backgroundSize.y*unit),
		ImVec2(64.f/2172,264.f/724),ImVec2(2096.f/2172,456.f/724),IM_COL32(255,255,255,175));
	const char* labels[]={UiUtf8(u8"移動・対象を攻撃"),UiUtf8(u8"攻撃移動"),UiUtf8(u8"構える → 離して発射"),UiUtf8(u8"停止")};
	const float starts[]={-470,-195,30,365};
	for (int i=0;i<4;++i)
	{
		const auto& part=layout.parts[i];
		if (!part.visible) continue;
		const float size=unit*part.scale;
		const ImVec2 origin(root.x+(starts[i]+part.offset.x)*unit,root.y+part.offset.y*unit);
		/** @details （詳細）アイコンと説明文を共通の項目基準から独立して配置し、アイコンの拡縮で文字を押し出さない。 */
		const ImVec2 iconOrigin(origin.x+part.iconOffset.x*unit,origin.y+part.iconOffset.y*unit);
		const float iconSize=size*part.iconScale;
		const bool active=(i==1 && m_attackMoveArmed) || (i==2 && (m_playerPoke.aiming || m_playerPoke.windingUp));
		const ImU32 tint=active ? IM_COL32(255,238,165,255) : IM_COL32(240,229,202,235);
		float cursor=iconOrigin.x;
		/** @brief （概要）空白キーへキー名を中央配置する。
		 * @param name （引数）A・Q・Sのキー名。
		 * @param offset （引数）キー枠とキー名だけへ適用する位置補正。他パーツの基準は動かさない。 */
		const auto key=[&](const char* name,const Vector2& offset)
		{
			const ImVec2 center(cursor+16*iconSize+offset.x*unit,iconOrigin.y+offset.y*unit);
			image(m_controlGuideTextures[0],center,ImVec2(32*iconSize,32*iconSize),
				ImVec2(192.f/1254,192.f/1254),ImVec2(1064.f/1254,1072.f/1254),tint);
			const float fontSize=18*iconSize;
			const auto extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,name);
			draw->AddText(ImGui::GetFont(),fontSize,ImVec2(center.x-extent.x*.5f,center.y-extent.y*.5f),tint,name);
			cursor+=32*iconSize;
		};
		if (i==1 && !easy)
		{
			key("A",part.aKeyOffset);
			/** @details （詳細）＋の従来の中心を固定して拡縮し、A・マウス・説明文の位置や寸法は変えない。 */
			const float basePlusSize=16*iconSize;
			const float plusSize=basePlusSize*part.plusScale;
			const auto baseExtent=ImGui::GetFont()->CalcTextSizeA(basePlusSize,FLT_MAX,0,"+");
			const auto plusExtent=ImGui::GetFont()->CalcTextSizeA(plusSize,FLT_MAX,0,"+");
			draw->AddText(ImGui::GetFont(),plusSize,
				ImVec2(cursor+4*iconSize+(baseExtent.x-plusExtent.x)*0.5f+part.plusOffset.x*unit,
					iconOrigin.y-8*iconSize+(baseExtent.y-plusExtent.y)*0.5f+part.plusOffset.y*unit),tint,"+");
			cursor+=20*iconSize;
		}
		if (i<2)
		{
			const float x=i==0 ? 1136.f : 248.f;
			/** @details （詳細）通常操作の左クリックだけを個別補正し、A・＋・説明文の基準には反映しない。 */
			const Vector2 mouseOffset=(i==1 && !easy) ? part.leftMouseOffset : Vector2::Zero;
			image(m_controlGuideTextures[1],ImVec2(cursor+13*iconSize+mouseOffset.x*unit,iconOrigin.y+mouseOffset.y*unit),ImVec2(26*iconSize,40*iconSize),
				ImVec2(x/1774,136.f/887),ImVec2((x+392)/1774,744.f/887),tint);
		}
		else key(i==2 ? "Q" : "S",Vector2::Zero);
		const float fontSize=16*size*part.textScale;
		const auto extent=ImGui::GetFont()->CalcTextSizeA(fontSize,FLT_MAX,0,labels[i]);
		const float nominalIconWidth=(i==1 && !easy) ? 78.f : (i<2 ? 26.f : 32.f);
		draw->AddText(ImGui::GetFont(),fontSize,
			ImVec2(origin.x+(nominalIconWidth+10)*size+part.textOffset.x*unit,
				origin.y+part.textOffset.y*unit-extent.y*.5f),tint,labels[i]);
	}
	draw->PopClipRect();
}

/** @brief （概要）現在選んでいる操作方式のガイドを個別に配置する。
 * @details （詳細）位置は1280×720基準のピクセルで、横＋が右、縦＋が下。両方式の設定をまとめて保存する。 */
void BattleScene::DebugControlGuide()
{
	if (!ImGui::CollapsingHeader(UiUtf8(u8"画面下の操作ガイド"))) return;
	const int mode=(ControlMode::Get()==ControlMode::Mode::Easy) ? 0 : 1;
	auto& layout=m_spacingSettings.controlGuides[mode];
	ImGui::TextUnformatted(UiUtf8(mode==0 ? u8"編集中：簡単操作" : u8"編集中：通常操作"));
	ImGui::Checkbox(UiUtf8(u8"操作ガイドを表示"),&layout.visible);
	ImGui::DragFloat2(UiUtf8(u8"ガイド全体の位置"),&layout.offset.x,0.1f,-2000,2000,"%.2f");
	ImGui::DragFloat(UiUtf8(u8"ガイド全体の大きさ"),&layout.scale,0.01f,0.25f,2.5f,"%.2f");
	ImGui::Checkbox(UiUtf8(u8"ガイドの背景を表示"),&layout.backgroundVisible);
	ImGui::DragFloat2(UiUtf8(u8"背景だけの位置"),&layout.backgroundOffset.x,0.1f,-2000,2000,"%.2f");
	ImGui::DragFloat2(UiUtf8(u8"背景の横幅・縦幅倍率"),&layout.backgroundSize.x,0.01f,0.1f,4,"%.2f");
	const char* names[]={UiUtf8(u8"移動・対象を攻撃"),UiUtf8(u8"攻撃移動"),UiUtf8(u8"Qスキル"),UiUtf8(u8"停止")};
	for (int i=0;i<4;++i)
	{
		ImGui::PushID(i);
		if (ImGui::TreeNode(names[i]))
		{
			auto& part=layout.parts[i];
			ImGui::Checkbox(UiUtf8(u8"表示"),&part.visible);
			ImGui::DragFloat2(UiUtf8(u8"項目全体の位置補正"),&part.offset.x,0.1f,-2000,2000,"%.2f");
			ImGui::DragFloat(UiUtf8(u8"項目全体の大きさ"),&part.scale,0.01f,0.25f,3,"%.2f");
			ImGui::DragFloat2(UiUtf8(u8"アイコンだけの位置"),&part.iconOffset.x,0.1f,-2000,2000,"%.2f");
			ImGui::DragFloat(UiUtf8(u8"アイコンだけの大きさ"),&part.iconScale,0.01f,0.25f,3,"%.2f");
			if (mode==1 && i==1)
			{
				ImGui::DragFloat2(UiUtf8(u8"Aキーアイコンだけの位置"),&part.aKeyOffset.x,0.1f,-2000,2000,"%.2f");
				ImGui::DragFloat2(UiUtf8(u8"＋記号だけの位置"),&part.plusOffset.x,0.1f,-2000,2000,"%.2f");
				ImGui::DragFloat(UiUtf8(u8"＋記号だけの大きさ"),&part.plusScale,0.01f,0.25f,4,"%.2f");
				ImGui::DragFloat2(UiUtf8(u8"左クリックアイコンだけの位置"),&part.leftMouseOffset.x,0.1f,-2000,2000,"%.2f");
				ImGui::TextWrapped(UiUtf8(u8"Aキー・＋・左クリックはそれぞれ独立して移動します。共通のアイコン位置補正は3つすべてに適用されます。"));
			}
			ImGui::DragFloat2(UiUtf8(u8"文字だけの位置"),&part.textOffset.x,0.1f,-2000,2000,"%.2f");
			ImGui::DragFloat(UiUtf8(u8"文字だけの大きさ"),&part.textScale,0.01f,0.25f,3,"%.2f");
			ImGui::TextWrapped(UiUtf8(u8"アイコンと説明文は独立しています。A・Q・Sのキー名と＋はアイコン側の調整に含みます。"));
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	ImGui::TextWrapped(UiUtf8(u8"画面下中央が基準。横＋は右、縦＋は下。各項目の変更は背景や他の項目に影響しません。操作方式ごとに保存します。"));
	if (ImGui::Button(UiUtf8(u8"操作ガイドの配置を保存")))
		m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"操作ガイドの配置を保存しました") : UiUtf8(u8"保存に失敗しました");
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"この操作方式のガイドを初期値に戻す"))) layout=SpacingMatchSettings::ControlGuideLayout{};
}

/** @brief （概要）秒読みと開戦の位置・大きさ・光を調整し、同じ対戦設定ファイルへ保存する。 */
void BattleScene::DebugBattleCountdown()
{
	if (!ImGui::CollapsingHeader(UiUtf8(u8"ゲーム開始のカウントダウン・開戦"))) return;
	auto& settings=m_spacingSettings.countdown;
	ImGui::TextUnformatted(UiUtf8(u8"カウントダウン（3・2・1）"));
	ImGui::DragFloat(UiUtf8(u8"秒読みの横位置"),&settings.countdownX,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"秒読みの縦位置"),&settings.countdownY,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"秒読みの大きさ"),&settings.countdownScale,.005f,.1f,4,UiUtf8(u8"%.3f倍"));
	ImGui::SliderFloat(UiUtf8(u8"数字の拡縮の強さ"),&settings.digitPopStrength,0,1,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"秒読みの光の強さ"),&settings.countdownLightStrength,0,3,UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"秒読みの音量（3音共通）"),&settings.countdownVolume,0,1,"%.2f");
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"開戦"));
	ImGui::DragFloat(UiUtf8(u8"開戦の横位置"),&settings.startX,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"開戦の縦位置"),&settings.startY,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"開戦の大きさ"),&settings.startScale,.005f,.1f,4,UiUtf8(u8"%.3f倍"));
	ImGui::SliderFloat(UiUtf8(u8"開戦の光の強さ"),&settings.startLightStrength,0,3,UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"開戦の音量"),&settings.startVolume,0,1,"%.2f");
	settings=settings.Validated();
	ImGui::TextWrapped(UiUtf8(u8"位置は標準位置からの移動量です。横＋は右、縦＋は下。1280×720を基準に画面サイズへ追従します。大きさは枠・文字・光をまとめて変更します。"));
	ImGui::TextWrapped(UiUtf8(u8"数字の拡縮は0で無効、0.18で登場時1.18倍。光は追加の点灯・流れる光が対象で、0で無効、1が標準です。素材に描かれた金属の輝きは残ります。開始時刻は変更しません。"));
	ImGui::TextWrapped(UiUtf8(u8"音量は0で無音、1で素材の最大音量です。秒読みの初期値は0.80、開戦は0.90。変更は次に鳴る音から反映し、位置やカメラ距離では音量を変えません。"));
	if (ImGui::Button(UiUtf8(u8"カウントダウン・開戦の設定を保存")))
		m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"カウントダウン・開戦の設定を保存しました") : UiUtf8(u8"設定を保存できませんでした");
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"カウントダウン・開戦を初期値に戻す"))) settings=BattleCountdownAppearance{};
}

/** @brief （概要）勝利・敗北の演出設定を調整し、従来の保存操作へ接続する。 */
void BattleScene::DebugBattleEnding()
{
	if (!ImGui::CollapsingHeader(UiUtf8(u8"勝利・敗北演出"))) return;
	const char* names[]={UiUtf8(u8"勝利演出"),UiUtf8(u8"敗北演出")};
	for (int side=0;side<2;++side)
	{
		ImGui::PushID(side);
		if (ImGui::TreeNode(names[side]))
		{
			auto& settings=m_spacingSettings.battleEnding[side];
			ImGui::SliderFloat(UiUtf8(u8"ぼかしの強さ"),&settings.blurStrength,0,2,UiUtf8(u8"%.2f倍"));
			ImGui::SliderFloat(UiUtf8(u8"浮き出る時の拡大率"),&settings.popScale,1,2.5f,UiUtf8(u8"%.3f倍"));
			ImGui::DragFloat(UiUtf8(u8"登場時間"),&settings.enterSeconds,.01f,.15f,5,UiUtf8(u8"%.2f秒"));
			ImGui::DragFloat(UiUtf8(u8"表示を保持する時間"),&settings.holdSeconds,.01f,0,10,UiUtf8(u8"%.2f秒"));
			ImGui::DragFloat(UiUtf8(u8"退場時間（暗転を含む）"),&settings.exitSeconds,.01f,.15f,3,UiUtf8(u8"%.2f秒"));
			ImGui::SliderFloat(UiUtf8(u8"効果音の音量"),&settings.volume,0,1,"%.2f");
			settings=settings.Validated(side==0);
			ImGui::Text(UiUtf8(u8"演出の合計：%.2f秒"),settings.enterSeconds+settings.holdSeconds+settings.exitSeconds);
			ImGui::TextWrapped(UiUtf8(u8"ぼかし0で無効、1が従来の強さです。拡大率1で拡大なし、値を上げるほど小さい姿から浮き出ます。保持時間は登場完了後の時間です。"));
			ImGui::TextWrapped(UiUtf8(u8"音量はこの勝敗の3段階の音に共通です。0で無音、初期値0.85。登場時間を変えても装飾・文字に同期し、暗転で余韻が小さくなります。"));
			if (ImGui::Button(UiUtf8(u8"この演出を初期値に戻す"))) settings=BattleEndingSettings::Defaults(side==0);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	ImGui::TextWrapped(UiUtf8(u8"変更は次の更新から反映します。死亡モーションが長い場合は暗転のまま終了を待ちます。両カーソルの非表示とリザルト提示後の復帰は維持します。"));
	if (ImGui::Button(UiUtf8(u8"勝利・敗北演出の設定を保存")))
		m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"勝利・敗北演出を保存しました") : UiUtf8(u8"設定を保存できませんでした");
}

/** @brief （概要）描画と共通の進行度に従って決着・登場・鐘を1度ずつ鳴らし、余韻を暗転へなじませる。
 * @details （詳細）音程は変えず、演出時間の設定は再生開始位置に反映する。無音でも合図は消費する。 */
void BattleScene::UpdateBattleEndingAudio()
{
	const bool won=m_matchWinner==1;
	const auto settings=m_spacingSettings.battleEnding[won ? 0 : 1].Validated(won);
	const auto cue=m_battleEnding.ConsumeAudioCue(settings,won);
	const SOUND_LABEL labels[]={SOUND_LABEL_DECISION_SOFT,
		won ? SOUND_LABEL_VICTORY_REVEAL : SOUND_LABEL_DEFEAT_REVEAL,
		won ? SOUND_LABEL_VICTORY_CHIME : SOUND_LABEL_DEFEAT_CHIME};
	/** @details （詳細）最後の攻撃音を隠さないよう共通決着音は小さくし、主役の鐘を基準音量とする。 */
	const float weights[]={.45f,.8f,1};
	const float volume=settings.volume*m_battleEnding.AudioGain();
	if (cue!=BattleEndingTimeline::AudioCue::None && volume>0)
	{
		const int index=static_cast<int>(cue);
		m_sound.Play(labels[index],1,volume*weights[index]);
	}
	/** @details （詳細）再生中の音量だけを変更し、音を先頭から鳴らし直さずに暗転・音量調整へ追従する。 */
	for (int i=0;i<3;++i) m_sound.SetVolume(labels[i],volume*weights[i]);
}

/** @brief （概要）にじんだ装飾が輪郭を取り戻して手前へ浮かび、文字・余韻から暗転へつながる勝敗演出を描く。
 * @details （詳細）素材の2:1の縦横比を保ち、勝利は青白と金、敗北は赤銅の光で区別する。左右分割は行わない。 */
void BattleScene::DrawBattleEnding()
{
	m_battleEndingBlackDrawn=false;
	auto* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<1 || viewport->Size.y<1) return;
	auto* draw=ImGui::GetForegroundDrawList(viewport);
	const ImVec2 screenEnd(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
	draw->PushClipRect(viewport->Pos,screenEnd,true);
	const bool won=m_matchWinner==1;
	const auto settings=m_spacingSettings.battleEnding[won ? 0 : 1].Validated(won);
	/** @details （詳細）描画と遷移を同じ登場・保持・退場の設定へ合わせ、時間調整で演出が途中切断されないようにする。 */
	const float t=settings.VisualTime(m_battleEnding.Elapsed(),won);
	const float scale=(std::min)(viewport->Size.x/1280.f,viewport->Size.y/720.f);
	const float entrance=ForestUi::Reveal(t,.1f,.38f);
	const float focus=ForestUi::Reveal(t,BattleEndingTimeline::RevealStart,won ? .62f : .78f);
	const float exit=1-ForestUi::Reveal(t,1.42f,.32f);
	const float opacity=entrance*(.22f+.78f*focus)*exit;
	const ImU32 accent=won ? IM_COL32(255,224,142,255) : IM_COL32(209,130,101,255);
	draw->AddRectFilled(viewport->Pos,screenEnd,IM_COL32(3,9,8,static_cast<int>(155*ForestUi::Reveal(t,.08f,.36f))));
	const float pulse=ForestUi::Pulse(t,won ? .62f : .8f,.3f);
	const float startZoom=1/settings.popScale;
	const float bounce=won ? .012f*pulse*std::clamp((settings.popScale-1)/(1/.88f-1),0.f,1.f) : 0;
	const float zoom=startZoom+(1-startZoom)*focus+bounce;
	const float width=900*scale*zoom,height=width*.5f;
	const ImVec2 center(viewport->Pos.x+viewport->Size.x*.5f,
		viewport->Pos.y+viewport->Size.y*.48f+(won ? 18.f : 12.f)*scale*(1-focus));
	const ImVec2 low(center.x-width*.5f,center.y-height*.5f),high(center.x+width*.5f,center.y+height*.5f);
	/** @details （詳細）勝利は短い青白い波紋、敗北は少数の赤銅の粒で、元の戦闘を背景に決着を伝える。 */
	if (pulse>0)
		draw->AddCircle(ImVec2(center.x,low.y+height*.34f),(70+130*ForestUi::Reveal(t,won ? .62f : .8f,.3f))*scale,
			won ? IM_COL32(139,219,255,static_cast<int>(75*pulse)) : IM_COL32(158,77,62,static_cast<int>(40*pulse)),64,2*scale);
	for (int i=0;i<(won ? 14 : 7);++i)
	{
		const float age=t-.55f-i*.025f;
		if (age<0 || age>.9f) continue;
		const float phase=age/.9f;
		const ImVec2 p(center.x+(i%2 ? 1.f : -1.f)*(50+(i*37)%320)*scale,
			low.y+height*.5f+(won ? -1.f : 1.f)*phase*(35+i*3)*scale);
		draw->AddCircleFilled(p,(i%3==0 ? 1.7f : 1.f)*scale,
			ForestUi::Opacity(accent,std::sin(phase*PI)*exit*.7f),8);
	}
	const auto& soft=m_battleEndingSoft[won ? 0 : 1];
	if (soft.Get(0))
	{
		/** @details （詳細）隣り合う平滑化段階を重ねて境目をなくし、分裂や二重輪郭を作らず鮮明化する。 */
		const float level=std::clamp(soft.MaxLevel()*settings.blurStrength*std::pow(1-focus,1.1f),0.f,static_cast<float>(soft.MaxLevel()));
		const int sharpLevel=static_cast<int>(std::floor(level));
		const int softLevel=(std::min)(soft.MaxLevel(),sharpLevel+1);
		const float blend=level-sharpLevel;
		/** @details （詳細）鮮明な前景を描いた後も背景のぼかしが残るよう、通常のアルファ合成に合わせて重みを配分する。 */
		const float sharpAlpha=opacity*(1-blend);
		const float softAlpha=opacity*blend/(std::max)(.001f,1-sharpAlpha);
		/** @brief （概要）同じ中心・縦横比のまま指定段階の装飾を描く。
		 * @param index （引数）平滑化段階。0は元画像。
		 * @param alpha （引数）表示の不透明度。
		 * @param expansion （引数）中心を保つ追加の拡大率。 */
		const auto image=[&](int index,float alpha,float expansion)
		{
			if (alpha<=.001f) return;
			const ImVec2 half(width*.5f*expansion,height*.5f*expansion);
			draw->AddImage(reinterpret_cast<ImTextureID>(soft.Get(index)),ImVec2(center.x-half.x,center.y-half.y),
				ImVec2(center.x+half.x,center.y+half.y),ImVec2(0,0),ImVec2(1,1),ForestUi::Opacity(IM_COL32_WHITE,alpha));
		};
		/** @details （詳細）出始めの淡いにじみだけを少し外へ広げ、輪郭がまとまると発光も収める。 */
		image(soft.MaxLevel(),.12f*settings.blurStrength*entrance*(1-focus)*exit,1.035f);
		image(softLevel,softAlpha,1);
		image(sharpLevel,sharpAlpha,1);
	}
	else
	{
		draw->AddRectFilled(ImVec2(low.x,low.y+height*.51f),ImVec2(high.x,low.y+height*.76f),ForestUi::Opacity(IM_COL32(7,22,15,245),opacity),8*scale);
	}
	/** @details （詳細）文字の到着を枠より少し遅らせ、勝敗と決着理由をプレート内の二段へ収める。 */
	const auto text=[&](const char* value,float y,float fontSize,ImU32 color)
	{
		const float reveal=ForestUi::Reveal(t,BattleEndingTimeline::TextRevealStart(won),.28f);
		const float alpha=reveal*exit;
		const float textSize=fontSize*(.96f+.04f*reveal);
		const auto size=ImGui::GetFont()->CalcTextSizeA(textSize,FLT_MAX,0,value);
		const ImVec2 p(center.x-size.x*.5f,y-size.y*.5f+6*scale*(1-reveal));
		draw->AddText(ImGui::GetFont(),textSize,ImVec2(p.x+2*scale,p.y+3*scale),ForestUi::Opacity(IM_COL32(0,5,4,235),alpha),value);
		draw->AddText(ImGui::GetFont(),textSize,p,ForestUi::Opacity(color,alpha),value);
	};
	text(won ? UiUtf8(u8"勝利") : UiUtf8(u8"敗北"),low.y+height*.59f,64*scale,
		won ? IM_COL32(255,239,183,255) : IM_COL32(238,197,177,255));
	const bool resource=(won ? m_playerResources : m_enemyResources)>=5;
	const char* reason=won ? (resource ? UiUtf8(u8"資源勝利") : UiUtf8(u8"撃破勝利")) :
		(resource ? UiUtf8(u8"資源敗北") : UiUtf8(u8"撃破敗北"));
	text(reason,low.y+height*.705f,34*scale,resource ? IM_COL32(222,185,255,255) : IM_COL32(227,218,193,255));
	const float light=(t-1.0f)/.4f;
	ForestUi::PerimeterLight(ImVec2(low.x+width*.049f,low.y+height*.51f),ImVec2(high.x-width*.049f,low.y+height*.75f),
		25*scale,light,opacity*.8f,scale,accent,draw);
	const float fade=m_battleEnding.Fade();
	if (fade>0) draw->AddRectFilled(viewport->Pos,screenEnd,IM_COL32(0,0,0,static_cast<int>(255*fade)));
	m_battleEndingBlackDrawn=fade>=1;
	draw->PopClipRect();
}

/** @brief （概要）秒読み開始・数字切替・開戦の更新で、対応する単発音を中央定位で再生する。
 * @details （詳細）描画から再生しないため、複数回描画しても音は増えない。前の合図を止めて処理遅延時の重なりも防ぐ。 */
void BattleScene::PlayBattleCountdownCue()
{
	const auto cue=m_countdown.ConsumeCue();
	if (cue==BattleCountdownTimeline::Cue::None) return;
	const SOUND_LABEL labels[]={SOUND_LABEL_COUNTDOWN_3,SOUND_LABEL_COUNTDOWN_2,SOUND_LABEL_COUNTDOWN_1,SOUND_LABEL_BATTLE_START};
	for (auto label:labels) m_sound.Stop(label);
	const auto settings=m_spacingSettings.countdown.Validated();
	const float volume=cue==BattleCountdownTimeline::Cue::Start ? settings.startVolume : settings.countdownVolume;
	/** @details （詳細）音量0でも合図は消費済みにし、後から音量を上げても過去の音を鳴らさない。 */
	if (volume>0) m_sound.Play(labels[static_cast<int>(cue)],1,volume);
}

/** @brief （概要）数字を刻む金の弓章と、操作解禁と同時に現れる開戦プレートを描く。
 * @details （詳細）画像の縦横比を保ち、数字・点灯・光を別描画する。カメラを揺らさず、開戦後0.45秒で消す。 */
void BattleScene::DrawBattleCountdown()
{
	if (!m_countdown.Visible()) return;
	auto* viewport=ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x<1 || viewport->Size.y<1) return;
	auto* draw=ImGui::GetForegroundDrawList(viewport);
	const float t=m_countdown.Elapsed();
	const auto settings=m_spacingSettings.countdown.Validated();
	const bool started=m_countdown.Started();
	const float unit=(std::min)(viewport->Size.x/1280.f,viewport->Size.y/720.f);
	const float scale=unit*(started ? settings.startScale : settings.countdownScale);
	/** @details （詳細）位置は表示倍率から独立させ、大きさを変えても表示中心が動かないようにする。 */
	const ImVec2 center(viewport->Pos.x+viewport->Size.x*.5f+(started ? settings.startX : settings.countdownX)*unit,
		viewport->Pos.y+viewport->Size.y*.46f+(started ? settings.startY : settings.countdownY)*unit);
	/** @brief （概要）元の透明度へ倍率を掛け、1倍を超える光も最終アルファ値まで反映する。
	 * @param color （引数）標準の色と透明度。
	 * @param strength （引数）光の強さ。0で透明。
	 * @return （戻り値）透明度を調整した色。 */
	const auto light=[](ImU32 color,float strength)
	{
		const float alpha=static_cast<float>((color>>IM_COL32_A_SHIFT)&255)/255;
		return ForestUi::Opacity(color|IM_COL32_A_MASK,alpha*strength);
	};
	draw->PushClipRect(viewport->Pos,ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),true);
	/** @brief （概要）数字・文字の中央を固定し、暗い影で地形から読み分けられるようにする。
	 * @param value （引数）表示するUTF-8文字。
	 * @param at （引数）文字の中心座標。
	 * @param size （引数）表示する文字の大きさ。
	 * @param alpha （引数）表示の不透明度。 */
	const auto text=[&](const char* value,ImVec2 at,float size,float alpha)
	{
		auto* font=ImGui::GetFont();
		const auto extent=font->CalcTextSizeA(size,FLT_MAX,0,value);
		const ImVec2 pos(at.x-extent.x*.5f,at.y-extent.y*.5f);
		draw->AddText(font,size,ImVec2(pos.x+2*scale,pos.y+3*scale),ForestUi::Opacity(IM_COL32(0,8,5,240),alpha),value);
		draw->AddText(font,size,pos,ForestUi::Opacity(IM_COL32(255,235,177,255),alpha),value);
	};
	if (!m_countdown.Started())
	{
		const float beat=t-std::floor(t);
		const float settle=ForestUi::Reveal(beat,0,.14f);
		const float alpha=1-ForestUi::Reveal(beat,.8f,.18f);
		const float width=300*scale;
		/** @details （詳細）弓章が上へ張り出す素材なので、画像中心ではなく円形の内側を中央に合わせる。 */
		const ImVec2 low(center.x-width*.495f,center.y-width*.545f);
		if (auto* srv=m_countdownTextures[0].GetShaderResourceView())
			draw->AddImage(reinterpret_cast<ImTextureID>(srv),low,ImVec2(low.x+width,low.y+width),ImVec2(0,0),ImVec2(1,1));
		/** @details （詳細）3・2・1で点灯を1つずつ追加し、最後の光ほど新しい拍で強調する。座標は素材内のソケット中心。 */
		const ImVec2 sockets[]={{.316f,.855f},{.493f,.89f},{.666f,.855f}};
		const int lit=4-m_countdown.Digit();
		for (int i=0;i<lit;++i)
		{
			const ImVec2 p(low.x+width*sockets[i].x,low.y+width*sockets[i].y);
			const float pulse=i==lit-1 ? 1-settle : 0;
			draw->AddCircleFilled(p,(7+3*pulse)*scale,light(IM_COL32(255,199,72,45),settings.countdownLightStrength),20);
			draw->AddCircleFilled(p,4.2f*scale,light(IM_COL32(255,219,120,235),settings.countdownLightStrength),20);
			draw->AddCircleFilled(ImVec2(p.x-scale,p.y-scale),1.5f*scale,light(IM_COL32(255,251,215,255),settings.countdownLightStrength),12);
		}
		/** @details （詳細）円の外側だけに短い光を流し、数字の読みやすさを維持する。 */
		for (int i=0;i<18;++i)
		{
			const float angle=-PI*.5f+2*PI*beat-i*.018f;
			const float next=angle+.018f;
			const float radius=width*.368f;
			draw->AddLine(ImVec2(center.x+std::cos(angle)*radius,center.y+std::sin(angle)*radius),
				ImVec2(center.x+std::cos(next)*radius,center.y+std::sin(next)*radius),
				light(IM_COL32(255,239,172,255),(1-i/18.f)*.8f*settings.countdownLightStrength),2*scale);
		}
		const char* digits[]={"3","2","1"};
		text(digits[3-m_countdown.Digit()],center,94*scale*(1+settings.digitPopStrength*(1-settle)),alpha);
	}
	else
	{
		const float age=t-static_cast<float>(BattleCountdownTimeline::StartSeconds);
		const float reveal=ForestUi::Reveal(age,0,.09f);
		const float alpha=1-ForestUi::Reveal(age,.18f,.27f);
		const float width=700*scale*(.96f+.04f*reveal),height=width/3;
		const ImVec2 low(center.x-width*.5f,center.y-height*.52f);
		if (auto* srv=m_countdownTextures[1].GetShaderResourceView())
			draw->AddImage(reinterpret_cast<ImTextureID>(srv),low,ImVec2(low.x+width,low.y+height),
				ImVec2(0,0),ImVec2(1,1),ForestUi::Opacity(IM_COL32_WHITE,alpha));
		text(UiUtf8(u8"開戦"),center,52*scale*(1+.07f*(1-reveal)),alpha);
		/** @details （詳細）開戦の光は左右へ抜き、最初の移動や照準を隠す大きな全画面発光を避ける。 */
		for (int side:{-1,1})
		{
			const float distance=(110+340*ForestUi::Reveal(age,0,.4f))*scale;
			const ImVec2 head(center.x+side*distance,center.y);
			draw->AddLine(ImVec2(head.x-side*65*scale,head.y),head,light(IM_COL32(255,222,132,220),alpha*settings.startLightStrength),2*scale);
			draw->AddCircleFilled(head,3*scale,light(IM_COL32(255,244,195,240),alpha*settings.startLightStrength),12);
		}
	}
	draw->PopClipRect();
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
	if (m_spacingMatchEnded && SceneManager::Campaign().directBattle) m_battleEnding.Presented(m_battleEndingBlackDrawn);
}

void BattleScene::DrawMatchOverlay()
{
	/** @details （詳細）直接対戦では戦闘画面上の決着演出を完了し、リザルトの操作は専用シーンで行う。 */
	if (m_spacingMatchEnded && SceneManager::Campaign().directBattle)
	{
		DrawBattleEnding();
		return;
	}
	if (m_matchStarted && !m_matchResultReady)
	{
		if (m_campaignIntroPhase==CampaignIntroPhase::Countdown &&
			(SceneManager::Campaign().encounterPending || SceneManager::Campaign().directBattle)) DrawBattleCountdown();
		return;
	}
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	if (!viewport || viewport->Size.x < 1.0f || viewport->Size.y < 1.0f) return;
	if (!m_matchStarted && (SceneManager::Campaign().encounterPending || SceneManager::Campaign().directBattle))
	{
		/** @details （詳細）暗転からアリーナを見せ、入力を受け付ける前に開始を予告する。 */
		ImDrawList* draw=ImGui::GetForegroundDrawList();
		const ImVec2 end(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
		const float fade=m_campaignIntroPhase == CampaignIntroPhase::WaitForDraw ? 1.0f :
			m_campaignIntroPhase == CampaignIntroPhase::FadeIn ?
			(std::clamp)(1.0f-m_campaignIntroTime/0.35f,0.0f,1.0f) : 0.0f;
		if (fade > 0.0f) draw->AddRectFilled(viewport->Pos,end,IM_COL32(0,0,0,static_cast<int>(255*fade)));
		if (m_campaignIntroPhase != CampaignIntroPhase::Countdown) return;
		DrawBattleCountdown();
		return;
	}
	const bool result = m_matchResultReady;
	const float scale = (std::min)(1.0f, (std::min)(viewport->Size.x / 950.0f, viewport->Size.y / 650.0f));
	const ImVec2 center(viewport->Pos.x + viewport->Size.x * 0.5f,
		viewport->Pos.y + viewport->Size.y * 0.5f);
	const ImVec2 panelMin(center.x - 335.0f * scale, center.y - 205.0f * scale);
	const ImVec2 panelMax(center.x + 335.0f * scale, center.y + 205.0f * scale);
	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::SetNextWindowBgAlpha(0.0f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
	if (!ImGui::Begin("##ArenaMatchOverlay", nullptr, flags)) { ImGui::End(); return; }
	ImDrawList* draw = ImGui::GetWindowDrawList();
	ImFont* font = ImGui::GetFont();
	const float fade = std::clamp(m_matchOverlayTime * 3.0f, 0.0f, 1.0f);
	draw->AddRectFilled(viewport->Pos,
		ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
		IM_COL32(4, 12, 15, static_cast<int>(178.0f * fade)));
	draw->AddRectFilled(panelMin, panelMax, IM_COL32(16, 25, 27, 244), 4.0f * scale);
	if (auto* texture = m_arenaFrame.GetShaderResourceView())
	{
		const float xs[] = { panelMin.x, panelMin.x + 20.0f * scale,
			panelMax.x - 20.0f * scale, panelMax.x };
		const float ys[] = { panelMin.y, panelMin.y + 20.0f * scale,
			panelMax.y - 20.0f * scale, panelMax.y };
		const float uv[] = { 0.0f, 0.25f, 0.75f, 1.0f };
		for (int row = 0; row < 3; ++row)
			for (int col = 0; col < 3; ++col)
				draw->AddImage(reinterpret_cast<ImTextureID>(texture),
					ImVec2(xs[col], ys[row]), ImVec2(xs[col + 1], ys[row + 1]),
					ImVec2(uv[col], uv[row]), ImVec2(uv[col + 1], uv[row + 1]),
					IM_COL32(209, 180, 113, 255));
	}
	draw->AddLine(ImVec2(center.x - 215.0f * scale, center.y - 115.0f * scale),
		ImVec2(center.x + 215.0f * scale, center.y - 115.0f * scale),
		IM_COL32(184, 156, 94, 255), 2.0f * scale);
	const auto centered = [&](const char* label, float y, float size, ImU32 color)
	{
		const float width = font->CalcTextSizeA(size * scale, FLT_MAX, 0.0f, label).x;
		draw->AddText(font, size * scale, ImVec2(center.x - width * 0.5f, center.y + y * scale), color, label);
	};
	const auto& line = [this](OverlayLineId id) -> const OverlayLine& { return m_spacingSettings.overlay[id]; };
	const auto color = [&](OverlayLineId id) -> ImU32
	{
		const auto& rgba = line(id).color;
		return ImGui::ColorConvertFloat4ToU32(ImVec4(rgba[0], rgba[1], rgba[2], rgba[3]));
	};
	centered(line(result ? ResultTitle : WelcomeTitle).text.c_str(), -170.0f, 34.0f,
		color(result ? ResultTitle : WelcomeTitle));
	if (result)
	{
		const BossEnemy* boss = nullptr;
		for (const auto& candidate : m_enemies)
			if ((boss = dynamic_cast<const BossEnemy*>(candidate.get()))) break;
		const int playerHP = m_player ? (std::max)(0, m_player->GetHP()) : 0;
		const int enemyHP = boss ? (std::max)(0, boss->GetHP()) : 0;
		const int maxHP = m_player ? m_player->GetMaxHP() : m_spacingSettings.hp;
		const bool won = m_matchWinner == 1;
		centered(line(won ? VictoryText : DefeatText).text.c_str(), -89.0f, 50.0f,
			color(won ? VictoryText : DefeatText));
		std::string score = line(ScoreValue).text;
		ReplaceTextToken(score, "{you}", m_playerDamageDealt);
		ReplaceTextToken(score, "{ai}", m_enemyDamageDealt);
		centered(score.c_str(), -19.0f, 37.0f, color(ScoreValue));
		centered(line(ScoreCaption).text.c_str(), 26.0f, 19.0f, color(ScoreCaption));
		std::string hp = line(HpValue).text;
		ReplaceTextToken(hp, "{playerHP}", playerHP);
		ReplaceTextToken(hp, "{enemyHP}", enemyHP);
		ReplaceTextToken(hp, "{maxHP}", maxHP);
		centered(hp.c_str(), 66.0f, 20.0f, color(HpValue));
		std::string resources = line(ResourceValue).text;
		ReplaceTextToken(resources, "{you}", m_playerResources);
		ReplaceTextToken(resources, "{ai}", m_enemyResources);
		centered(resources.c_str(), 95.0f, 20.0f, color(ResourceValue));
	}
	else
	{
		centered(line(WelcomeHint).text.c_str(), -58.0f, 22.0f, color(WelcomeHint));
		centered(line(WelcomeRule).text.c_str(), -17.0f, 20.0f, color(WelcomeRule));
		centered(line(WelcomeControls).text.c_str(), 63.0f, 18.0f, color(WelcomeControls));
	}
	if (result && SceneManager::Campaign().encounterPending)
	{
		centered(UiUtf8(u8"フィールドへ戻ります"), 145.0f, 20.0f, IM_COL32(235,220,180,255));
		ImGui::End();
		if (m_campaignReturnFade >= 0.0f)
		{
			const float opacity=(std::clamp)(m_campaignReturnFade/0.45f,0.0f,1.0f);
			ImGui::GetForegroundDrawList()->AddRectFilled(viewport->Pos,
				ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y),
				IM_COL32(0,0,0,static_cast<int>(opacity*255.0f)));
		}
		return;
	}
	/** @details （詳細）タイトルからの直接対戦は、結果を見た後に再戦かタイトルを選ぶ。探索遭遇時の復帰は従来どおり。 */
	const bool directResult=result && SceneManager::Campaign().directBattle;
	ImGui::SetCursorScreenPos(ImVec2(center.x - (directResult ? 230.0f : 114.0f) * scale, center.y + 142.0f * scale));
	const OverlayLineId buttonLine = result ? RematchButton : StartButton;
	ImGui::PushStyleColor(ImGuiCol_Text, color(buttonLine));
	const bool pressed = ImGui::Button((line(buttonLine).text + "##arenaAction").c_str(),
		ImVec2(228.0f * scale, 42.0f * scale));
	ImGui::PopStyleColor();
	bool backToTitle=false;
	if (directResult)
	{
		ImGui::SameLine(0,8.0f*scale);
		backToTitle=ImGui::Button(UiUtf8(u8"タイトルに戻る##arenaTitle"),ImVec2(228.0f*scale,42.0f*scale));
	}
	if (pressed)
	{
		if (result && SceneManager::Campaign().encounterPending)
		{
			auto& campaign = SceneManager::Campaign();
			if (m_matchWinner == 1) campaign.WinBattle(m_player->GetHP());
			else campaign.LoseBattle(m_spacingSettings.hp);
			SceneManager::SetCurrentScene("FieldScene");
		}
		else if (result) RequestRematch();
		else { m_matchStarted = true; m_matchOverlayTime = 0.0f; }
	}
	if (backToTitle)
	{
		/** @details （詳細）画面内の描画中はシーンを破棄せず、次の更新でタイトルへ切り替える。 */
		SceneManager::Campaign().directBattle=false;
		SceneManager::SetCurrentScene("TitleScene");
	}
	ImGui::End();
}

void BattleScene::DebugSpacingMatch()
{
	/** @details （詳細）タイトルと同じ操作方式を即時変更・保存する。攻撃や移動の戦闘ルールは変更しない。 */
	ImGui::TextUnformatted(UiUtf8(u8"1対1の操作方式"));
	int controlMode=static_cast<int>(ControlMode::Get());
	const char* controlModes[]={UiUtf8(u8"簡単操作"),UiUtf8(u8"通常操作")};
	if (ImGui::Combo(UiUtf8(u8"操作方式"),&controlMode,controlModes,IM_ARRAYSIZE(controlModes)))
	{
		ControlMode::Set(static_cast<ControlMode::Mode>(controlMode));
		m_attackMoveArmed=false;
	}
	if (ControlMode::saveFailed) ImGui::TextUnformatted(UiUtf8(u8"操作方式を保存できませんでした。"));
	ImGui::TextWrapped(UiUtf8(u8"変更は即時反映・自動保存され、タイトルの設定と共通です。"));
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"1対1のカメラ"));
	ImGui::SliderFloat(UiUtf8(u8"最小ズーム倍率"), &m_spacingSettings.minimumCameraZoom, 0.1f, 1.0f, "%.2f");
	ImGui::TextWrapped(UiUtf8(u8"初期値0.50。大きいほど近づける距離を制限します。変更は即時反映し、下の「対戦設定を保存」で次回起動にも使えます。注視点とフィールドのカメラには影響しません。"));
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"デバッグ：敵の行動"));
	if (ImGui::Button(UiUtf8(m_debugEnemyStopped ? u8"敵の行動を再開" : u8"敵の行動を停止")))
		m_debugEnemyStopped = !m_debugEnemyStopped;
	ImGui::TextWrapped(UiUtf8(m_debugEnemyStopped
		? u8"敵は停止中。移動・通常攻撃・Q・生存中のモーションを一時停止します。発射済みの矢・被ダメージ・死亡演出は継続します。"
		: u8"敵は行動中。この停止状態は保存されません。"));
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"アリーナの森・外周・斜面"));
	ImGui::Checkbox(UiUtf8(u8"森の背景を表示"), &m_spacingSettings.arenaBackdrop.showForest);
	ImGui::SliderFloat(UiUtf8(u8"森の明るさ倍率"), &m_spacingSettings.arenaBackdrop.brightness, 0.0f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"森の模様の大きさ倍率"), &m_spacingSettings.arenaBackdrop.forestScale, 0.25f, 4.0f, "%.2f");
	ImGui::Checkbox(UiUtf8(u8"外周の影を表示"), &m_spacingSettings.arenaBackdrop.showShadow);
	ImGui::SliderFloat(UiUtf8(u8"外周の影の濃さ"), &m_spacingSettings.arenaBackdrop.shadowOpacity, 0.0f, 1.0f, "%.2f");
	ImGui::Checkbox(UiUtf8(u8"外周・遠方の霧を表示"), &m_spacingSettings.arenaBackdrop.showMist);
	ImGui::SliderFloat(UiUtf8(u8"霧の濃さ倍率"), &m_spacingSettings.arenaBackdrop.mistDensity, 0.0f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"斜面の高低差"), &m_spacingSettings.arenaSlopeHeight, 1.0f, 150.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"斜面の広さ"), &m_spacingSettings.arenaSlopeWidth, 40.0f, 400.0f, "%.1f");
	ImGui::TextWrapped(UiUtf8(u8"即時反映。森の大きさは木々の模様の倍率です。斜面を変えると森の高さと岩・木の接地も追従します。戦闘範囲は変わりません。"));
	if (ImGui::Button(UiUtf8(u8"アリーナ背景設定を保存")))
		m_spacingSettingsStatus = SaveSpacingSettings() ? UiUtf8(u8"対戦設定に背景・斜面を保存しました") : UiUtf8(u8"設定を保存できませんでした");
	if (ImGui::Button(UiUtf8(u8"アリーナ背景・斜面を初期値に戻す")))
	{
		/** @details （詳細）背景だけを現在の既定値へ戻し、攻撃やAIなど他の対戦設定は維持する。 */
		const SpacingMatchSettings defaults;
		m_spacingSettings.arenaBackdrop = defaults.arenaBackdrop;
		m_spacingSettings.arenaSlopeHeight = defaults.arenaSlopeHeight;
		m_spacingSettings.arenaSlopeWidth = defaults.arenaSlopeWidth;
		m_spacingSettingsStatus = UiUtf8(u8"アリーナ背景を初期値へ戻しました。次回起動にも使う場合は保存してください。");
	}
	ImGui::TextWrapped(UiUtf8(u8"初期値：表示は全てON／明るさ1.10／模様0.55／影0.38／霧0.85／高低差40／広さ210。下の「対戦設定を保存」でも保存できます。"));
	ImGui::Separator();
	if (ImGui::CollapsingHeader(UiUtf8(u8"キャラクターの影・光")))
	{
		ImGui::TextWrapped(UiUtf8(u8"自分と敵に共通。変更はすぐに反映され、下の「対戦設定を保存」で次回起動時にも使えます。"));
		ImGui::Checkbox(UiUtf8(u8"デプスシャドウを表示"), &m_spacingSettings.showDepthShadow);
		ImGui::SliderFloat(UiUtf8(u8"デプスシャドウの濃さ"), &m_spacingSettings.depthShadowOpacity, 0.0f, 1.0f, "%.2f");
		ImGui::SliderFloat(UiUtf8(u8"デプスシャドウの大きさ"), &m_spacingSettings.depthShadowScale, 0.5f, 2.0f, UiUtf8(u8"%.2f倍"));
		ImGui::TextWrapped(UiUtf8(u8"大きさは足元を基準に影の形だけを拡大・縮小します。"));
		ImGui::Checkbox(UiUtf8(u8"足元の簡易影を表示"), &m_spacingSettings.showFootShadow);
		ImGui::SliderFloat(UiUtf8(u8"足元の簡易影の濃さ"), &m_spacingSettings.footShadowOpacity, 0.0f, 1.0f, "%.2f");
		ImGui::SliderFloat(UiUtf8(u8"足元の簡易影の半径"), &m_spacingSettings.footShadowRadius, 1.0f, 60.0f, "%.1f");
		ImGui::SliderFloat(UiUtf8(u8"光が進む水平方向"), &m_spacingSettings.shadowLightAzimuth, -180.0f, 180.0f, UiUtf8(u8"%.1f度"));
		ImGui::SliderFloat(UiUtf8(u8"地面から見た光の高さ"), &m_spacingSettings.shadowLightElevation, 20.0f, 90.0f, UiUtf8(u8"%.1f度"));
		ImGui::TextWrapped(UiUtf8(u8"光の向きはフィールドやキャラクターの明るさにも反映します。90度は真上からの光です。"));
	}
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"対戦UI"));
	GlobalAudio::DrawDebugControls();
	ImGui::TextUnformatted(UiUtf8(u8"一対一専用の音量"));
	if(ImGui::SliderFloat(UiUtf8(u8"一対一のSE全体音量"),&m_spacingSettings.seVolume,0,1,"%.2f"))
		m_sound.SetMasterVolume(m_spacingSettings.seVolume);
	ImGui::TextWrapped(UiUtf8(u8"命中・資源取得・秒読み・開戦・勝敗のSEに共通で掛かります。各音の個別音量との掛け算です。タイトル・敵選択のSEやBGMは変わりません。"));
	if(ImGui::Button(UiUtf8(u8"一対一SE音量を保存"))) SaveSpacingSettings();
	ImGui::SameLine();
	if(ImGui::Button(UiUtf8(u8"一対一SE音量を初期値に戻す"))) {m_spacingSettings.seVolume=1; m_sound.SetMasterVolume(1);}
	BgmManager::DrawControls(true);
	ImGui::TextUnformatted(UiUtf8(u8"頭上HPバー：外枠に対する内側ゲージの位置"));
	ImGui::DragFloat(UiUtf8(u8"自分のゲージ横位置"), &m_spacingSettings.playerGaugeOffset.x, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::DragFloat(UiUtf8(u8"自分のゲージ縦位置"), &m_spacingSettings.playerGaugeOffset.y, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"自分のゲージ横幅倍率"), &m_spacingSettings.playerGaugeScale.x, 0.05f, 1.5f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"自分のゲージ縦幅倍率"), &m_spacingSettings.playerGaugeScale.y, 0.05f, 1.5f, "%.2f");
	ImGui::DragFloat(UiUtf8(u8"敵のゲージ横位置"), &m_spacingSettings.enemyGaugeOffset.x, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::DragFloat(UiUtf8(u8"敵のゲージ縦位置"), &m_spacingSettings.enemyGaugeOffset.y, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"敵のゲージ横幅倍率"), &m_spacingSettings.enemyGaugeScale.x, 0.05f, 1.5f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"敵のゲージ縦幅倍率"), &m_spacingSettings.enemyGaugeScale.y, 0.05f, 1.5f, "%.2f");
	ImGui::TextWrapped(UiUtf8(u8"幅の倍率は外枠基準です。横幅0.90・縦幅0.38が従来のサイズです。"));
	ImGui::TextWrapped(UiUtf8(u8"即時反映。横＋は右、縦＋は上。ゲージ・減少部分・黒線に共通。「対戦設定を保存」で次回起動にも使えます。"));
	DebugControlGuide();
	DebugBattleCountdown();
	DebugBattleEnding();
	ImGui::Separator();
	if (ImGui::CollapsingHeader(UiUtf8(u8"歓迎・結果画面の文字と色")))
	{
		const char* names[] = {
			UiUtf8(u8"歓迎: 見出し"), UiUtf8(u8"歓迎: 説明"),
			UiUtf8(u8"歓迎: 勝利条件"), UiUtf8(u8"歓迎: 操作説明"),
			UiUtf8(u8"歓迎: 開始ボタン"), UiUtf8(u8"結果: 見出し"),
			UiUtf8(u8"結果: 勝利"), UiUtf8(u8"結果: 敗北"),
			UiUtf8(u8"結果: スコア"), UiUtf8(u8"結果: スコア説明"),
			UiUtf8(u8"結果: HP"), UiUtf8(u8"結果: 資源"),
			UiUtf8(u8"結果: 再戦ボタン")
		};
		for (int i = 0; i < OverlayLineCount; ++i)
		{
			auto& line = m_spacingSettings.overlay[i];
			ImGui::PushID(i);
			char textBuffer[512]{};
			std::snprintf(textBuffer, sizeof(textBuffer), "%s", line.text.c_str());
			if (ImGui::InputText(names[i], textBuffer, sizeof(textBuffer))) line.text = textBuffer;
			ImGui::ColorEdit4(UiUtf8(u8"文字色"), line.color.data(),
				ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf);
			ImGui::Separator();
			ImGui::PopID();
		}
		ImGui::TextWrapped(UiUtf8(u8"数値表示には {you} {ai} {playerHP} {enemyHP} {maxHP} を使えます。変更は即時反映され、下の「対戦設定を保存」で保存します。"));
		if (ImGui::Button(UiUtf8(u8"歓迎・結果の文字と色を初期化")))
			m_spacingSettings.overlay = SpacingMatchSettings{}.overlay;
	}
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"1対1 / 初期HP %d"), m_spacingSettings.hp);
	ImGui::Text(UiUtf8(u8"自分のHP: %d / %d"), m_player ? m_player->GetHP() : 0, m_spacingSettings.hp);
	for (const auto& candidate : m_enemies)
	{
		const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
		if (boss) ImGui::Text(UiUtf8(u8"AIのHP: %d / %d"), boss->GetHP(), m_spacingSettings.hp);
	}
	ImGui::Text(UiUtf8(u8"Q再使用 %.1f秒 / %s / 硬直 %.2f秒"),
		m_playerPoke.cooldownTimer,
		m_playerPoke.aiming ? UiUtf8(u8"移動しながら狙い中") :
		m_playerPoke.windingUp ? UiUtf8(u8"発射モーション中") : UiUtf8(u8"待機中"),
		m_playerPoke.recoveryTimer);
	ImGui::Text(UiUtf8(u8"敵陣の滞在: %.1f秒 / 猶予 %.1f秒"), m_playerTerritoryTimer, m_spacingSettings.territoryGraceSeconds);
	ImGui::Text(UiUtf8(u8"資源: 自分 %d / AI %d (5個で勝利)"), m_playerResources, m_enemyResources);
	ImGui::Text(UiUtf8(u8"資源: %s / 次の出現 %.1f秒 / 右クリック・アタックムーブで攻撃"),
		m_resource.IsDead() ? UiUtf8(u8"待機中") : UiUtf8(u8"出現中"), m_resourceTimer);
	if (!m_aiReason.empty())
		ImGui::TextWrapped(UiUtf8(u8"AIの狙い: %s / 次の判断 %.2f秒"),
			m_aiReason.c_str(), m_aiIntentRemaining);
	if (m_matchResultReady)
	{
		const bool won = m_matchWinner == 1;
		ImGui::TextColored(won ? ImVec4(0.3f, 1.0f, 0.45f, 1.0f) : ImVec4(1.0f, 0.3f, 0.25f, 1.0f),
			won ? UiUtf8(u8"勝利") : UiUtf8(u8"敗北"));
	}
	else if (m_spacingMatchEnded)
		ImGui::TextUnformatted(UiUtf8(u8"死亡モーション再生中。終了後に試合結果を表示します。"));
	ImGui::TextUnformatted(ControlMode::Get()==ControlMode::Mode::Easy ?
		UiUtf8(u8"右クリック: 移動・直接攻撃   左クリック: アタックムーブ   R: 再戦") :
		UiUtf8(u8"右クリック: 移動・直接攻撃   A → 左クリック: アタックムーブ   R: 再戦"));
	if (m_attackMoveArmed)
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.25f, 1.0f), UiUtf8(u8"アタックムーブ: 攻撃地点を左クリック"));
	ImGui::BeginDisabled(m_spacingMatchEnded && !m_matchResultReady);
	if (ImGui::Button(UiUtf8(u8"再戦 (R)"))) RequestRematch();
	ImGui::EndDisabled();
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"移動・AI"));
	/** @details （詳細）普段の調整は六項目へ集約する。個性の選択は保存済みの値を復元し、適用ボタンだけがプリセットで上書きする。 */
	const char* behaviorNames[]={UiUtf8(u8"追撃型"),UiUtf8(u8"資源型"),UiUtf8(u8"迎撃型")};
	/** @details （詳細）直接対戦のタイプ切替は対戦相手の記録だけを変え、保存用のタイプを上書きしない。 */
	const bool selectedOpponent=SceneManager::Campaign().directBattle && SceneManager::Opponent().type>=0 && SceneManager::Opponent().type<3;
	int& behaviorType=selectedOpponent ? SceneManager::Opponent().type : m_spacingSettings.aiBehaviorType;
	bool behaviorChanged=ImGui::Combo(UiUtf8(u8"敵の個性"),&behaviorType,behaviorNames,3);
	auto& behavior=m_spacingSettings.aiBehaviors[behaviorType];
	static int behaviorPresetSelection=0;
	ImGui::Combo(UiUtf8(u8"個性プリセット"),&behaviorPresetSelection,behaviorNames,3);
	if(ImGui::Button(UiUtf8(u8"個性プリセットを適用"))) { behavior=AiUtility::BehaviorPreset(behaviorPresetSelection); behaviorChanged=true; }
	const char* behaviorLabels[]={UiUtf8(u8"攻め込み"),UiUtf8(u8"追撃"),UiUtf8(u8"資源優先"),UiUtf8(u8"迎撃"),UiUtf8(u8"安全優先"),UiUtf8(u8"Q使用積極性")};
	const char* behaviorHelp[]={UiUtf8(u8"自分から距離を詰めて攻撃機会を作ります。射程内の通常攻撃の価値は下げません。"),
		UiUtf8(u8"下がる相手に対して接近を続ける価値を変えます。相手の移動は遅延観測から判断します。"),
		UiUtf8(u8"通常攻撃・Q・両取りと、資源を待つ位置取りを共通して重視します。"),
		UiUtf8(u8"遠い相手を追わず、射程境界で接近を待つ位置取りを重視します。"),
		UiUtf8(u8"攻撃待ちの撤退とQ中の反撃リスクを重視します。陣地からの緊急帰還は倍率と独立です。"),
		UiUtf8(u8"高いほどQの消費を惜しみません。射程・待ち時間・攻撃確定中の制限は守ります。")};
	for(int field=0;field<6;++field) {
		behaviorChanged|=ImGui::SliderFloat(behaviorLabels[field],&(behavior.*kBehaviorMembers[field]),0.5f,2.0f,UiUtf8(u8"%.2f倍"));
		if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",behaviorHelp[field]);
	}
	int matchedBehavior=-1;
	for(int preset=0;preset<3;++preset) {
		const auto values=AiUtility::BehaviorPreset(preset); bool matches=true;
		for(int field=0;field<6;++field) if(std::abs(behavior.*kBehaviorMembers[field]-values.*kBehaviorMembers[field])>0.00001f) matches=false;
		if(matches) matchedBehavior=preset;
	}
	ImGui::Text(UiUtf8(u8"現在の設定：%s"),matchedBehavior<0 ? UiUtf8(u8"カスタム") : behaviorNames[matchedBehavior]);
	if(ImGui::Button(UiUtf8(u8"この個性を初期値に戻す"))) { behavior=AiUtility::BehaviorPreset(behaviorType); behaviorChanged=true; }
	if(behaviorChanged) { m_aiIntentRemaining=0; m_aiUtilityHasResult=false; }
	ImGui::TextWrapped(UiUtf8(u8"1.00倍が基準です。個性ごとに保存されます。下の「対戦設定を保存」で次回起動へ引き継ぎます。"));
	if(!selectedOpponent && !m_spacingSettings.aiBehaviorEnabled) ImGui::TextUnformatted(UiUtf8(u8"現在は旧AIで比較中です。六項目を使うには下の比較設定を切り替えてください。"));
	if(ImGui::TreeNode(UiUtf8(u8"比較・検証用：旧AI")))
	{
		ImGui::BeginDisabled(selectedOpponent);
		bool legacy=!m_spacingSettings.aiBehaviorEnabled;
		if(ImGui::Checkbox(UiUtf8(u8"旧AIで動かす"),&legacy)) { m_spacingSettings.aiBehaviorEnabled=!legacy; m_aiIntentRemaining=0; m_aiUtilityHasResult=false; }
		ImGui::EndDisabled();
		if(selectedOpponent) ImGui::TextUnformatted(UiUtf8(u8"開始前に選んだ3タイプのAIで対戦中です。"));
		ImGui::TextWrapped(UiUtf8(u8"以下の旧倍率は六項目の個性には影響しません。旧AIで動かす時だけ使用します。"));
	/** @details （詳細）旧AIの4タイプと各倍率を復元する。変更は攻撃動作を保護したうえで次の判断へ反映する。 */
	static const char* aiStyleNames[] = {
		UiUtf8(u8"標準（現在のAI）"), UiUtf8(u8"キル優先"), UiUtf8(u8"資源優先・戦闘回避"),
		UiUtf8(u8"改良型（駆け引き重視）")
	};
	if (ImGui::Combo(UiUtf8(u8"敵AIのタイプ"), &m_spacingSettings.aiStyle, aiStyleNames, IM_ARRAYSIZE(aiStyleNames)))
		{ m_aiUtilityHasResult = false; m_aiIntentRemaining = 0.0f; }
	if (m_spacingSettings.aiStyle == 0)
		ImGui::TextWrapped(UiUtf8(u8"攻撃・資源・防衛・撤退・Qの点数をバランスよく比較します。"));
	else if (m_spacingSettings.aiStyle == 1)
		ImGui::TextWrapped(UiUtf8(u8"攻撃とQの点数を高めます。相手が大きく下がれば資源も狙います。"));
	else if (m_spacingSettings.aiStyle == 2)
		ImGui::TextWrapped(UiUtf8(u8"資源と安全な位置取りの点数を高めます。自陣に入った相手には攻撃も選びます。"));
	else
		ImGui::TextWrapped(UiUtf8(u8"攻撃の戻り時間、資源の取り合い、HP差を見て、攻撃・資源取得・資源付近での待ち伏せを選びます。反応遅延と判断維持は共通設定です。"));
	if (ImGui::TreeNode(UiUtf8(u8"Utility AIの行動倍率")))
	{
		ImGui::TextWrapped(UiUtf8(u8"選択中のAIタイプだけを調整します。1.00倍が基準で、大きいほどその行動を選びやすくなります。次の判断から反映されます。"));
		AiUtility::Weights& weights = m_spacingSettings.aiUtilityWeights[std::clamp(m_spacingSettings.aiStyle, 0, 3)];
		bool changed = false;
		changed |= ImGui::SliderFloat(UiUtf8(u8"通常攻撃の重み"), &weights.attack, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"資源取得の重み"), &weights.resource, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"防衛の重み"), &weights.defend, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"撤退の重み"), &weights.retreat, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"Q牽制の重み"), &weights.poke, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"資源付近で妨害する重み"), &weights.contestResource, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		if (ImGui::Button(UiUtf8(u8"選択中AIの重みを初期化")))
		{
			weights = SpacingMatchSettings{}.aiUtilityWeights[std::clamp(m_spacingSettings.aiStyle, 0, 3)];
			m_spacingSettings.aiResourcePresets[std::clamp(m_spacingSettings.aiStyle, 0, 3)] = 0;
			changed = true;
		}
		if (changed) { m_aiUtilityHasResult = false; m_aiIntentRemaining = 0.0f; }
		ImGui::TextWrapped(UiUtf8(u8"再起動後も使うには、画面下の「対戦設定を保存」を押してください。"));
		ImGui::TreePop();
	}
	if (ImGui::TreeNode(UiUtf8(u8"資源取得の判断係数")))
	{
		/** @details （詳細）現在選択しているAIの係数だけを編集し、次の通常判断から反映する。 */
		const int style = std::clamp(m_spacingSettings.aiStyle, 0, 3);
		auto& resource = m_spacingSettings.aiUtilityWeights[style].resourceDecision;
		int& appliedPreset = m_spacingSettings.aiResourcePresets[style];
		int& selection = m_resourcePresetSelections[style];
		if (selection < 0 || selection >= static_cast<int>(std::size(kResourceDecisionPresets)))
			selection = MatchesResourcePreset(resource, appliedPreset) ? appliedPreset : 0;
		ImGui::TextWrapped(UiUtf8(u8"選択中のAI専用です。取得倍率と両取り倍率は1.00が基準。既存の行動倍率も掛けます。変更は次の判断から反映します。"));
		bool changed = false;
		/** @details （詳細）選択だけでは数値を変更せず、適用ボタンで七項目をまとめて反映する。 */
		if (ImGui::BeginCombo(UiUtf8(u8"資源判断プリセット"), kResourceDecisionPresets[selection].name))
		{
			for (int preset = 0; preset < static_cast<int>(std::size(kResourceDecisionPresets)); ++preset)
			{
				if (ImGui::Selectable(kResourceDecisionPresets[preset].name, selection == preset)) selection = preset;
				if (selection == preset) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (ImGui::Button(UiUtf8(u8"選択したプリセットを適用")))
		{
			resource = kResourceDecisionPresets[selection].values;
			appliedPreset = selection;
			changed = true;
		}
		ImGui::TextWrapped(UiUtf8(u8"調整開始用の数値セットです。適用するのは選択中AIの七係数だけです。"));
		for (const auto& field : kResourceDecisionFields)
			if (ImGui::SliderFloat(field.label, &(resource.*field.member), 0.0f, field.maximum, "%.2f"))
			{
				/** @details （詳細）一項目でも手動調整したら、プリセット名ではなくカスタムとして保存する。 */
				appliedPreset = -1;
				changed = true;
			}
		if (!MatchesResourcePreset(resource, appliedPreset)) appliedPreset = -1;
		ImGui::Text(UiUtf8(u8"現在の設定: %s"), appliedPreset >= 0 ? kResourceDecisionPresets[appliedPreset].name : UiUtf8(u8"カスタム"));
		ImGui::TextWrapped(UiUtf8(u8"反撃リスクとQ温存を大きくするとQを控えます。反撃リスクは相手だけを狙うQにも適用します。両取りはQ取得点に追加評価を加える方式です。"));
		if (ImGui::Button(UiUtf8(u8"選択中AIの資源判断係数を初期化")))
		{
			resource = AiUtility::ResourceDecision{};
			appliedPreset = 0;
			selection = 0;
			changed = true;
		}
		if (changed) { m_aiUtilityHasResult = false; m_aiIntentRemaining = 0.0f; }
		ImGui::TextWrapped(UiUtf8(u8"再起動後も使うには、下の「対戦設定を保存」を押してください。"));
		ImGui::TreePop();
	}
		ImGui::TreePop();
	}
	if (ImGui::TreeNode(UiUtf8(u8"Utility AIの評価点")))
	{
		ImGui::TextWrapped(UiUtf8(u8"緊急のQ回避・陣地帰還は点数より優先します。以下は前回の通常行動判断時の点数です。"));
		if (m_aiUtilityHasResult)
		{
			const char* qNames[] = { UiUtf8(u8"Q・相手"), UiUtf8(u8"Q・資源"), UiUtf8(u8"Q・両取り") };
			for (int aim = 0; aim < 3; ++aim)
				if (m_aiUtilityResult.pokeScores[aim] >= 0.0f)
					ImGui::Text("%s: %.2f", qNames[aim], m_aiUtilityResult.pokeScores[aim]);
				else ImGui::Text(UiUtf8(u8"%s: 候補外"), qNames[aim]);
			for (const AiUtility::Score& score : m_aiUtilityResult.scores)
			{
				const char* name = UiUtf8(u8"防衛");
				switch (score.state)
				{
				case MatchIntent::Attack: name = UiUtf8(u8"攻撃"); break;
				case MatchIntent::Resource: name = UiUtf8(u8"資源"); break;
				case MatchIntent::Retreat: name = UiUtf8(u8"撤退"); break;
				case MatchIntent::Poke: name = UiUtf8(u8"Q牽制"); break;
				case MatchIntent::ContestResource: name = UiUtf8(u8"資源妨害"); break;
				default: break;
				}
				if (score.available)
					ImGui::Text(UiUtf8(u8"%s: %.2f (戦術 %+0.2f)%s"), name, score.value, score.tacticalAdjustment,
						score.state == m_aiUtilityResult.choice ? UiUtf8(u8"  選択") : "");
				else
					ImGui::Text(UiUtf8(u8"%s: 候補外"), name);
			}
		}
		else ImGui::TextUnformatted(UiUtf8(u8"初回判断前"));
		ImGui::TreePop();
	}
	DrawAiDiagnostics();
	ImGui::SliderFloat(UiUtf8(u8"AIの移動速度"), &m_spacingSettings.enemyMoveSpeed, 50.0f, 500.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"AIの観測遅延"), &m_spacingSettings.aiReaction, 0.0f, 0.6f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"AIの判断維持"), &m_spacingSettings.aiCommitment, 0.1f, 1.5f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"AIが引く距離"), &m_spacingSettings.aiRetreatDistance, 20.0f, 300.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"自分の移動速度"), &m_spacingSettings.playerMoveSpeed, 50.0f, 500.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の弾速"), &m_spacingSettings.autoProjectileSpeed, 100.0f, 1800.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"自分の通常攻撃が狙う高さ"), &m_spacingSettings.playerAutoAimHeight, 0.0f, 120.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"AIの通常攻撃が狙う高さ"), &m_spacingSettings.enemyAutoAimHeight, 0.0f, 120.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"AIのQ回避距離"), &m_spacingSettings.aiDodgeDistance, 20.0f, 250.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"資源の再出現間隔"), &m_spacingSettings.resourceInterval, 0.5f, 30.0f, UiUtf8(u8"%.1f秒"));
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"資源モデルの出現演出"));
	ImGui::SliderFloat(UiUtf8(u8"資源モデルの大きさ"), &m_spacingSettings.resourceModelScale, 0.1f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"資源モデルの上下位置"), &m_spacingSettings.resourceModelOffsetY, -100.0f, 100.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"資源のせり上がる距離"), &m_spacingSettings.resourceRiseDistance, 0.0f, 150.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"取得前に見せる時間"), &m_spacingSettings.resourcePreviewSeconds, 0.0f, 10.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"取得前の大きさ（通常比）"), &m_spacingSettings.resourcePreviewScale, 0.05f, 1.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"取得可能後の拡大時間"), &m_spacingSettings.resourceAppearSeconds, 0.0f, 3.0f, UiUtf8(u8"%.2f秒"));
	ImGui::TextWrapped(UiUtf8(u8"取得前は小さいモデルがせり上がり、取得可能になってから通常サイズへ拡大します。攻撃判定は取得可能になるまで無効です。"));
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"通常攻撃"));
	ImGui::Checkbox(UiUtf8(u8"通常攻撃の調整用モデルを表示"), &m_spacingSettings.showAutoArrowPreview);
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢モデルの大きさ"), &m_spacingSettings.autoArrowModelScale, 0.25f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢の当たり判定半径"), &m_spacingSettings.autoProjectileHitRadius, 0.5f, 50.0f, UiUtf8(u8"%.1f"));
	ImGui::Checkbox(UiUtf8(u8"通常攻撃の矢の当たり判定を表示"), &m_spacingSettings.showAutoProjectileHitbox);
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢の光の大きさ"), &m_spacingSettings.autoArrowGlowScale, 0.0f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢の光の強さ"), &m_spacingSettings.autoArrowGlowIntensity, 0.0f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::TextWrapped(UiUtf8(u8"自分・敵の矢に共通で即時反映します。光の大きさ・強さを0にすると光を消せます。矢モデルや当たり判定の大きさは変わりません。下の「対戦設定を保存」で次回起動後も使えます。"));
	if (ImGui::CollapsingHeader(UiUtf8(u8"矢の生成位置（通常攻撃・Q）")))
	{
		ImGui::TextWrapped(UiUtf8(u8"Xは左右、Yは高さ、Zは前後。各キャラクターが向く方向を基準にした位置です。Qは狙い方向が基準です。変更は次の発射から反映し、下の「対戦設定を保存」で次回起動後も使えます。"));
		/** @brief （概要）四種類の矢を同じ操作で調整し、入力値を安全な範囲に収める。
		 *  @param label （引数）画面に表示する矢の種類。
		 *  @param offset （引数）設定に保存する三軸のずれ。
		 */
		const auto drawSpawnOffset = [](const char* label, Vector3& offset)
		{
			if (ImGui::DragFloat3(label, &offset.x, 0.5f, -200.0f, 200.0f, "%.1f"))
			{
				offset.x = std::clamp(offset.x, -200.0f, 200.0f);
				offset.y = std::clamp(offset.y, -200.0f, 200.0f);
				offset.z = std::clamp(offset.z, -200.0f, 200.0f);
			}
		};
		drawSpawnOffset(UiUtf8(u8"自分の通常攻撃 X/Y/Z"), m_spacingSettings.playerAutoSpawnOffset);
		drawSpawnOffset(UiUtf8(u8"敵の通常攻撃 X/Y/Z"), m_spacingSettings.enemyAutoSpawnOffset);
		drawSpawnOffset(UiUtf8(u8"自分のQ X/Y/Z"), m_spacingSettings.playerQSpawnOffset);
		drawSpawnOffset(UiUtf8(u8"敵のQ X/Y/Z"), m_spacingSettings.enemyQSpawnOffset);
	}
    ImGui::TextWrapped(UiUtf8(u8"動作時間は攻撃開始時、矢の弾速・判定・威力は発射時に固定します。設定変更は次の動作・発射から反映します。双方の通常攻撃は同じ移動区間判定を使います。"));
    ImGui::TextWrapped(UiUtf8(u8"先に命中して勝利条件を満たした側が勝利。完全同時は先に発射した攻撃、発射も同時なら登録順で決定します。与ダメージには自陣のダメージも加算します。"));
	ImGui::Checkbox(UiUtf8(u8"通常攻撃の狙い線を表示"), &m_spacingSettings.showAutoAttackTelegraph);
	ImGui::Checkbox(UiUtf8(u8"資源への攻撃予告線を表示"), &m_spacingSettings.showResourceAttackTelegraph);
	ImGui::Checkbox(UiUtf8(u8"自分の攻撃対象マーカーを表示"), &m_spacingSettings.showAttackTargetMarker);
	ImGui::Checkbox(UiUtf8(u8"敵AIの攻撃対象マーカーを表示"), &m_spacingSettings.showEnemyAttackTargetMarker);
	ImGui::TextWrapped(UiUtf8(u8"金色は自分、赤色は敵AIが通常攻撃で狙う対象です。両者が同じ資源を狙う時は赤い枠を外側に表示します。それぞれの表示・非表示は「対戦設定を保存」で保存できます。"));
	const auto blendSlider = [](const char* label, float& seconds)
	{
		if (ImGui::SliderFloat(label, &seconds, 0.0f, 1.0f, UiUtf8(u8"%.2f秒")))
			seconds = std::clamp(seconds, 0.0f, 1.0f);
	};
	blendSlider(UiUtf8(u8"待機・移動から通常攻撃への補間時間"), m_spacingSettings.attackEntryTransitionSeconds);
	blendSlider(UiUtf8(u8"待機・移動間の補間時間"), m_spacingSettings.locomotionTransitionSeconds);
	if (ImGui::SliderFloat(UiUtf8(u8"通常攻撃から待機・移動への補間時間"), &m_spacingSettings.attackTransitionSeconds, 0.0f, 1.0f, UiUtf8(u8"%.2f秒")))
		m_spacingSettings.attackTransitionSeconds = std::clamp(m_spacingSettings.attackTransitionSeconds, 0.0f, 1.0f);
	ImGui::TextWrapped(UiUtf8(u8"両者共通。0秒で即切り替え。攻撃周期や移動開始は変わりません。「対戦設定を保存」で保存します。"));
	ImGui::SliderInt(UiUtf8(u8"初期HP"), &m_spacingSettings.hp, 100, 2000);
	ImGui::SliderFloat(UiUtf8(u8"射程"), &m_spacingSettings.attackRange, 50.0f, 500.0f, "%.0f");
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"プレイヤー・敵の当たり判定（カプセル）"));
	ImGui::Checkbox(UiUtf8(u8"自分のカプセルを表示"), &m_drawPlayerBS);
	ImGui::Checkbox(UiUtf8(u8"AIのカプセルを表示"), &m_drawEnemyBS);
	ImGui::SliderFloat(UiUtf8(u8"自分の半径倍率"), &m_spacingSettings.playerHitRadiusScale, 0.25f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"自分の軸の長さ"), &m_spacingSettings.playerHitAxisLength, 0.0f, 120.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"自分の上下位置"), &m_spacingSettings.playerHitOffsetY, -60.0f, 60.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"AIの半径倍率"), &m_spacingSettings.enemyHitRadiusScale, 0.25f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"AIの軸の長さ"), &m_spacingSettings.enemyHitAxisLength, 0.0f, 120.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"AIの上下位置"), &m_spacingSettings.enemyHitOffsetY, -60.0f, 60.0f, "%.1f");
	ImGui::TextWrapped(UiUtf8(u8"半径倍率1.0は従来の横幅。軸の長さで縦方向を調整。クリック・通常攻撃・Qに共通で反映します。"));
	ImGui::SliderFloat(UiUtf8(u8"自分の攻撃周期（小さいほど速い）"), &m_spacingSettings.attackCycle, 0.2f, 3.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"AIの攻撃周期"), &m_spacingSettings.enemyAttackCycle, 0.2f, 3.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"敵陣での攻撃周期"), &m_spacingSettings.enemyTerritoryAttackCycle, 0.2f, 5.0f, UiUtf8(u8"%.2f秒"));
	const auto drawAttackRatios = [&](const char* title, AttackPhaseRatio& ratio, float cycle)
	{
		ImGui::PushID(title);
		ImGui::TextUnformatted(title);
		float prepare = ratio.prepare * 100.0f;
		float commit = ratio.commit * 100.0f;
		float recovery = ratio.recovery * 100.0f;
		if (ImGui::SliderFloat(UiUtf8(u8"攻撃前の比率"), &prepare, 0.0f, 100.0f, "%.1f%%"))
			SetAttackPhaseRatio(ratio, 0, prepare);
		if (ImGui::SliderFloat(UiUtf8(u8"攻撃確定の比率"), &commit, 0.0f, 100.0f, "%.1f%%"))
			SetAttackPhaseRatio(ratio, 1, commit);
		if (ImGui::SliderFloat(UiUtf8(u8"後スキの比率"), &recovery, 0.0f, 100.0f, "%.1f%%"))
			SetAttackPhaseRatio(ratio, 2, recovery);
		ImGui::Text(UiUtf8(u8"通常時の実時間: 攻撃前 %.2f秒 / 確定 %.2f秒 / 後スキ %.2f秒"),
			cycle * ratio.prepare, cycle * ratio.commit, cycle * ratio.recovery);
		ImGui::Text(UiUtf8(u8"敵陣での実時間: 攻撃前 %.2f秒 / 確定 %.2f秒 / 後スキ %.2f秒"),
			m_spacingSettings.enemyTerritoryAttackCycle * ratio.prepare,
			m_spacingSettings.enemyTerritoryAttackCycle * ratio.commit,
			m_spacingSettings.enemyTerritoryAttackCycle * ratio.recovery);
		ImGui::PopID();
	};
	drawAttackRatios(UiUtf8(u8"自分の攻撃内訳（合計100%）"), m_spacingSettings.playerAttackPhases, m_spacingSettings.attackCycle);
	drawAttackRatios(UiUtf8(u8"AIの攻撃内訳（合計100%）"), m_spacingSettings.enemyAttackPhases, m_spacingSettings.enemyAttackCycle);
	ImGui::TextWrapped(UiUtf8(u8"攻撃開始時の周期から各時間を確定します。攻撃前は射程外で不発、確定後は射程外でも発射。後スキ中は移動できます。"));
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"Qスキル（押し続けて移動・狙い、離して発射動作）"));
	ImGui::Checkbox(UiUtf8(u8"Qの調整用モデルを表示"), &m_spacingSettings.showQArrowPreview);
	blendSlider(UiUtf8(u8"待機・移動からQへの補間時間"), m_spacingSettings.qEntryTransitionSeconds);
	ImGui::TextWrapped(UiUtf8(u8"プレイヤーはQを押している間、移動しながら狙い画像の方向を更新できます。離すと方向が確定し、ためモーション後に矢を発射します。"));
	ImGui::Checkbox(UiUtf8(u8"プレイヤーのQ狙い画像を表示"), &m_spacingSettings.showQTelegraph);
	/** @details （詳細）表示設定は照準中にも即時反映する。速度の変更では現在の位相を保持し、光を飛ばさない。 */
	ImGui::SliderFloat(UiUtf8(u8"Q方向画像の濃さ"),&m_spacingSettings.qAimOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"Q照準の光の速さ"),&m_spacingSettings.qAimFlowSpeed,0.0f,4.0f,UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"Q照準の光の濃さ"),&m_spacingSettings.qAimFlowOpacity,0.0f,1.0f,"%.2f");
	ImGui::TextWrapped(UiUtf8(u8"光の速さ1.00倍で約1.8秒周期、0で停止します。本体と光の濃さは独立です。下の「対戦設定を保存」で次回にも反映します。"));
	if(ImGui::Button(UiUtf8(u8"Q照準の見た目を初期値に戻す")))
	{
		m_spacingSettings.qAimOpacity=0.78f;
		m_spacingSettings.qAimFlowSpeed=1.0f;
		m_spacingSettings.qAimFlowOpacity=0.22f;
	}
	ImGui::Checkbox(UiUtf8(u8"Qの弾を表示"), &m_spacingSettings.showQProjectile);
	ImGui::Checkbox(UiUtf8(u8"Qの当たり判定を白いカプセルで表示"), &m_spacingSettings.showQHitbox);
	ImGui::SliderFloat(UiUtf8(u8"Qの基準ため時間（モーション全体）"), &m_spacingSettings.qWindup, 0.0f, 2.5f, UiUtf8(u8"%.2f秒"));
	if (ImGui::SliderFloat(UiUtf8(u8"Qのためアニメーション再生速度"), &m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f, UiUtf8(u8"%.2f倍")))
		m_spacingSettings.qAnimationSpeed = std::clamp(m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f);
	float qReleasePercent = m_spacingSettings.qReleaseTiming * 100.0f;
	if (ImGui::SliderFloat(UiUtf8(u8"Qの矢の発射タイミング"), &qReleasePercent, 0.0f, 100.0f, "%.0f%%"))
		m_spacingSettings.qReleaseTiming = std::clamp(qReleasePercent / 100.0f, 0.0f, 1.0f);
	ImGui::Text(UiUtf8(u8"Qを離してから発射まで %.2f秒（基準ため時間 × 発射%% ÷ 再生速度）"), GetQWindupDuration());
	ImGui::TextWrapped(UiUtf8(u8"発射タイミングはプレイヤー・AIの両方に適用。プレイヤーはQを離した時にためモーションを開始し、指定位置で矢を発射します。"));
	ImGui::SliderFloat(UiUtf8(u8"Qの基準硬直時間（反動全体）"), &m_spacingSettings.qRecovery, 0.0f, 3.0f, UiUtf8(u8"%.2f秒"));
	if (ImGui::SliderFloat(UiUtf8(u8"Qの反動アニメーション再生速度"), &m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f, UiUtf8(u8"%.2f倍")))
		m_spacingSettings.qRecoilAnimationSpeed = std::clamp(m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f);
	ImGui::Text(UiUtf8(u8"実際の硬直・反動の再生時間 %.2f秒（基準硬直時間 ÷ 反動再生速度）"), GetQRecoveryDuration());
	if (ImGui::SliderFloat(UiUtf8(u8"Q反動から待機・移動への補間時間"), &m_spacingSettings.qTransitionSeconds, 0.0f, 1.0f, UiUtf8(u8"%.2f秒")))
		m_spacingSettings.qTransitionSeconds = std::clamp(m_spacingSettings.qTransitionSeconds, 0.0f, 1.0f);
	ImGui::TextWrapped(UiUtf8(u8"0秒で即切り替え。両者共通・次の切り替えから反映。硬直時間や移動開始は変わりません。対戦設定の保存対象です。"));
	ImGui::TextWrapped(UiUtf8(u8"両者共通。反動の終了と硬直解除を同期します。次の発射から反映し、「対戦設定を保存」で再起動後も復元します。"));
	ImGui::SliderFloat(UiUtf8(u8"Qの再使用待ち"), &m_spacingSettings.qCooldown, 0.0f, 10.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"Qの射程"), &m_spacingSettings.qRange, 50.0f, 600.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"Qの弾速"), &m_spacingSettings.qProjectileSpeed, 100.0f, 1800.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"Qの矢モデルの大きさ"), &m_spacingSettings.qArrowModelScale, 0.25f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::TextWrapped(UiUtf8(u8"プレイヤーと敵のQに共通で即時反映します。Qの光も一緒に大きさが変わり、当たり判定の幅は変わりません。対戦設定を保存すると次回起動後も使えます。"));
	ImGui::SliderFloat(UiUtf8(u8"Qの判定半径（狙い画像は直径）"), &m_spacingSettings.qWidth, 1.0f, 100.0f, "%.1f");
	ImGui::TextUnformatted(UiUtf8(u8"白いカプセルの表示調整（当たり判定の形は変わりません）"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の球部分の大きさ"), &m_spacingSettings.qHitboxDisplayRadiusScale, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の軸の長さ"), &m_spacingSettings.qHitboxDisplayLengthScale, 0.1f, 5.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の左右向き補正"), &m_spacingSettings.qHitboxDisplayYawDegrees, -180.0f, 180.0f, UiUtf8(u8"%.0f度"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の上下向き補正"), &m_spacingSettings.qHitboxDisplayPitchDegrees, -180.0f, 180.0f, UiUtf8(u8"%.0f度"));
	ImGui::SliderInt(UiUtf8(u8"Qのダメージ"), &m_spacingSettings.qDamage, 1, 500);
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"陣地"));
	ImGui::Checkbox(UiUtf8(u8"敵陣の残り時間リングを表示"), &m_spacingSettings.showTerritoryRing);
	ImGui::Checkbox(UiUtf8(u8"画面端の敵陣警告を表示"), &m_spacingSettings.showTerritoryEdgeWarning);
	ImGui::ColorEdit3(UiUtf8(u8"残り時間リングの色"), m_spacingSettings.territoryWarningColor.data());
	ImGui::ColorEdit3(UiUtf8(u8"画面端警告の色"), m_spacingSettings.territoryEdgeColor.data());
	ImGui::SliderFloat(UiUtf8(u8"残り時間リングの濃さ"), &m_spacingSettings.territoryRingOpacity, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"画面端警告の濃さ"), &m_spacingSettings.territoryEdgeOpacity, 0.0f, 1.0f, "%.2f");
	ImGui::Checkbox(UiUtf8(u8"敵陣の滞在ペナルティ"), &m_spacingSettings.territoryPenaltyEnabled);
	ImGui::SliderFloat(UiUtf8(u8"ダメージまでの猶予"), &m_spacingSettings.territoryGraceSeconds, 0.0f, 20.0f, UiUtf8(u8"%.1f秒"));
    ImGui::SliderFloat(UiUtf8(u8"AIの帰還安全余裕"), &m_spacingSettings.aiTerritorySafetySeconds, 0.0f, 3.0f, UiUtf8(u8"%.2f秒"));
    ImGui::SliderFloat(UiUtf8(u8"回避先の敵陣ペナルティ"), &m_spacingSettings.aiDodgeTerritoryPenalty, 0.0f, 1000.0f, "%.0f");
    ImGui::SliderFloat(UiUtf8(u8"回避先の通常攻撃射程ペナルティ"), &m_spacingSettings.aiDodgeAttackPenalty, 0.0f, 1000.0f, "%.0f");
    ImGui::TextWrapped(UiUtf8(u8"初回ダメージは猶予時間ちょうど。帰還安全余裕はダメージ時刻を変えません。陣地の時間・ダメージ設定は次の侵入から反映します。"));
	ImGui::SliderFloat(UiUtf8(u8"ダメージ間隔"), &m_spacingSettings.territoryDamageInterval, 0.1f, 10.0f, UiUtf8(u8"%.1f秒"));
	ImGui::SliderInt(UiUtf8(u8"滞在ダメージ"), &m_spacingSettings.territoryDamage, 1, 500);
	/** @brief （概要）選択したマップと境界は次の再戦から適用する。 */
	const char* mapNames[] = { UiUtf8(u8"従来マップ"), UiUtf8(u8"中立地帯マップ") };
	ImGui::Combo(UiUtf8(u8"マップ"), &m_spacingSettings.arenaMap.map, mapNames, 2);
	if (m_spacingSettings.arenaMap.map == 0)
		ImGui::SliderFloat(UiUtf8(u8"陣地の境界X"), &m_spacingSettings.territoryBoundaryX, m_mapMinX, m_mapMaxX, "%.0f");
	else
	{
		ImGui::SliderFloat(UiUtf8(u8"左の境界（左端からの割合）"), &m_spacingSettings.arenaMap.leftFraction, 0.0f, 0.5f, "%.2f");
		ImGui::SliderFloat(UiUtf8(u8"右の境界（左端からの割合）"), &m_spacingSettings.arenaMap.rightFraction, 0.5f, 1.0f, "%.2f");
	}
	ImGui::TextUnformatted(UiUtf8(u8"マップと境界は再戦時に適用されます。"));
	ImGui::Checkbox(UiUtf8(u8"敵の射程を表示"), &m_showEnemyAttackRange);
	/** @details （詳細）射程を常に変更せず見た目だけを即時反映し、既存の対戦設定保存ボタンへまとめる。 */
	ImGui::TextUnformatted(UiUtf8(u8"射程表示の見た目"));
	/** @details （詳細）自分と敵を分け、各表示の位置・大きさ・非表示を独立して調整する。 */
	if (ImGui::TreeNode(UiUtf8(u8"頭上の資源・通常攻撃・Q")))
	{
		/** @brief （概要）位置を細かいドラッグと数値入力の両方で編集する。
		 * @param label （引数）画面に出す位置項目の名前。
		 * @param position （引数）右・下方向へのピクセル補正。
		 * @details （詳細）ドラッグは0.05単位、数値欄のボタンは0.01単位で変更する。
		 * 小数を直接入力でき、手入力した値も保存時の有効範囲にそろえる。 */
		const auto editPosition=[](const char* label,Vector2& position)
		{
			ImGui::PushID(label);
			ImGui::DragFloat2(label,&position.x,0.05f,-1000,1000,"%.3f px");
			ImGui::InputFloat(UiUtf8(u8"Xを数値入力"),&position.x,0.01f,0.1f,"%.3f");
			ImGui::InputFloat(UiUtf8(u8"Yを数値入力"),&position.y,0.01f,0.1f,"%.3f");
			position.x=std::isfinite(position.x) ? std::clamp(position.x,-1000.0f,1000.0f) : 0.0f;
			position.y=std::isfinite(position.y) ? std::clamp(position.y,-1000.0f,1000.0f) : 0.0f;
			ImGui::PopID();
		};
		ImGui::TextWrapped(UiUtf8(u8"位置は小数3桁表示。ドラッグで微調整、数値欄の±で0.01pxずつ変更できます。直接入力も可能です。"));
		ImGui::TextWrapped(UiUtf8(u8"位置は元の配置から右・下へのピクセル補正です。サイズは倍率。下の対戦設定を保存で引き継ぎます。"));
		const char* names[]={UiUtf8(u8"資源5個"),UiUtf8(u8"通常攻撃"),UiUtf8(u8"Q"),UiUtf8(u8"背景の金枠")};
		for (int side=0;side<2;++side)
		{
			ImGui::PushID(side);
			ImGui::TextUnformatted(side==0 ? UiUtf8(u8"プレイヤー") : UiUtf8(u8"敵"));
			/** @details （詳細）全体補正は背景と内容に共通、各パーツの補正はそのパーツだけへ加算する。 */
			auto& layout=m_spacingSettings.overheadLayout[side];
			editPosition(UiUtf8(u8"頭上UI全体の位置 X・Y"),layout.offset);
			ImGui::Checkbox(UiUtf8(u8"配置基準の十字を表示"),&layout.showOrigin);
			ImGui::Checkbox(UiUtf8(u8"各パーツの範囲を表示"),&layout.showBounds);
			if (ImGui::Button(UiUtf8(u8"全体位置と確認表示を初期化"))) layout=SpacingMatchSettings::OverheadLayout{};
			ImGui::TextWrapped(UiUtf8(u8"全体位置は全パーツを移動します。以下の個別位置は各パーツだけに反映され、背景は追従しません。"));
			for (int part=0;part<4;++part)
			{
				ImGui::PushID(part);
				auto& item=m_spacingSettings.overhead[side][part];
				ImGui::TextUnformatted(names[part]);
				ImGui::Checkbox(UiUtf8(u8"表示"),&item.visible);
				editPosition(UiUtf8(u8"位置補正 X・Y"),item.offset);
				ImGui::SliderFloat(UiUtf8(u8"大きさ"),&item.scale,0.25f,3,"%.2f");
				if (part==3)
				{
					ImGui::SliderFloat(UiUtf8(u8"金枠の横幅倍率"),&item.frameSize.x,0.1f,5,"%.2f");
					ImGui::SliderFloat(UiUtf8(u8"金枠の縦幅倍率"),&item.frameSize.y,0.1f,5,"%.2f");
				}
				if (ImGui::Button(UiUtf8(u8"この表示を初期値に戻す"))) item=SpacingMatchSettings::OverheadPart{};
				ImGui::PopID();
			}
			ImGui::PopID();
		}
		ImGui::TreePop();
	}
	ImGui::SliderFloat(UiUtf8(u8"プレイヤー射程の濃さ"),&m_spacingSettings.playerRangeOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"敵射程の濃さ"),&m_spacingSettings.enemyRangeOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"攻撃指示時の塗りの濃さ"),&m_spacingSettings.rangeFillOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"攻撃指示時の塗りの表示時間"),&m_spacingSettings.rangeFillSeconds,0.05f,3.0f,UiUtf8(u8"%.2f 秒"));
	ImGui::SliderFloat(UiUtf8(u8"敵射程内の輪郭強調"),&m_spacingSettings.enemyRangeHighlight,0.0f,1.0f,"%.2f");
	/** @details （詳細）回転は輪郭だけへ即時反映する。塗りと危険方向の強調は回転させない。 */
	for (std::size_t side=0;side<m_spacingSettings.rangeRotation.size();++side)
	{
		ImGui::PushID(static_cast<int>(side));
		ImGui::TextUnformatted(side==0 ? UiUtf8(u8"プレイヤー射程の回転") : UiUtf8(u8"敵射程の回転"));
		auto& rotation=m_spacingSettings.rangeRotation[side];
		ImGui::Checkbox(UiUtf8(u8"輪郭を回転する"),&rotation.enabled);
		int direction=rotation.clockwise ? 0 : 1;
		const char* directions[]={UiUtf8(u8"時計回り"),UiUtf8(u8"反時計回り")};
		if (ImGui::Combo(UiUtf8(u8"回転方向"),&direction,directions,IM_ARRAYSIZE(directions))) rotation.clockwise=direction==0;
		ImGui::SliderFloat(UiUtf8(u8"1周の時間"),&rotation.seconds,5.0f,120.0f,UiUtf8(u8"%.1f 秒"));
		if (ImGui::Button(UiUtf8(u8"回転を初期値に戻す"))) rotation={true,true,side==0 ? 25.0f : 35.0f};
		ImGui::PopID();
	}
	ImGui::TextWrapped(UiUtf8(u8"1周の時間が短いほど速く回ります。OFFでは現在の角度で止まります。敵の強調は常にプレイヤー方向です。下の対戦設定を保存で引き継ぎます。"));
	ImGui::TextWrapped(UiUtf8(u8"見た目は即時反映します。表示時間は次の攻撃指示から適用し、下の対戦設定を保存で次回にも引き継ぎます。"));
	if (ImGui::Button(UiUtf8(u8"対戦設定を保存")))
	{
		m_spacingSettingsStatus = SaveSpacingSettings() ? UiUtf8(u8"設定を保存しました") : UiUtf8(u8"設定を保存できませんでした");
	}
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"調整値を初期化"))) m_spacingSettings = SpacingMatchSettings{};
	if (!m_spacingSettingsStatus.empty()) ImGui::TextUnformatted(m_spacingSettingsStatus.c_str());
}

void BattleScene::DebugDrawOption()
{


	ImGui::Checkbox(UiUtf8(u8"床の当たり判定"), &m_drawFloorCollision);
	ImGui::Checkbox(UiUtf8(u8"壁の当たり判定"), &m_drawWallCollision);
	ImGui::Checkbox(UiUtf8(u8"経路探索グリッド"), &m_drawNavigationGrid);
	ImGui::Checkbox(UiUtf8(u8"自分の経路探索グリッド"), &m_drawPlayerNavigationGrid);
	ImGui::Checkbox(UiUtf8(u8"AIの経路探索グリッド"), &m_drawEnemyNavigationGrid);
	ImGui::Checkbox(UiUtf8(u8"自分の当たり判定"), &m_drawPlayerBS);
	ImGui::Checkbox(UiUtf8(u8"AIの当たり判定"), &m_drawEnemyBS);
	ImGui::Checkbox(UiUtf8(u8"マウス位置の地面判定"), &m_drawMouseHit);
	ImGui::Checkbox(UiUtf8(u8"AIの視界"), &m_drawEnemyView);


}

void BattleScene::ApplyArcherModelScale()
{
	const float scale = m_archerModelBaseScale * m_archerScaleMultiplier;
	m_archerSrt.scale = Vector3(scale, scale, scale);
	m_enemyArcherSrt.scale = m_archerSrt.scale;
	m_archerGroundOffset = -m_archerModelMinY * scale;
}

bool BattleScene::LoadPlayerModelSettings()
{
	const auto settingsPath = RuntimePaths::Settings("player_model_settings.json");
	std::ifstream input(settingsPath, std::ios::binary);
	if (!input)
	{
		return false;
	}

	const std::string json(
		(std::istreambuf_iterator<char>(input)),
		std::istreambuf_iterator<char>());
	float scaleMultiplier = 1.0f;
	Vector3 spawnOffset = Vector3::Zero;
	if (!ReadJsonFloat(json, "characterScaleMultiplier", scaleMultiplier) ||
		!ReadJsonFloat(json, "x", spawnOffset.x) ||
		!ReadJsonFloat(json, "y", spawnOffset.y) ||
		!ReadJsonFloat(json, "z", spawnOffset.z))
	{
		return false;
	}

	m_archerScaleMultiplier = std::clamp(scaleMultiplier, 0.5f, 3.0f);
	spawnOffset.x = std::clamp(spawnOffset.x, -200.0f, 200.0f);
	spawnOffset.y = std::clamp(spawnOffset.y, -200.0f, 200.0f);
	spawnOffset.z = std::clamp(spawnOffset.z, -200.0f, 200.0f);
	// 旧「見た目設定」の通常攻撃位置を、新しい対戦設定の初期値として引き継ぐ。
	m_spacingSettings.playerAutoSpawnOffset = spawnOffset;
	return true;
}

bool BattleScene::SavePlayerModelSettings() const
{
	const auto settingsPath = RuntimePaths::Settings("player_model_settings.json");
	std::ofstream output(RuntimePaths::TemporarySettings(settingsPath), std::ios::binary | std::ios::trunc);
	if (!output)
	{
		return false;
	}

	output << std::fixed << std::setprecision(4)
		<< "{\n"
		<< "  \"characterScaleMultiplier\": " << m_archerScaleMultiplier << ",\n"
		<< "  \"projectileSpawnOffset\": {\n"
		<< "    \"x\": " << m_spacingSettings.playerAutoSpawnOffset.x << ",\n"
		<< "    \"y\": " << m_spacingSettings.playerAutoSpawnOffset.y << ",\n"
		<< "    \"z\": " << m_spacingSettings.playerAutoSpawnOffset.z << "\n"
		<< "  }\n"
		<< "}\n";
	return RuntimePaths::CommitSettings(output, settingsPath);
}

void BattleScene::DebugPlayerModelSettings()
{
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"キャラクターと弾の見た目"));
	if (ImGui::SliderFloat(UiUtf8(u8"キャラクターの大きさ"), &m_archerScaleMultiplier, 0.5f, 3.0f, UiUtf8(u8"%.2f倍")))
	{
		ApplyArcherModelScale();
	}
	ImGui::TextUnformatted(UiUtf8(u8"矢の生成位置は対戦設定で調整できます。"));
	ImGui::TextUnformatted(UiUtf8(u8"通常攻撃の発射時点は「攻撃確定」の終了時です。"));
	if (ImGui::Button(UiUtf8(u8"見た目の設定を初期化")))
	{
		m_archerScaleMultiplier = 1.0f;
		ApplyArcherModelScale();
	}
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"見た目の設定を保存")))
	{
		m_playerModelSettingsStatus = SavePlayerModelSettings()
			? UiUtf8(u8"設定を保存しました")
			: UiUtf8(u8"設定を保存できませんでした");
	}
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"見た目の設定を読み込む")))
	{
		if (LoadPlayerModelSettings())
		{
			ApplyArcherModelScale();
			m_playerModelSettingsStatus = UiUtf8(u8"設定を読み込みました");
		}
		else
		{
			m_playerModelSettingsStatus = UiUtf8(u8"設定を読み込めませんでした");
		}
	}
	if (!m_playerModelSettingsStatus.empty())
	{
		ImGui::TextUnformatted(m_playerModelSettingsStatus.c_str());
	}
	ImGui::Text(UiUtf8(u8"保存先: ユーザーのLocalAppData/LoreofLost/player_model_settings.json"));
}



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

void BattleScene::QueueTerritoryEvents(float dt, BossEnemy* boss)
{
	if(m_practice.Active())return;
    const auto queue = [this, dt](const Vector3& start, const Vector3& end, bool playerVictim,
        double& elapsed, TerritoryClock& clock)
    {
        if (!m_spacingSettings.territoryPenaltyEnabled)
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
    if (boss) queue(m_enemyFrameStart, boss->getPos(), false, m_enemyTerritoryTimer, m_enemyTerritoryClock);
}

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

    // Normal arrows share movement, collision radius and aim clamping for both teams.
    for (auto& arrow : m_projectiles)
    {
        if (arrow->IsDead()) continue;
        const bool resource = arrow->GetTarget() == &m_resource;
        if (resource && (m_resource.IsDead() || arrow->GetTargetGeneration() != m_resource.GetGeneration()))
        { arrow->Kill(); continue; }
        const auto sphere = m_resource.GetWorldBoundingSphere();
        const auto target = resource
            ? GM31::GE::Collision::SetBoundingCapsule(sphere.center, sphere.center, sphere.radius)
            : (arrow->IsFromPlayer() ? EnemyHitCapsule(*boss) : PlayerHitCapsule());
        const Vector3 targetTravel = resource ? Vector3::Zero : (arrow->IsFromPlayer() ? enemyTravel : playerTravel);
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
                arrow->IsFromPlayer(), resource, arrow->GetTargetGeneration(), arrow->GetDamage(), arrow->GetDirection(), false});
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
        if (hit.resource)
        {
            if (m_resource.IsDead() || m_resource.GetGeneration() != hit.generation) continue;
            const Vector3 resourcePosition=m_resource.getPos();
            m_resource.Damage(1);
            int& resources = hit.fromPlayer ? m_playerResources : m_enemyResources;
            ++resources;
            if(hit.fromPlayer && m_practice.Active())m_practice.CollectedResource();
            if (hit.q) m_qOutcomes.Succeed(hit.order);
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

bool BattleScene::TryEndMatch()
{
	if(m_practice.Active())return false;
	if (m_spacingMatchEnded) return true;
	if (!m_player) return false;
	if (m_matchWinner == 0) return false;

	// 勝敗確定と結果画面を分離する。以降は戦闘・AI・入力を更新せず演出だけ進める。
	m_spacingMatchEnded = true;
	m_matchResultReady = false;
	m_playerRangeFlash=0;
	m_matchOverlayTime = 0.0f;
	m_battleEnding.Reset(); m_battleEndingBlackDrawn=false;
	m_battleEnding.Configure(m_spacingSettings.battleEnding[m_matchWinner==1 ? 0 : 1],m_matchWinner==1);
	if (SceneManager::Campaign().directBattle) DebugUI::SetCursorsHidden(true);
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

void BattleScene::UpdateMatchEnding(uint64_t deltatime)
{
	const float dt = static_cast<float>(deltatime) / 1000000.0f;
	m_projectileTrailRenderer.Advance(dt);
	/** @details （詳細）死亡モーションを待つ間にも決着演出を進め、二つの待ち時間を足し合わせない。 */
	if (SceneManager::Campaign().directBattle)
	{
		m_battleEnding.Configure(m_spacingSettings.battleEnding[m_matchWinner==1 ? 0 : 1],m_matchWinner==1);
		m_battleEnding.Advance(dt);
		UpdateBattleEndingAudio();
	}
	if (m_matchResultReady)
	{
		m_matchOverlayTime += dt;
		/** @details （詳細）直接対戦は、死亡モーション・演出時間・暗転の画面提示をすべて確認してからロードする。 */
		if (SceneManager::Campaign().directBattle)
		{
			if (m_battleEnding.CanLeave(m_matchResultReady))
			{
				auto& result=SceneManager::Result();
				result={};
				result.enemyType=SceneManager::Opponent().type>=0 ? SceneManager::Opponent().type : m_spacingSettings.aiBehaviorType;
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
		if (SceneManager::Campaign().encounterPending && m_matchOverlayTime >= 2.5f)
		{
			if (m_campaignReturnFade < 0.0f) m_campaignReturnFade=0.0f;
			else m_campaignReturnFade+=dt;
			if (m_campaignReturnFade >= 0.45f)
			{
				auto& campaign=SceneManager::Campaign();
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

void BattleScene::ResetMatch()
{
    if(SceneManager::Practice().requested)m_practice.Start();else m_practice.Stop();
    m_practicePrepared=BattlePracticeState::Step::Inactive;
    m_practiceExit=m_practiceRetry=false;
	m_gameMenu={};m_menuPauseApplied=m_menuReturnTitle=false;m_sound.SetPaused(false);DebugUI::SetGameMenuOpen(false);
	m_battleEnding.Reset(); m_battleEndingBlackDrawn=false;
	/** @details （詳細）前の勝敗音を止めてから新しい試合へ戻す。読み込み済みの単発素材は保持する。 */
	for (auto label:{SOUND_LABEL_DECISION_SOFT,SOUND_LABEL_VICTORY_REVEAL,SOUND_LABEL_VICTORY_CHIME,
		SOUND_LABEL_DEFEAT_REVEAL,SOUND_LABEL_DEFEAT_CHIME}) m_sound.Stop(label);
	DebugUI::SetCursorsHidden(false);
	/** @details （詳細）前の試合の命中・取得・Q通知を再戦へ持ち越さない。GPU素材は保持する。 */
	m_qOutcomes.Clear(); m_feedbackSprites.clear(); m_hitFeedback={}; m_resourceFeedback={};
	m_qUnavailableFeedback=m_qMissFeedback=0;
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
		if (SceneManager::Campaign().encounterPending)
			m_player->Damage(m_spacingSettings.hp - (std::min)(m_spacingSettings.hp,
				SceneManager::Campaign().encounter.playerHp));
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
		if (SceneManager::Campaign().encounterPending)
			boss->Damage(m_spacingSettings.hp - (std::min)(m_spacingSettings.hp,
				SceneManager::Campaign().encounter.enemyHp));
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

void BattleScene::RequestRematch()
{
	/** @details （詳細）直接対戦の決着後は、調整ボタンからも専用リザルトへの遷移を飛ばさない。 */
	if (m_spacingMatchEnded && SceneManager::Campaign().directBattle) return;
	if (m_spacingMatchEnded && !m_matchResultReady) return;
	SaveSpacingSettings();
	ResetMatch();
}
