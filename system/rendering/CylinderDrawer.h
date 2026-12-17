/** @file
 * @brief （概要）円柱形状を描く共有資源の初期化・描画・解放。
 */
#pragma once

#include	"../core/CommonTypes.h"

void CylinderDrawerInit();
void CylinderDrawerDraw(float radius, float hieght, Color col, float posx, float posy, float posz);
void CylinderDrawerDraw(SRT rts, Color col);
void CylinderDrawerDraw(Matrix4x4 mtx, Color col);
