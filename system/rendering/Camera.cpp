/** @file
 * @brief （概要）基準姿勢、ズーム、シェイク後の姿勢とビュー・投影行列の管理。
 */
#include "Renderer.h"
#include "Camera.h"
#include "../../Application.h"

void Camera::Init()
{
}

void Camera::Dispose()
{

}


void Camera::Update()
{

}

void Camera::Draw()
{
	// ビュー変換後列作成
	m_viewmtx = 
		DirectX::XMMatrixLookAtLH(
			m_position, 
			m_lookat, 
			m_up);				// 左手系にした　20230511 by suzuki.tomoki

	// DIRECTXTKのメソッドは右手系　20230511 by suzuki.tomoki
	// 右手系にすると３角形頂点が反時計回りになるので描画されなくなるので注意
	// このコードは確認テストのために残す
	//	m_ViewMatrix = m_ViewMatrix.CreateLookAt(m_Position, m_Target, up);					

	Renderer::SetViewMatrix(&m_viewmtx);

	//プロジェクション行列の生成
	constexpr float fieldOfView = DirectX::XMConvertToRadians(45.0f);    // 視野角
	
	float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());	// アスペクト比	
	float nearPlane = 1.0f;       // ニアクリップ
	float farPlane = 10000.0f;      // ファークリップ

	//プロジェクション行列の生成
	m_projmtx =
		DirectX::XMMatrixPerspectiveFovLH(
			fieldOfView, 
			aspectRatio, 
			nearPlane, 
			farPlane);	// 左手系にした　20230511 by suzuki.tomoki

	// DIRECTXTKのメソッドは右手系　20230511 by suzuki.tomoki
	// 右手系にすると３角形頂点が反時計回りになるので描画されなくなるので注意
	// このコードは確認テストのために残す
//	projectionMatrix = DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(fieldOfView, aspectRatio, nearPlane, farPlane);

	Renderer::SetProjectionMatrix(&m_projmtx);
}

void Camera::AddRotationShake(float angle)
{
    Vector3 forward =
        m_lookat - m_position;

    float length =
        std::sqrt(
            forward.x * forward.x +
            forward.y * forward.y +
            forward.z * forward.z);

    if (length <= 0.0001f)
    {
        return;
    }

    forward.x /= length;
    forward.y /= length;
    forward.z /= length;

    // 現在のUpベクトルを
    // 視線方向を軸に回転させる
    float c = std::cos(angle);
    float s = std::sin(angle);

    Vector3 up = m_up;

    Vector3 rotatedUp;

    // Rodriguesの回転公式
    rotatedUp.x =
        up.x * c
        + (forward.y * up.z - forward.z * up.y) * s
        + forward.x *
        (forward.x * up.x +
            forward.y * up.y +
            forward.z * up.z)
        * (1.0f - c);

    rotatedUp.y =
        up.y * c
        + (forward.z * up.x - forward.x * up.z) * s
        + forward.y *
        (forward.x * up.x +
            forward.y * up.y +
            forward.z * up.z)
        * (1.0f - c);

    rotatedUp.z =
        up.z * c
        + (forward.x * up.y - forward.y * up.x) * s
        + forward.z *
        (forward.x * up.x +
            forward.y * up.y +
            forward.z * up.z)
        * (1.0f - c);

    m_up = rotatedUp;
}

void Camera::ClearShake()
{
    // 前フレームのシェイクを完全に解除
    // 通常時のカメラに戻す
    m_position = m_basePosition;
    m_lookat = m_baseLookat;
    m_up = m_baseUp;
}

void Camera::ApplyShake(const Vector3& positionOffset, const Vector3& rotationOffset)
{
    //==================================================
    // 1. 位置シェイク
    //==================================================

    m_position = m_basePosition + positionOffset;
    m_lookat = m_baseLookat + positionOffset;


    //==================================================
    // 2. 回転シェイク
    //==================================================

    // 今回は rotationOffset.z を
    // カメラのロール回転として使用する
    float angle = rotationOffset.z;


    // カメラの視線方向
    Vector3 forward =
        m_baseLookat - m_basePosition;


    // 正規化
    float length =
        std::sqrt(
            forward.x * forward.x +
            forward.y * forward.y +
            forward.z * forward.z);

    if (length <= 0.0001f)
    {
        m_up = m_baseUp;
        return;
    }

    forward.x /= length;
    forward.y /= length;
    forward.z /= length;


    //==================================================
    // Rodriguesの回転公式
    // 「基準Upベクトル」を
    // 「視線方向」を軸に回転させる
    //==================================================

    float c = std::cos(angle);
    float s = std::sin(angle);

    const Vector3& up = m_baseUp;


    // 内積
    float dot =
        forward.x * up.x +
        forward.y * up.y +
        forward.z * up.z;


    // 外積
    Vector3 cross(
        forward.y * up.z - forward.z * up.y,
        forward.z * up.x - forward.x * up.z,
        forward.x * up.y - forward.y * up.x
    );


    // Rodriguesの回転公式
    Vector3 rotatedUp;

    rotatedUp.x =
        up.x * c +
        cross.x * s +
        forward.x * dot * (1.0f - c);

    rotatedUp.y =
        up.y * c +
        cross.y * s +
        forward.y * dot * (1.0f - c);

    rotatedUp.z =
        up.z * c +
        cross.z * s +
        forward.z * dot * (1.0f - c);


    // シェイク後のUp
    m_up = rotatedUp;
}
