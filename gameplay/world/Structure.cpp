/** @file
 * @brief （概要）攻撃対象となる建造物のHP・当たり判定・表示の基底。
 */
#include "Structure.h"


void Structure::init()
{
    m_srt.pos = Vector3(0, 0, 0);

    m_srt.scale =
        Vector3(1, 1, 1);

    m_srt.rot =
        Vector3(0, 0, 0);

    // HPバー設定
    m_hpBar.SetSize(80.0f, 15.0f);
    m_hpBar.SetOffset(2.5f, -0.3f);

    m_hpBar.SetTexture(
        "assets/texture/HPBar_Back.png",
        "assets/texture/HPBar_Enemy_HP.png"
    );

    m_hpBar.init();
}

void Structure::update(uint64_t delta)
{

    float dtSec = static_cast<float>(delta) / 1000000.0f;

    // 揺れを更新
    UpdateHitShake(dtSec);

    // クリック時の太いアウトラインを一定時間だけ表示
    if (m_selected)
    {
        m_selectedTimer += dtSec;

        if (m_selectedTimer >= m_selectedDuration)
        {
            m_selected = false;
        }
    }

}

void Structure::draw(uint64_t delta)
{

    // HPバー描画
    m_hpBar.draw(delta);

}

void Structure::dispose()
{

}

void Structure::Damage(int damage)
{
    if (m_destroyed)
    {
        return;
    }

    m_hp -= damage;

    if (m_hp <= 0)
    {
        m_hp = 0;

        Destroy();

        OnDestroy();
    }

    // HPバーに反映
    m_hpBar.SetHP(m_hp);
}

SRT Structure::getSRT() const
{
    return gameobject::getSRT();
}

const GM31::GE::Collision::BoundingSphere& Structure::GetWorldBoundingSphere() const
{
    return m_worldBS;
}

const GM31::GE::Collision::BoundingSphere& Structure::GetLocalBoundingSphere() const
{
    return m_localBS;
}

void Structure::SetLocalBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs)
{
    m_localBS = bs;
}


void Structure::SetWorldBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs)
{
    m_worldBS = bs;
}


const GM31::GE::Collision::BoundingCapsule&
Structure::GetWorldBoundingCapsule() const
{
    return m_worldCapsule;
}

const GM31::GE::Collision::BoundingCapsule&
Structure::GetLocalBoundingCapsule() const
{
    return m_localCapsule;
}

void Structure::SetLocalBoundingCapsule(
    const GM31::GE::Collision::BoundingCapsule& capsule)
{
    m_localCapsule = capsule;
}

void Structure::SetWorldBoundingCapsule(
    const GM31::GE::Collision::BoundingCapsule& capsule)
{
    m_worldCapsule = capsule;
}


bool Structure::CanAttack() const
{
    return !m_destroyed;
}

float Structure::GetHPRate() const
{
    if (m_maxHP <= 0)
    {
        return 0.0f;
    }
    return static_cast<float>(m_hp) / static_cast<float>(m_maxHP);
}

bool Structure::IsObstacleRemoved() const
{
    return m_obstacleRemoved;
}

void Structure::SetObstacleRemoved(const bool& obstacleRemoved)
{
    m_obstacleRemoved = obstacleRemoved;
}

float Structure::GetCurrentSelectedOutlineWidth() const
{
    float t = m_selectedTimer / m_selectedDuration;

    if (t > 1.0f)
    {
        t = 1.0f;
    }

    // EaseOut
    t = 1.0f - (1.0f - t) * (1.0f - t);

    float width =
        m_selectedOutlineWidth
        + (m_mouseHoverOutlineWidth - m_selectedOutlineWidth) * t;

    return width;
}

void Structure::OnDestroy()
{
    // オーバーライドして使う
}

void Structure::StartHitShake(const Vector3& attackDirection, const float& duration, const float& amplitude,  const float& frequency)
{
    // 揺れ始める前の角度を保存
    if (!m_isHitShaking)
    {
        m_hitShakeOriginalAngle = m_srt.rot.y;
    }

    // パラメータを設定
    m_hitShakeDuration = duration;
    m_hitShakeAmplitude = amplitude;
    m_hitShakeFrequency = frequency;

    // 0以下の値による不正な動作を防止
    if (m_hitShakeDuration <= 0.0f ||
        m_hitShakeAmplitude <= 0.0f ||
        m_hitShakeFrequency <= 0.0f)
    {
        m_srt.rot.y = m_hitShakeOriginalAngle;
        m_hitShakeTimer = 0.0f;
        m_isHitShaking = false;
        return;
    }

    m_hitShakeTimer = m_hitShakeDuration;
    m_isHitShaking = true;

    // 被弾するたびに左右を反転
    m_hitShakeDirection *= -1.0f;
}

void Structure::UpdateHitShake(const float& dtSec)
{
    // 揺れていない場合は何もしない
    if (!m_isHitShaking)
    {
        return;
    }

    // 揺れ時間を減らす
    m_hitShakeTimer -= dtSec;

    // 揺れが終了したら元の角度に戻す
    if (m_hitShakeTimer <= 0.0f)
    {
        m_hitShakeTimer = 0.0f;
        m_isHitShaking = false;

        m_srt.rot.y = m_hitShakeOriginalAngle;
        return;
    }

    // 0～1の経過割合
    float t = 1.0f - m_hitShakeTimer / m_hitShakeDuration;

    // 徐々に揺れを小さくする
    float envelope = 1.0f - t;

    // 左右の揺れ角度を計算
    float shakeAngle =
        sinf(t * 4.0f * 3.14159265f) *
        m_hitShakeAmplitude *
        envelope *
        m_hitShakeDirection;

    // 保存した元の角度を基準に揺らす
    m_srt.rot.y = m_hitShakeOriginalAngle + shakeAngle;
}