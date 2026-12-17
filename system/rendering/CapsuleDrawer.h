/** @file
 * @brief （概要）カプセル形状を描く共有資源の初期化・描画・解放。
 */
#pragma once
#include	"../core/CommonTypes.h"
#include    "Renderer.h"
#include	"../math/Transform.h"

void CapsuleDrawerInit();

void CapsuleDrawerDraw(
	float radius,
	float height,
	Color col,
	float posx,
	float posy,
	float posz);

void CapsuleDrawerDraw(SRT srt, Color col);

void CapsuleDrawerDraw(Matrix4x4 mtx, Color col);

void CapsuleDrawerDraw(
	const Vector3& start,
	const Vector3& end,
	float radius,
	Color col);
