/** @file
 * @brief （概要）対戦に使うXZ距離・発射位置・当たり判定形状の座標計算。
 */
#pragma once
#include "../../system/collision/Collision.h"
#include "../../system/math/Transform.h"
#include <algorithm>
#include <cmath>
/** @brief （概要）入力・AI・戦闘・初期化が共有する座標計算。
 * @details （詳細）実行状態や設定を所有せず、入力された座標と形状から値を計算する。 */
namespace BattleGeometry {
	/** @brief （概要）二点の水平距離を求める。
	 * @param a （引数）始点。
	 * @param b （引数）終点。
	 * @return （戻り値）Y座標を含めないXZ平面上の距離。 */
	inline float DistanceXZ(const Vector3& a, const Vector3& b)
	{
		const float dx = a.x - b.x;
		const float dz = a.z - b.z;
		return std::sqrt(dx * dx + dz * dz);
	}

	/** @brief （概要）水平方向を単位ベクトルへ変換する。
	 * @param direction （引数）正規化する方向。
	 * @return （戻り値）水平単位ベクトル。長さが足りない場合は従来のX正方向。 */
	inline Vector3 UnitXZ(Vector3 direction)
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
	inline Vector3 ShotSpawnPosition(const Vector3& base, const Vector3& offset, float yaw)
	{
		return base + Vector3::Transform(offset, Matrix4x4::CreateRotationY(yaw));
	}
	/** @brief （概要）Qの狙い方向に合わせて生成位置を回転する。
	 *  @param base （引数）発射するキャラクターの位置。
	 *  @param offset （引数）Q専用の生成位置のずれ。
	 *  @param direction （引数）Qの水平な発射方向。
	 *  @return （戻り値）予告線と矢が共有する開始位置。
	 */
	inline Vector3 QSpawnPosition(const Vector3& base, const Vector3& offset, const Vector3& direction)
	{
		return ShotSpawnPosition(base, offset, std::atan2(-direction.x, -direction.z));
	}
	/** @brief （概要）水平な線分から点までの最短距離を求める。
	 * @param point （引数）調べる位置。
	 * @param start （引数）線分の始点。
	 * @param end （引数）線分の終点。
	 * @return （戻り値）XZ平面上の最短距離。 */
	inline float SegmentDistanceXZ(const Vector3& point, const Vector3& start, const Vector3& end)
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

	/** @brief （概要）モデル内の球をワールド座標へ変換する。
	 * @param localSphere （引数）モデル内の球。
	 * @param transform （引数）位置・回転・拡縮。
	 * @return （戻り値）最大軸倍率を半径へ反映したワールド球。 */
	inline GM31::GE::Collision::BoundingSphere transformBSphere(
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

	/** @brief （概要）モデル内のカプセルをワールド座標へ変換する。
	 * @param localCapsule （引数）モデル内のカプセル。
	 * @param transform （引数）位置・回転・拡縮。
	 * @return （戻り値）両端と半径を変換したワールドカプセル。 */
	inline GM31::GE::Collision::BoundingCapsule transformBCapsule(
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



}
