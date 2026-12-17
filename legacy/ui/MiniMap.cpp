/** @file
 * @brief （概要）旧ミニマップの描画部品。現行フィールドのカメラ・目的地表示とは別に保持する。
 */
#include "MiniMap.h"
#include "../../system/math/Transform.h"

void MiniMap::Init()
{
    // 背景
    constexpr int MINIMAP_SIZE = 300;
    m_background =
        std::make_unique<CSprite>(
            MINIMAP_SIZE,
            MINIMAP_SIZE,
            "assets/texture/MiniMap.png"
        );

    // ミニマップ枠
    constexpr int MINIMAP_FRAME_SIZE = 300;

    m_frame =
        std::make_unique<CSprite>(
            MINIMAP_FRAME_SIZE,
            MINIMAP_FRAME_SIZE,
            "assets/texture/MiniMap_Frame.png"
        );

    // プレイヤーアイコン
    constexpr int PLAYER_ICON_SIZE = 20;
    m_playerIcon =
        std::make_unique<CSprite>(
            PLAYER_ICON_SIZE,
            PLAYER_ICON_SIZE,
            "assets/texture/MiniMap_Player.png"
        );

    // 敵アイコン
    constexpr int ENEMY_ICON_SIZE = 10;
    m_enemyIcon =
        std::make_unique<CSprite>(
            ENEMY_ICON_SIZE,
            ENEMY_ICON_SIZE,
            "assets/texture/MiniMap_Enemy.png"
        );

    // ボスアイコン
    constexpr int BOSS_ICON_SIZE = 18;
    m_bossIcon = std::make_unique<CSprite>(
        BOSS_ICON_SIZE,
        BOSS_ICON_SIZE,
        "assets/texture/MiniMap_Boss.png");

    // タワーアイコン
    constexpr int TOWER_ICON_SIZE = 18;
    m_towerIcon =
        std::make_unique<CSprite>(
            TOWER_ICON_SIZE,
            TOWER_ICON_SIZE,
            "assets/texture/MiniMap_Tower.png"
        );

    // ネクサスアイコン
    constexpr int NEXUS_ICON_SIZE = 22;
    m_nexusIcon =
        std::make_unique<CSprite>(
            NEXUS_ICON_SIZE,
            NEXUS_ICON_SIZE,
            "assets/texture/MiniMap_Nexus.png"
        );

    // カメラ範囲
    m_cameraIcon = std::make_unique<CSprite>(
        120,
        73,
        "assets/texture/MiniMap_Camera.png");

    // 経路線
    m_pathLine = std::make_unique<CSprite>(
        1,
        1,
        "assets/texture/White.png");
    // ------------------------------
    // 画面上の位置
    // ------------------------------
    m_screenX = 1280.0f - MINIMAP_SIZE * 0.5f;
    m_screenY = 720.0f  - MINIMAP_SIZE * 0.5f;

    m_width = MINIMAP_SIZE;
    m_height = MINIMAP_SIZE;

    // ------------------------------
    // 原点
    // ------------------------------

    // ミニマップ中央をワールド原点とする
    //m_originPixelX = MINIMAP_SIZE * 0.5f;
    //m_originPixelY = MINIMAP_SIZE * 0.5f;

    m_pixelPerWorldX = 0.17f;
    m_pixelPerWorldZ = 0.17f;
}

void MiniMap::Draw()
{
    // ------------------------------
    // 背景
    // ------------------------------
    if (m_background)
    {
        SRT srt;
        srt.pos = Vector3(m_screenX, m_screenY, 0.0f);
        srt.rot = Vector3(0, 0, 0);
        srt.scale = Vector3(1, 1, 1);
        Matrix4x4 world = srt.GetMatrix();
        m_background->Draw(world);
    }

    // ------------------------------
    // ミニマップ枠
    // ------------------------------
    if (m_frame)
    {
        SRT srt;
        srt.pos = Vector3(m_screenX, m_screenY, 0.0f);
        srt.rot = Vector3(0, 0, 0);
        srt.scale = Vector3(1, 1, 1);

        Matrix4x4 world = srt.GetMatrix();

        m_frame->Draw(world);
    }

    // 経路描画
    DrawPath();


    // ------------------------------
    // プレイヤー
    // ------------------------------
    Vector2 playerMiniPos = WorldToMiniMap(m_playerPos);

    if (m_playerIcon)
    {
        SRT srt;
        srt.pos =Vector3(playerMiniPos.x, playerMiniPos.y, 0.0f);
        srt.rot = Vector3(0, 0, 0);
        srt.scale = Vector3(1, 1, 1);
        m_playerIcon->Draw(srt.GetMatrix());
    }

    // ------------------------------
    // 敵
    // ------------------------------
    if (m_enemyIcon)
    {
        for (const Vector3& enemyPos : m_enemyPositions)
        {
            Vector2 enemyMiniPos = WorldToMiniMap(enemyPos);
            SRT srt;
            srt.pos = Vector3(enemyMiniPos.x, enemyMiniPos.y, 0.0);
            srt.rot = Vector3(0, 0, 0);
            srt.scale = Vector3(1, 1, 1);
            m_enemyIcon->Draw(srt.GetMatrix());
        }
    }
    // ボス
    if (m_bossIcon)
    {
        for (const Vector3& bossPos : m_bossPositions)
        {
            Vector2 bossMiniPos = WorldToMiniMap(bossPos);
            SRT srt;
            srt.pos = Vector3(bossMiniPos.x, bossMiniPos.y, 0.0f);
            srt.rot = Vector3(0, 0, 0);
            srt.scale = Vector3(1, 1, 1);
            m_bossIcon->Draw(srt.GetMatrix());
        }
    }

    // ------------------------------
    // タワー
    // ------------------------------
    if (m_towerIcon)
    {
        for (const Vector3& towerPos : m_towerPositions)
        {
            Vector2 towerMiniPos = WorldToMiniMap(towerPos);
            SRT srt;
            srt.pos = Vector3(towerMiniPos.x, towerMiniPos.y, 0.0f);
            srt.rot = Vector3(0, 0, 0);
            srt.scale = Vector3(1, 1, 1);
            m_towerIcon->Draw(srt.GetMatrix());
        }
    }

    // ------------------------------
    // ネクサス
    // ------------------------------
    if (m_nexusIcon)
    {
        Vector2 nexusMiniPos = WorldToMiniMap(m_nexusPos);

        SRT srt;
        srt.pos = Vector3(nexusMiniPos.x, nexusMiniPos.y, 0.0f);
        srt.rot = Vector3(0, 0, 0);
        srt.scale = Vector3(1, 1, 1);
        m_nexusIcon->Draw(srt.GetMatrix());
    }

    //========================================
    // ミニマップ範囲でクリッピング
    //========================================

    long left = static_cast<long>(m_screenX - m_width * 0.5f);
    long top = static_cast<long>( m_screenY - m_height * 0.5f);
    long right = static_cast<long>(m_screenX + m_width * 0.5f);
    long bottom = static_cast<long>(m_screenY + m_height * 0.5f);

    Renderer::SetScissorRect(left, top, right, bottom);

    // ------------------------------
    // カメラ
    // ------------------------------
    Vector2 cameraMiniPos = WorldToMiniMap(m_cameraPosition);

    if (m_cameraIcon)
    {
        SRT srt;
        srt.pos = Vector3(cameraMiniPos.x, cameraMiniPos.y, 0.0f);
        srt.rot = Vector3(0, 0, 0);
        srt.scale = Vector3(1, 1, 1);
        m_cameraIcon->Draw(srt.GetMatrix());
    }

    //========================================
    // Scissor解除
    //========================================
    Renderer::DisableScissorRect();

}

void MiniMap::update(uint64_t delta)
{
}

void MiniMap::Dispose()
{
    m_background.reset();
    m_frame.reset();

    m_playerIcon.reset();
    m_enemyIcon.reset();
    m_bossIcon.reset();
    m_towerIcon.reset();
    m_nexusIcon.reset();
    m_cameraIcon.reset();

    m_pathLine.reset();

    m_enemyPositions.clear();
    m_bossPositions.clear();
    m_towerPositions.clear();

    m_path.clear();
}

void MiniMap::SetPlayerPosition(const Vector3& pos)
{
    m_playerPos = pos;
}

void MiniMap::SetEnemyPositions(const std::vector<Vector3>& positions)
{
    m_enemyPositions = positions;
}

void MiniMap::SetBossPositions(const std::vector<Vector3>& positions)
{
    m_bossPositions = positions;
}

void MiniMap::SetTowerPositions(const std::vector<Vector3>& positions)
{
    m_towerPositions = positions;
}

void MiniMap::SetNexusPosition(const Vector3& pos)
{
    m_nexusPos = pos;
}

void MiniMap::SetCameraPosition(const Vector3& pos)
{
    m_cameraPosition = pos;
}

Vector2 MiniMap::WorldToMiniMap(
    const Vector3& worldPos) const
{
    float x =
        m_screenX - m_width * 0.5f
        + m_originPixelX
        + worldPos.x * m_pixelPerWorldX;

    float y =
        m_screenY - m_height * 0.5f
        + m_originPixelY
        - worldPos.z * m_pixelPerWorldZ;

    return Vector2(x, y);
}

Vector3 MiniMap::MiniMapToWorld(
    const Vector2& miniMapPos) const
{
    float originScreenX = m_screenX - m_width * 0.5f + m_originPixelX;

    float originScreenY = m_screenY - m_height * 0.5f + m_originPixelY;

    float worldX = (miniMapPos.x - originScreenX) / m_pixelPerWorldX;

    float worldZ = (originScreenY - miniMapPos.y) / m_pixelPerWorldZ;

    return Vector3(worldX, 0.0f, worldZ);
}

bool MiniMap::IsInside(
    float mouseX,
    float mouseY) const
{
    float left =
        m_screenX - m_width * 0.5f;

    float right =
        m_screenX + m_width * 0.5f;

    float top =
        m_screenY - m_height * 0.5f;

    float bottom =
        m_screenY + m_height * 0.5f;

    return
        mouseX >= left &&
        mouseX <= right &&
        mouseY >= top &&
        mouseY <= bottom;
}

void MiniMap::SetPath(const std::vector<Vector3>& path)
{
    m_path = path;
}

void MiniMap::DrawPath()
{
    if (m_path.size() < 2)
        return;

    // --------------------------------------------------
    // プレイヤーが現在どの線分上にいるか探す
    // --------------------------------------------------

    size_t currentSegment = 0;

    float nearestDistanceSq = FLT_MAX;

    for (size_t i = 0; i + 1 < m_path.size(); ++i)
    {
        const Vector3& A = m_path[i];
        const Vector3& B = m_path[i + 1];

        // XZ平面上の線分
        float abX = B.x - A.x;
        float abZ = B.z - A.z;

        float apX = m_playerPos.x - A.x;
        float apZ = m_playerPos.z - A.z;

        float abLengthSq =
            abX * abX +
            abZ * abZ;

        if (abLengthSq <= 0.0001f)
        {
            continue;
        }

        // A→B上のどこにプレイヤーが一番近いか
        float t = (apX * abX + apZ * abZ)
                  / abLengthSq;

        // 線分の外には出さない
        t = std::clamp(t, 0.0f, 1.0f);

        // 線分上の最近接点
        float closestX = A.x + abX * t;

        float closestZ = A.z + abZ * t;

        float dx = m_playerPos.x - closestX;

        float dz = m_playerPos.z - closestZ;

        float distanceSq =
            dx * dx +
            dz * dz;

        if (distanceSq < nearestDistanceSq)
        {
            nearestDistanceSq = distanceSq;
            currentSegment = i;
        }
    }

    // --------------------------------------------------
    // 現在の線分から先だけ描画
    // --------------------------------------------------

    for (size_t i = currentSegment; i + 1 < m_path.size(); ++i)
    {
        Vector2 p1;
        Vector2 p2;

        if (i == currentSegment)
        {
            // 現在の線分だけ
            // プレイヤー → 次の経路点
            p1 = WorldToMiniMap(m_playerPos);
            p2 = WorldToMiniMap(m_path[i + 1]);
        }
        else
        {
            // それ以降は普通に描画
            p1 = WorldToMiniMap(m_path[i]);
            p2 = WorldToMiniMap(m_path[i + 1]);
        }

        float dx = p2.x - p1.x;
        float dy = p2.y - p1.y;

        float length = std::sqrt(dx * dx + dy * dy);

        if (length <= 0.001f)
        {
            continue;
        }

        float centerX = (p1.x + p2.x) * 0.5f;

        float centerY = (p1.y + p2.y) * 0.5f;

        float angle = std::atan2(dy, dx);

        m_pathLine->Draw(
            Vector3(length, 1.0f, 0.5f),
            Vector3(0, 0, angle),
            Vector3(centerX, centerY, 0));
    
    }
}