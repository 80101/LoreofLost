/** @file
 * @brief （概要）カメラに向けたHP外枠・ゲージ・遅延減少と破砕の表示。
 */
#pragma once

#include "../../gameplay/objects/GameObject.h"
#include "../../system/core/CommonTypes.h"
#include "../../system/scene/IScene.h"
#include "../../system/rendering/CIndexBuffer.h"
#include "../../system/rendering/CVertexBuffer.h"
#include "../../system/rendering/CMaterial.h"
#include "../common/HealthBarAnimation.h"

class HPBar : public gameobject
{
public:

	HPBar(IScene* scene) : gameobject(scene) {}

	void init() override;
	void update(uint64_t delta) override;
	void draw(uint64_t delta) override;
	void dispose() override;

	// HP設定
	void SetHP(const int& hp);
	void SetMaxHP(const int& maxHP);
	/** @brief （概要）HPバーの黒線を指定したHP間隔で表示する。0なら従来の自動設定を使う。 */
	void SetDividerInterval(int interval);
	/** @brief （概要）再戦時にHPの描画状態を現在値へ即座に戻す。 */
	void ResetVisual();
	/** @brief （概要）被弾後に残る部分を赤にするか指定する。 */
	void SetDamageTrailRed(bool red);
	/** @brief （概要）HP0後の破砕演出を描画中かどうかを返す。 */
	bool IsVisualActive() const;

	// 表示位置設定
	void SetPosition(const Vector3& position);
	/** @brief （概要）頭上UIを同じ外枠へ追従させるため、バーの中心座標を返す。 */
	Vector3 GetPosition() const { return m_position; }
	/** @brief （概要）頭上UIの投影寸法に使う、外枠の幅と高さを返す。 */
	float GetWidth() const { return m_width; }
	float GetHeight() const { return m_height; }

	// カメラのViewMatrix設定
	void SetViewMatrix(const Matrix4x4& viewMatrix);

	// HPバーのサイズ設定
	void SetSize(const float& width, const float& height);

	/** @brief （概要）外枠の平面内で、HPゲージの位置を微調整する。
	 * @param yoffset （引数）カメラから見た上方向への移動量。ワールドの高さではない。
	 * @param xoffset （引数）カメラから見た右方向への移動量。
	 * @details （詳細）枠とゲージの奥行きをそろえ、画面端でも位置関係を保つ。
	 */
	void SetOffset(const float& yoffset, const float& xoffset);
	/** @brief （概要）外枠に対する内側ゲージの横幅・縦幅の倍率を設定する。
	 * @param widthRatio （引数）外枠の横幅に掛ける倍率。
	 * @param heightRatio （引数）外枠の縦幅に掛ける倍率。
	 * @details （詳細）外枠と中心位置は変えず、残量・ダメージ表示・区切り線を共通の寸法にそろえる。 */
	void SetGaugeScale(float widthRatio, float heightRatio);

	// テクスチャ設定
	void SetTexture(
		const std::string& backTexturePath,
		const std::string& hpTexturePath
	);

private:

	// HP情報
	int m_hp = 100;
	int m_maxHP = 100;
	int m_dividerInterval = 0; ///< @brief （概要）黒線を入れるHP間隔。0は自動。
	/** @brief （概要）黄色の残量と破砕演出の進行状態。 */
	HealthBarAnimation m_visual;
	/** @brief （概要）自分のHPバーなら赤、敵などは黄色で減少分を表示する。 */
	bool m_redDamageTrail = false;

	// ワールド座標
	Vector3 m_position{};

	// カメラのViewMatrix
	Matrix4x4 m_viewMatrix = Matrix4x4::Identity;

	// サイズ
	float m_width = 90.0f;
	float m_height = 20.0f;
	bool m_vertexReady = false; ///< @brief （概要）サイズ変更時に更新する頂点バッファを作成済みか。

	/** @brief （概要）外枠と同じ平面で、ゲージを画面の上方向へずらす量。 */
	float m_hpYOffset = 3.3f;
	/** @brief （概要）外枠と同じ平面で、ゲージを画面の右方向へずらす量。 */
	float m_hpXOffset = -0.25f;
	float m_gaugeWidthRatio = 0.9f; ///< @brief （概要）外枠に対する内側ゲージの横幅倍率。
	float m_gaugeHeightRatio = 0.38f; ///< @brief （概要）外枠に対する内側ゲージの縦幅倍率。

	// テクスチャのパス
	// HPバー背景
	std::string m_backTexturePath = "assets/texture/HPBar_Back.png";
	// HPゲージ
	std::string m_hpTexturePath = "assets/texture/HPBar_HP.png";

	// -----------------------------
	// 描画用
	// -----------------------------

	CIndexBuffer m_IndexBuffer;
	CVertexBuffer<VERTEX_3D> m_VertexBuffer;

	CMaterial m_Material;
};
