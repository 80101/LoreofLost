/** @file
 * @brief （概要）平面形状を描く共有資源の初期化・描画・解放。
 */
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
 *  @param world （引数） 大きさ・角度・位置をまとめた変換行列。
 *  @param texture （引数） 表面に使用する画像。
 *  @param color （引数） テクスチャに掛け合わせる色。
 */
void PlaneDrawerDrawTextured(const DirectX::SimpleMath::Matrix& world, CTexture& texture,
	DirectX::SimpleMath::Color color);

