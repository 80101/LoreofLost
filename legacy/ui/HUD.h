/** @file
 * @brief （概要）旧フィールド用のHP・状態表示。現行の対戦頭上UIとは別。
 */
#pragma once

#include "../../system/rendering/CSprite.h"
#include "../../system/core/CommonTypes.h"

#include <cstdint>
#include <memory>

class HUD
{
public:

    HUD() = default;
    ~HUD() = default;

    void Init();
    void Update(uint64_t delta);
    void Draw();
    void Dispose();

    // ImGui用
    void DebugDrawOption();

    // HP
    void SetHP(float hp, float maxHP);

    float GetHP() const
    {
        return m_hp;
    }

    float GetMaxHP() const
    {
        return m_maxHP;
    }

    float GetHPRate() const;


    // サモナースペル
    // slot
    // 0 = D
    // 1 = F
    void StartSpellCooldown(int slot, float cooldown);

    float GetSpellCooldown(int slot) const;

    bool IsSpellOnCooldown(int slot) const;


    // ゲーム経過時間
    float GetGameTime() const
    {
        return m_gameTime;
    }

private:

    // HUD全体のフレーム
    std::unique_ptr<CSprite> m_frame;
    std::unique_ptr<CSprite> m_frameBack;

    // HPゲージ
    std::unique_ptr<CSprite> m_hpGauge;

    // サモナースペル
    // D
    std::unique_ptr<CSprite> m_spellD;
    // F
    std::unique_ptr<CSprite> m_spellF;

    // スペル使用不可
    std::unique_ptr<CSprite> m_spellDOverlay;
    std::unique_ptr<CSprite> m_spellFOverlay;

    // HP
    float m_hp = 1000.0f;
    float m_maxHP = 1000.0f;

    // サモナースペルクールダウン
    // 0 = D
    // 1 = F
    float m_spellCooldown[2] = {
        0.0f,
        0.0f
    };

    float m_spellMaxCooldown[2] = {
        0.0f,
        0.0f
    };

    // ゲーム経過時間
    float m_gameTime = 0.0f;

    //==================================================
     // HUD全体
     //==================================================

     // HUDの中心位置
     // Scale = 1.0f のとき現在と同じ位置
    float m_screenX = 540.0f;
    float m_screenY = 653.0f;

    // HUDの元サイズ
    float m_width = 725.0f;
    float m_height = 250.5f;

    // HUD全体の倍率
    // 1.0 = 現在と同じ
    float m_hudScale = 0.7f;


    //==================================================
    // HPゲージ
    //==================================================

    // HUD中心からの相対位置
    // 元の座標：
    // X = 525
    // Y = 635
    float m_hpGaugeOffsetX = -15.0f;
    float m_hpGaugeOffsetY = 5.0f;

    float m_hpGaugeWidth = 400.0f;
    float m_hpGaugeHeight = 30.0f;


    //==================================================
    // サモナースペル
    //==================================================

    // D
    // 元の座標：
    // X = 795
    // Y = 622
    float m_spellDOffsetX = 255.0f;
    float m_spellDOffsetY = -8.0f;

    // F
    // 元の座標：
    // X = 855
    // Y = 622
    float m_spellFOffsetX = 315.0f;
    float m_spellFOffsetY = -8.0f;

    float m_spellSize = 48.0f;


    //==================================================
    // HP文字
    //==================================================

    // HUD中心からの相対位置
    // 元の座標：
    // X = 470
    // Y = 610
    float m_hpTextOffsetX = -70.0f;
    float m_hpTextOffsetY = -12.0f;

    float m_hpTextSize = 24.0f;


    //==================================================
    // ゲーム経過時間
    //==================================================

    // ここは現在の位置を維持する
    // HUDの移動・拡縮には影響させない
    float m_timeX = 1140.0f;
    float m_timeY = 85.0f;

    float m_timeTextSize = 32.0f;

    //==================================================
    // クールダウン文字
    //==================================================

    // D
    float m_cooldownDOffsetX = -11.0f;
    float m_cooldownDOffsetY = -15.0f;
    float m_cooldownDTextSize = 26.0f;

    // F
    float m_cooldownFOffsetX = -12.0f;
    float m_cooldownFOffsetY = -15.0f;
    float m_cooldownFTextSize = 26.0f;
};

