/** @file
 * @brief （概要）ダメージ数値の生成・移動・フェード表示。
 */
#include "DamageNumber.h"

#include "../../system/rendering/Renderer.h"
#include "../../system/rendering/Camera.h"

#include <DirectXMath.h>
#include <cmath>
#include <algorithm>

void DamageNumber::Start(
    int damage,
    const Vector3& worldPosition,
    const Vector3& attackDirection,
    const Camera& camera,
    const float& fontsize,
    const D2D1_COLOR_F& color)
{
    m_damage = damage;
    m_healing=false;

    m_baseSize = fontsize;

    m_color = color;

    m_elapsed = 0.0f;
    m_dead = false;

    // --------------------------------
    // 3D座標 → 2D画面座標
    // --------------------------------

    float screenWidth =
        static_cast<float>(Application::GetWidth());

    float screenHeight =
        static_cast<float>(Application::GetHeight());

    DirectX::XMMATRIX world =
        DirectX::XMMatrixIdentity();

    DirectX::XMMATRIX view =
        camera.GetViewMatrix();

    DirectX::XMMATRIX proj =
        camera.GetProjMatrix();

    DirectX::XMVECTOR worldPos =
        DirectX::XMLoadFloat3(
            reinterpret_cast<const DirectX::XMFLOAT3*>(&worldPosition));

    DirectX::XMVECTOR screenPos =
        DirectX::XMVector3Project(
            worldPos,
            0.0f,
            0.0f,
            screenWidth,
            screenHeight,
            0.0f,
            1.0f,
            proj,
            view,
            world);

    DirectX::XMFLOAT3 result;

    DirectX::XMStoreFloat3(
        &result,
        screenPos);

    m_screenPosition =
        Vector2(result.x, result.y);

    m_startPosition = m_screenPosition;

    // --------------------------------
    // 攻撃方向を画面方向に変換
    // --------------------------------

    Vector3 directionPoint =
        worldPosition + attackDirection * 100.0f;

    DirectX::XMVECTOR directionWorld =
        DirectX::XMLoadFloat3(
            reinterpret_cast<const DirectX::XMFLOAT3*>(&directionPoint));

    DirectX::XMVECTOR directionScreen =
        DirectX::XMVector3Project(
            directionWorld,
            0.0f,
            0.0f,
            screenWidth,
            screenHeight,
            0.0f,
            1.0f,
            proj,
            view,
            world);

    DirectX::XMFLOAT3 directionResult;

    DirectX::XMStoreFloat3(
        &directionResult,
        directionScreen);

    Vector2 screenDirection(
        directionResult.x - result.x,
        directionResult.y - result.y
    );

    float length =
        std::sqrt(
            screenDirection.x * screenDirection.x +
            screenDirection.y * screenDirection.y);

    if (length > 0.001f)
    {
        screenDirection.x /= length;
        screenDirection.y /= length;
    }

    m_screenDirection = screenDirection;

    // 最初は少し大きく
    m_scale = 1.0f;
}

void DamageNumber::StartHealing(int amount,const Vector3& position,const Camera& camera)
{
    Start(amount,position,Vector3(0,0,1),camera,24.f,D2D1::ColorF(.55f,1.f,.62f));
    m_healing=true;
}

void DamageNumber::Update(uint64_t delta)
{
    float dt =
        static_cast<float>(delta) / 1000000.0f;

    m_elapsed += dt;

    if (m_elapsed >= m_lifetime)
    {
        m_dead = true;
        return;
    }

    float t =
        m_elapsed / m_lifetime;

    //========================================
    // 移動
    //========================================

    float moveT =
        1.0f - (1.0f - t) * (1.0f - t);

    m_screenPosition =
        m_startPosition +
        m_screenDirection *
        (m_moveDistance * moveT);

    //========================================
    // 拡大 → 縮小
    //========================================

    if (t < m_scaleUpRatio)
    {
        float scaleT =
            t / m_scaleUpRatio;

        m_scale =
            1.0f +
            (m_maxScale - 1.0f) * scaleT;
    }
    else
    {
        float scaleT =
            (t - m_scaleUpRatio) /
            (1.0f - m_scaleUpRatio);

        m_scale =
            m_maxScale -
            (m_maxScale - 1.0f) * scaleT;
    }
}

void DamageNumber::Draw()
{
    wchar_t text[32];

    swprintf_s(
        text,
        m_healing ? L"+%d" : L"%d",
        m_damage
    );

    Renderer::GetDirectWrite().DrawString(
        text,
        m_screenPosition,
        m_baseSize * m_scale,
        m_color,
        D2D1_DRAW_TEXT_OPTIONS_NONE,
        true
    );
}
