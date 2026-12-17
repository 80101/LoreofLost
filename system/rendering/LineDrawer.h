/** @file
 * @brief （概要）三次元の線分を描く共有資源の初期化・描画・解放。
 */
#pragma once

#include	"../core/CommonTypes.h"

void LineDrawerInit();
void LineDrawerDraw(
	float length,
	Vector3 start,
	Vector3 direction,
	Color col);

void SetLineWidth(float);
