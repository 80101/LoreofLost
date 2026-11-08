#pragma once
#include <simplemath.h>
#include "CTexture.h"

// 平面描画の初期化
void PlaneDrawerInit();

// 平面描画
void PlaneDrawerDraw(DirectX::SimpleMath::Vector3 rot,
	float width, float height,
	DirectX::SimpleMath::Color col,
	float posx, float posy, float posz);

/** @brief （概要）指定した変換とテクスチャで平面を描画する。
 *  @param （引数）world 大きさ・角度・位置をまとめた変換行列。
 *  @param （引数）texture 表面に使用する画像。
 *  @param （引数）color テクスチャに掛け合わせる色。
 */
void PlaneDrawerDrawTextured(const DirectX::SimpleMath::Matrix& world, CTexture& texture,
	DirectX::SimpleMath::Color color);

