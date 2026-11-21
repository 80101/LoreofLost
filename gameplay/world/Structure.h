/** @file
 * @brief （概要）攻撃対象となる建造物のHP・当たり判定・表示の基底。
 */
#pragma once

#include <cstdint>
#include "../objects/GameObject.h"
#include "../../system/collision/Collision.h"
#include "../objects/DamageTarget.h"
#include "../../ui/world/HPBar.h"

class Structure : public gameobject, public DamageTarget
{

public:

    Structure(IScene* scene) : gameobject(scene), m_hpBar(scene) {}

    virtual ~Structure() = default;

    // gameobject
    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void init() override;
    void dispose() override;

    // ダメージ処理
    void Damage(int damage) override;

    // HP取得
    int GetHP() const
    {
        return m_hp;
    }
    int GetMaxHP() const
    {
        return m_maxHP;
    }

    // HPバー取得
    HPBar* GetHPBar()
    {
        return &m_hpBar;
    }

    // 破壊状態
    bool IsDead() const override
    {
        return isDestroyed();
    }

    // 座標
    Vector3 getPos() const override
    {
        return m_srt.pos;
    }

    SRT getSRT() const override;

    // 当たり判定
    const GM31::GE::Collision::BoundingSphere& GetWorldBoundingSphere() const override;
    const GM31::GE::Collision::BoundingSphere& GetLocalBoundingSphere() const;
    // ローカルBS設定
    void SetLocalBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs);
    // ワールドBS更新
    void SetWorldBoundingSphere(const GM31::GE::Collision::BoundingSphere& bs);

    // ワールドCapsule取得
    const GM31::GE::Collision::BoundingCapsule& GetWorldBoundingCapsule() const;
    // ローカルCapsule取得
    const GM31::GE::Collision::BoundingCapsule& GetLocalBoundingCapsule() const;
    // ローカルCapsule設定
    void SetLocalBoundingCapsule(const GM31::GE::Collision::BoundingCapsule& capsule);
    // ワールドCapsule更新
    void SetWorldBoundingCapsule(const GM31::GE::Collision::BoundingCapsule& capsule);


    // 攻撃可能か
    bool CanAttack() const;
 
    // HPバー用
    float GetHPRate() const;

    // 壊れた時に一度だけ処理を走らせる
    bool IsObstacleRemoved() const;
    void SetObstacleRemoved(const bool& obstacleRemoved);

    // モデルの名前取得
    virtual const char* GetModelName() const = 0;

    // マウスカーソルの重なりを設定
    void SetMouseHover(bool value)
    {
        m_mouseHover = value;
    }
    // マウスカーソルが重なってるか
    bool IsMouseHover() const
    {
        return m_mouseHover;
    }
    // マウスカーソルが重なった時のアウトラインの幅取得
    float GetMouseHoverOutlineWidth() const
    {
        return m_mouseHoverOutlineWidth;
    }
    // クリックされたら開始
    void StartSelected()
    {
        m_selected = true;
        m_selectedTimer = 0.0f;
    }
    // クリックされてるか
    bool IsSelected() const
    {
        return m_selected;
    }
    // クリックされた時のアウトラインの幅取得
    float GetSelectedOutlineWidth() const
    {
        return m_selectedOutlineWidth;
    }
    // 現在のアウトラインの太さを取得 徐々に細くする
    float GetCurrentSelectedOutlineWidth() const;

    // 攻撃方向を基準に揺れを開始
    void StartHitShake(
        const Vector3& attackDirection,
        const float& duration,  // 時間
        const float& amplitude, // 最大角度
        const float& frequency);// 回数

    // 毎フレーム揺れを更新
    void UpdateHitShake(const float& dtSec);

protected:

    // HP
    int m_hp = 0;
    int m_maxHP = 0;

    // Collision
    GM31::GE::Collision::BoundingSphere m_localBS; // ローカルのBS
    GM31::GE::Collision::BoundingSphere m_worldBS; // ワールドのBS

    // BoundingCapsule
    GM31::GE::Collision::BoundingCapsule m_localCapsule;
    GM31::GE::Collision::BoundingCapsule m_worldCapsule;

    bool m_obstacleRemoved = false; // 壊れた時に一度だけ処理を走らせる

protected:

    // 破壊時処理
    virtual void OnDestroy();

    // HPバー
    HPBar m_hpBar;

    // マウスホバー
    bool m_mouseHover = false;
    float m_mouseHoverOutlineWidth = 1.0f; // ラインの太さ

    // クリック選択
    bool m_selected = false;
    float m_selectedTimer = 0.0f; // 経過時間
    float m_selectedDuration = 0.5f; // 時間
    float m_selectedOutlineWidth = 4.5f; // クリック直後の太さ

    // 被弾時の左右揺れ
    float m_hitShakeTimer = 0.0f;
    float m_hitShakeDuration = 0.18f;  // 揺れ時間
    float m_hitShakeAmplitude = 0.10f; // 最大角度
    float m_hitShakeFrequency = 2.0f;  // 揺れる回数
    float m_hitShakeDirection = 1.0f; 

    // 揺れ開始前の角度
    float m_hitShakeOriginalAngle = 0.0f;

    // 揺れ中かどうか
    bool m_isHitShaking = false;

};