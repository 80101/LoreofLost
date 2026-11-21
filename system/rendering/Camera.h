/** @file
 * @brief （概要）基準姿勢、ズーム、シェイク後の姿勢とビュー・投影行列の管理。
 */
#pragma once

#include	"../core/CommonTypes.h"
#include	"Renderer.h"
#include	"../math/CPolar3D.h"
#include	"../../Application.h"

class Camera {
protected:
	Vector3	m_position = Vector3(0.0f, 50.0f, -100.0f);	// カメラ位置

	Vector3		m_lookat{0,0,0};				// 注視点
	Vector3		m_up = { 0,1,0 };		// アップベクトル			
	Matrix4x4	m_viewmtx{};			// ビュー変換行列
	Matrix4x4   m_projmtx{};			// プロジェクション行列

    /** @details （詳細）シェイク前の基準姿勢を保存する。毎回ここから揺れを適用し、前回の揺れを次の基準へ累積しない。 */
	Vector3 m_basePosition = Vector3(0.0f, 50.0f, -100.0f);
	Vector3 m_baseLookat = { 0,0,0 };
	Vector3 m_baseUp = { 0,1,0 };

private:
	float m_zoomRate = 1.0f; ///< @brief （概要）フィールド・対戦で共通のズーム倍率。0.1～1.0に制限する。

public:
	virtual ~Camera(){}
	Camera() = default;

	Camera(Vector3 pos, Vector3 lookat,Vector3 up)
		:m_position(pos),m_lookat(lookat),m_up(up)
		, m_basePosition(pos), m_baseLookat(lookat), m_baseUp(up) {}

	void Init();
	void Dispose();
	void Update();
	void Draw();
	// 通常カメラ操作
	void SetPosition(const Vector3& position) { m_basePosition = position; m_position = position; }
	void SetLookat(const Vector3& position) { m_baseLookat = position; m_lookat = position; }
	void SetUP(const Vector3& up) { m_baseUp = up; m_up = up; }

	void Draw2D() {
		Renderer::SetWorldViewProjection2D();
	}


	Matrix4x4 GetViewMatrix() const { return m_viewmtx; }
	Matrix4x4 GetProjMatrix() const { return m_projmtx; }

	Vector3 GetPosition() const{
		return m_position;
	}
	Vector3 GetLookat() const{
		return m_lookat;
	}
	Vector3 GetUP() const {
		return m_up;
	}

	float GetZoomRate() const // カメラズーム率取得
	{
		return m_zoomRate;
	}
	/** @brief （概要）ホイール操作の増減量を加え、共通のズーム範囲に収める。
	 * @param rate （引数）現在の倍率へ加算する値。負数で拡大、正数で縮小する。
	 * @details （詳細）共通範囲は0.1～1.0。シーン固有の最小倍率は呼び出し側で別途制限する。 */
	void SetZoomRate(const float& rate)
	{
		m_zoomRate += rate;

		if (m_zoomRate < 0.1f)
		{
			m_zoomRate = 0.1f;
		}
		else if (m_zoomRate > 1.0f)
		{
			m_zoomRate = 1.0f;
		}
	}

	void AddOffset(const Vector3& offset)
	{
		m_position += offset;
		m_lookat += offset;
	}

    /** @brief （概要）現在の視線軸まわりにUpベクトルを回す。
     * @param angle （引数）回転角。単位はラジアン。 */
	void AddRotationShake(float angle);

	// シェイク専用処理

	// 前フレームのシェイクを完全に解除
	void ClearShake();

	void ApplyShake(
		const Vector3& positionOffset,
		const Vector3& rotationOffset);
};
