/** @file
 * @brief （概要）箱形状を描く共有資源の初期化・描画・解放。
 */
#pragma once
#include "../core/CommonTypes.h"

void BoxDrawerInit();
void BoxDrawerDraw(
	float width, float height, float depth,
	Color col, float posx, float posy, float posz);
void BoxDrawerDraw(SRT rts, Color col);
void BoxDrawerDraw(Matrix4x4 mtx, Color col);

