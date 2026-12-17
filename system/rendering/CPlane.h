/** @file
 * @brief （概要）三角形の三頂点から平面方程式と元の頂点情報を保持する。平面メッシュ描画とは別。
 */
#pragma once
#include "../core/CommonTypes.h"

// 平面の方程式を表す構造体
struct Plane {
	float a, b, c, d;
};

// 地形データの面の方程式情報
struct PLANEINFO {
	Plane		plane{};			//平面の方程式
	Vector3		p0{}, p1{}, p2{};	//頂点座標
};

// 平面クラス
class CPlane {
	PLANEINFO	m_planeinfo;
public:
	void MakeEquatation(
			Vector3 p0,
			Vector3 p1,
			Vector3 p2
	);
	PLANEINFO GetPlaneInfo() const{
		return m_planeinfo;
	}
};

