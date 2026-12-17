/** @file
 * @brief （概要）半径と角度で表す三次元極座標と、直交座標への変換を扱う。
 */
#pragma once
#include "../core/CommonTypes.h"

// ３Ｄ極座標系
class CPolor3D {
	float m_radius; ///< @brief （概要）原点からの距離。単位は使用先のワールド距離。
	float m_elevation; ///< @brief （概要）Y正方向からの極角（ラジアン）。0で真上、π/2で水平。一般的な水平からの仰角とは異なる。
	float m_azimuth; ///< @brief （概要）XZ平面でX正方向からZ正方向へ測る方位角（ラジアン）。
public:
	CPolor3D() = delete;
	CPolor3D(float radius,
		float elevation,
		float azimuth) : m_radius(radius), m_elevation(elevation), m_azimuth(azimuth) {}
	~CPolor3D() {}

    /** @brief （概要）保持する半径・ラジアン角から、Yを鉛直軸とする直交座標を返す。
     * @return （戻り値）半径と同じ距離単位の位置。 */
	Vector3 ToCartesian() const{
		Vector3 position;

		position.x = m_radius * sinf(m_elevation) * cosf(m_azimuth);
		position.y = m_radius * cosf(m_elevation);
		position.z = m_radius * sinf(m_elevation) * sinf(m_azimuth);

		return position;
	}
};
