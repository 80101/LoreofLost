/** @file
 * @brief （概要）旧フィールド用のHP・状態表示。現行の対戦頭上UIとは別。
 */
#include "HUD.h"

#include "../../system/math/Transform.h"
#include "../../system/rendering/Renderer.h"

#include	"../../system/compatibility/DebugUI.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// 初期化
void HUD::Init()
{
    // HUDフレーム
    m_frame =
        std::make_unique<CSprite>(
            2048,
            768,
            "assets/texture/HUD.png"
        );

    m_frameBack =
        std::make_unique<CSprite>(
            2048,
            768,
            "assets/texture/HUDback.png"
        );

    // HPゲージ
    m_hpGauge =
        std::make_unique<CSprite>(
            1,
            1,
            "assets/texture/HPbar_HP.png"
        );

    // サモナースペル D
    m_spellD =
        std::make_unique<CSprite>(
            static_cast<int>(m_spellSize),
            static_cast<int>(m_spellSize),
            "assets/texture/summoner_boost.png"
        );

    // サモナースペル F
    m_spellF =
        std::make_unique<CSprite>(
            static_cast<int>(m_spellSize),
            static_cast<int>(m_spellSize),
            "assets/texture/summoner_flash.png"
        );

    // スペルクールダウン用
    m_spellDOverlay = std::make_unique<CSprite>(
        256.0f, 256.0f,
        "assets/texture/CooldownOverlay.png"
    );

    m_spellFOverlay = std::make_unique<CSprite>(
        256.0f, 256.0f,
        "assets/texture/CooldownOverlay.png"
    );


    //==================================================
    // 初期値
    //==================================================

    m_hp = 1000.0f;
    m_maxHP = 1000.0f;

    m_spellCooldown[0] = 0.0f;
    m_spellCooldown[1] = 0.0f;

    m_spellMaxCooldown[0] = 0.0f;
    m_spellMaxCooldown[1] = 0.0f;

    m_gameTime = 0.0f;

    m_hudScale = 0.7f;
}


// 更新
void HUD::Update(uint64_t delta)
{
    // ミリ秒 → 秒
    float dt = static_cast<float>(delta) / 1000000.0f;

    // ゲーム経過時間
    m_gameTime += dt;


    // サモナースペル クールダウン
    for (int i = 0; i < 2; i++)
    {
        if (m_spellCooldown[i] > 0.0f)
        {
            m_spellCooldown[i] -= dt;

            if (m_spellCooldown[i] < 0.0f)
            {
                m_spellCooldown[i] = 0.0f;
            }
        }
    }
}


// 描画
void HUD::Draw()
{
    // HUD全体の倍率
    float scale = m_hudScale;

    //==================================================
    // HUD下端を固定
    //==================================================

    // Scale = 1.0 のとき
    // m_screenY = 653 → HUD下端 = 720
    const float hudVisualBottomOffset = 67.0f;

    // 拡縮しても「見た目のHUD下端」がY=720になるようにする
    float scaledScreenY =
        720.0f - hudVisualBottomOffset * scale;

    if (m_frameBack)
    {
        SRT srt;

        srt.pos =
            Vector3(
                m_screenX,
                scaledScreenY,
                0.0f
            );

        srt.rot = Vector3(0, 0, 0);

        srt.scale =
            Vector3(
                m_width / 2048.0f * scale,
                m_height / 768.0f * scale,
                1.0f
            );

        Matrix4x4 world =
            srt.GetMatrix();

        m_frameBack->Draw(world);
    }


    //==================================================
    // ① HPゲージ
    //==================================================

    if (m_hpGauge)
    {
        float hpRate = GetHPRate();

        float width = m_hpGaugeWidth * hpRate * scale;
        float fullWidth = m_hpGaugeWidth * scale;

        if (width > 0.0f)
        {
            // HUD中心からの相対位置
            float x =
                m_screenX
                + m_hpGaugeOffsetX * scale
                - (fullWidth - width) * 0.5f;

            float y =
                scaledScreenY
                + m_hpGaugeOffsetY * scale;

            SRT srt;

            srt.pos = Vector3(x, y, 0.0f);
            srt.rot = Vector3(0, 0, 0);
            srt.scale = Vector3(
                width,
                m_hpGaugeHeight * scale,
                1.0f
            );

            Matrix4x4 world = srt.GetMatrix();

            m_hpGauge->Draw(world);
        }
    }


    //==================================================
    // ② D サモナースペル
    //==================================================

    if (m_spellD)
    {
        SRT srt;

        srt.pos =
            Vector3(
                m_screenX + m_spellDOffsetX * scale,
                scaledScreenY + m_spellDOffsetY * scale,
                0.0f
            );

        srt.rot = Vector3(0, 0, 0);

        srt.scale =
            Vector3(
                scale,
                scale,
                1.0f
            );

        Matrix4x4 world = srt.GetMatrix();

        m_spellD->Draw(world);
    }

    // Dクールダウン中
    if (IsSpellOnCooldown(0))
    {
        SRT srt{};

        srt.pos = Vector3(
            m_screenX + m_spellDOffsetX * scale,
            scaledScreenY + m_spellDOffsetY * scale,
            0
        );

        srt.rot = Vector3(0, 0, 0);

        srt.scale = Vector3(
            (m_spellSize / 256.0f) * scale,
            (m_spellSize / 256.0f) * scale,
            1.0f
        );

        Matrix4x4 world = srt.GetMatrix();

        m_spellDOverlay->Draw(world);
    }

    //==================================================
    // ③ F サモナースペル
    //==================================================

    if (m_spellF)
    {
        SRT srt;

        srt.pos =
            Vector3(
                m_screenX + m_spellFOffsetX * scale,
                scaledScreenY + m_spellDOffsetY * scale,
                0.0f
            );

        srt.rot = Vector3(0, 0, 0);

        srt.scale =
            Vector3(
                scale,
                scale,
                1.0f
            );

        Matrix4x4 world = srt.GetMatrix();

        m_spellF->Draw(world);
    }

    // Fクールダウン中
    if (IsSpellOnCooldown(1))
    {
        SRT srt{};

        srt.pos = Vector3(
            m_screenX + m_spellFOffsetX * scale,
            scaledScreenY + m_spellFOffsetY * scale,
            0
        );

        srt.rot = Vector3(0, 0, 0);

        srt.scale = Vector3(
            (m_spellSize / 256.0f) * scale,
            (m_spellSize / 256.0f) * scale,
            1.0f
        );


        Matrix4x4 world = srt.GetMatrix();

        m_spellFOverlay->Draw(world);
    }


    //==================================================
    // ④ HUDフレーム
    //==================================================

    if (m_frame)
    {
        SRT srt;

        srt.pos =
            Vector3(
                m_screenX,
                scaledScreenY,
                0.0f
            );

        srt.rot = Vector3(0, 0, 0);

        srt.scale =
            Vector3(
                m_width / 2048.0f * scale,
                m_height / 768.0f * scale,
                1.0f
            );

        Matrix4x4 world =
            srt.GetMatrix();

        m_frame->Draw(world);
    }


    //==================================================
    // ⑤ HP文字
    //==================================================

    wchar_t hpText[64];

    swprintf_s(
        hpText,
        L"%d / %d",
        static_cast<int>(m_hp),
        static_cast<int>(m_maxHP)
    );

    Renderer::GetDirectWrite().DrawString(
        hpText,
        Vector2(
            m_screenX + m_hpTextOffsetX * scale,
            scaledScreenY + m_hpTextOffsetY * scale
        ),
        m_hpTextSize* m_hudScale
    );


    //==================================================
    // ⑥ ゲーム経過時間
    //==================================================

    int totalSeconds =
        static_cast<int>(m_gameTime);

    int minutes =
        totalSeconds / 60;

    int seconds =
        totalSeconds % 60;

    wchar_t timeText[32];

    swprintf_s(
        timeText,
        L"%02d:%02d",
        minutes,
        seconds
    );

    // 時間は現在の位置をそのまま使用
    Renderer::GetDirectWrite().DrawString(
        timeText,
        Vector2(
            m_timeX,
            m_timeY
        ),
        m_timeTextSize
    );


    //==================================================
    // ⑦ D クールダウン
    //==================================================

    if (m_spellCooldown[0] > 0.0f)
    {
        int cooldown =
            static_cast<int>(
                std::ceil(m_spellCooldown[0])
                );

        wchar_t cooldownText[16];

        swprintf_s(
            cooldownText,
            L"%2d",
            cooldown
        );

        Renderer::GetDirectWrite().DrawString(
            cooldownText,
            Vector2(
                m_screenX
                + (m_spellDOffsetX + m_cooldownDOffsetX) * scale,

                scaledScreenY
                + (m_spellDOffsetY + m_cooldownDOffsetY) * scale
            ),
            m_cooldownDTextSize* scale
        );
    }


    //==================================================
    // ⑧ F クールダウン
    //==================================================

    if (m_spellCooldown[1] > 0.0f)
    {
        int cooldown =
            static_cast<int>(
                std::ceil(m_spellCooldown[1])
                );

        wchar_t cooldownText[16];

        swprintf_s(
            cooldownText,
            L"%2d",
            cooldown
        );

        Renderer::GetDirectWrite().DrawString(
            cooldownText,
            Vector2(
                m_screenX
                + (m_spellFOffsetX + m_cooldownFOffsetX) * scale,

                scaledScreenY
                + (m_spellFOffsetY + m_cooldownFOffsetY) * scale
            ),
            m_cooldownFTextSize * scale
        );
    }
}


void HUD::Dispose()
{
    m_frame.reset();
    m_frameBack.reset();
    m_hpGauge.reset();
    m_spellD.reset();
    m_spellF.reset();
}

void HUD::DebugDrawOption()
{
    if (ImGui::TreeNode("HUD"))
    {
        if (ImGui::BeginTabBar("HUDSettings"))
        {
            //==================================================
            // 全体
            //==================================================
            if (ImGui::BeginTabItem("HUD Overall"))
            {
                ImGui::DragFloat(
                    "HUD X",
                    &m_screenX,
                    1.0f
                );

                ImGui::DragFloat(
                    "HUD Y",
                    &m_screenY,
                    1.0f
                );

                ImGui::DragFloat(
                    "HUD Scale",
                    &m_hudScale,
                    0.01f,
                    0.1f,
                    2.0f
                );

                ImGui::EndTabItem();
            }


            //==================================================
            // HP
            //==================================================
            if (ImGui::BeginTabItem("HP Gauge"))
            {
                ImGui::Text("HP Gauge");

                ImGui::DragFloat(
                    "HP Offset X",
                    &m_hpGaugeOffsetX,
                    1.0f
                );

                ImGui::DragFloat(
                    "HP Offset Y",
                    &m_hpGaugeOffsetY,
                    1.0f
                );

                ImGui::DragFloat(
                    "HP Width",
                    &m_hpGaugeWidth,
                    1.0f,
                    1.0f,
                    1000.0f
                );

                ImGui::DragFloat(
                    "HP Height",
                    &m_hpGaugeHeight,
                    1.0f,
                    1.0f,
                    200.0f
                );

                ImGui::Separator();

                ImGui::Text("HP Text");

                ImGui::DragFloat(
                    "HP Text Offset X",
                    &m_hpTextOffsetX,
                    1.0f
                );

                ImGui::DragFloat(
                    "HP Text Offset Y",
                    &m_hpTextOffsetY,
                    1.0f
                );

                ImGui::DragFloat(
                    "HP Text Size",
                    &m_hpTextSize,
                    0.5f,
                    8.0f,
                    100.0f
                );

                ImGui::EndTabItem();
            }


            //==================================================
            // Spell D
            //==================================================
            if (ImGui::BeginTabItem("Spell D"))
            {
                ImGui::Text("Spell D");

                ImGui::DragFloat(
                    "D Offset X",
                    &m_spellDOffsetX,
                    1.0f
                );

                ImGui::DragFloat(
                    "D Offset Y",
                    &m_spellDOffsetY,
                    1.0f
                );

                ImGui::DragFloat(
                    "D Size",
                    &m_spellSize,
                    1.0f,
                    1.0f,
                    200.0f
                );

                ImGui::Separator();

                ImGui::Text("Cooldown Text");

                ImGui::DragFloat(
                    "D Cooldown Offset X",
                    &m_cooldownDOffsetX,
                    1.0f
                );

                ImGui::DragFloat(
                    "D Cooldown Offset Y",
                    &m_cooldownDOffsetY,
                    1.0f
                );

                ImGui::DragFloat(
                    "D Cooldown Text Size",
                    &m_cooldownDTextSize,
                    0.5f,
                    8.0f,
                    100.0f
                );

                ImGui::EndTabItem();
            }


            //==================================================
            // Spell F
            //==================================================
            if (ImGui::BeginTabItem("Spell F"))
            {
                ImGui::Text("Spell F");

                ImGui::DragFloat(
                    "F Offset X",
                    &m_spellFOffsetX,
                    1.0f
                );

                ImGui::DragFloat(
                    "F Offset Y",
                    &m_spellFOffsetY,
                    1.0f
                );

                ImGui::DragFloat(
                    "F Size",
                    &m_spellSize,
                    1.0f,
                    1.0f,
                    200.0f
                );

                ImGui::Separator();

                ImGui::Text("Cooldown Text");

                ImGui::DragFloat(
                    "F Cooldown Offset X",
                    &m_cooldownFOffsetX,
                    1.0f
                );

                ImGui::DragFloat(
                    "F Cooldown Offset Y",
                    &m_cooldownFOffsetY,
                    1.0f
                );

                ImGui::DragFloat(
                    "F Cooldown Text Size",
                    &m_cooldownFTextSize,
                    0.5f,
                    8.0f,
                    100.0f
                );

                ImGui::EndTabItem();
            }


            //==================================================
            // ゲーム時間
            //==================================================
            if (ImGui::BeginTabItem("Gmae Timer"))
            {
                ImGui::DragFloat(
                    "Time X",
                    &m_timeX,
                    1.0f
                );

                ImGui::DragFloat(
                    "Time Y",
                    &m_timeY,
                    1.0f
                );

                ImGui::DragFloat(
                    "Time Text Size",
                    &m_timeTextSize,
                    0.5f,
                    8.0f,
                    100.0f
                );

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::TreePop();
    }
}

void HUD::SetHP(float hp, float maxHP)
{
    m_hp = hp;
    m_maxHP = maxHP;

    // HPがマイナスにならないようにする
    if (m_hp < 0.0f)
    {
        m_hp = 0.0f;
    }

    // 最大HPが0以下にならないようにする
    if (m_maxHP <= 0.0f)
    {
        m_maxHP = 1.0f;
    }

    // HPが最大値を超えないようにする
    if (m_hp > m_maxHP)
    {
        m_hp = m_maxHP;
    }
}


float HUD::GetHPRate() const
{
    if (m_maxHP <= 0.0f)
    {
        return 0.0f;
    }

    return m_hp / m_maxHP;
}


void HUD::StartSpellCooldown(int slot, float cooldown)
{
    // 0 = D
    // 1 = F

    if (slot < 0 || slot >= 2)
    {
        return;
    }

    if (cooldown <= 0.0f)
    {
        m_spellCooldown[slot] = 0.0f;
        m_spellMaxCooldown[slot] = 0.0f;
        return;
    }

    m_spellCooldown[slot] = cooldown;
    m_spellMaxCooldown[slot] = cooldown;
}


float HUD::GetSpellCooldown(int slot) const
{
    if (slot < 0 || slot >= 2)
    {
        return 0.0f;
    }

    return m_spellCooldown[slot];
}

bool HUD::IsSpellOnCooldown(int slot) const
{
    if (slot < 0 || slot >= 2)
    {
        return false;
    }

    return m_spellCooldown[slot] > 0.0f;
}