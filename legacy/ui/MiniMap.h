/** @file
 * @brief （概要）旧ミニマップの描画部品。現行フィールドのカメラ・目的地表示とは別に保持する。
 */
#pragma once

#include "../../system/rendering/CSprite.h"
#include "../../system/core/CommonTypes.h"

class MiniMap 
{
public:

    void Init();
    void Draw();
    void update(uint64_t delta);
    void Dispose();

    // プレイヤー位置を設定
    void SetPlayerPosition(const Vector3& pos);

    // 敵の位置を設定
    void SetEnemyPositions(const std::vector<Vector3>& positions);

    // ボスの位置を設定
    void SetBossPositions(const std::vector<Vector3>& positions);

    // タワーの位置を設定
    void SetTowerPositions(const std::vector<Vector3>& positions);

    // ネクサスの位置を設定
    void SetNexusPosition(const Vector3& pos);

    // カメラの位置を設定
    void SetCameraPosition(const Vector3& pos);

    // ワールド座標からミニマップ画面座標
    Vector2 WorldToMiniMap(
        const Vector3& worldPos) const;

    // ミニマップ画面座標からワールド座標
    Vector3 MiniMapToWorld(
        const Vector2& miniMapPos) const;

    // マウス座標がミニマップ内か
    bool IsInside(
        float mouseX,
        float mouseY) const;

    // 経路設定
    void SetPath(const std::vector<Vector3>& path);
    // 経路描画
    void DrawPath();

private:

    // ミニマップ背景
    std::unique_ptr<CSprite> m_background;

    // ミニマップの枠
    std::unique_ptr<CSprite> m_frame;

    // プレイヤーアイコン
    std::unique_ptr<CSprite> m_playerIcon;

    // 敵アイコン
    std::unique_ptr<CSprite> m_enemyIcon;
    // ボスアイコン
    std::unique_ptr<CSprite> m_bossIcon;

    // タワーアイコン
    std::unique_ptr<CSprite> m_towerIcon;
    // ネクサスアイコン
    std::unique_ptr<CSprite> m_nexusIcon;

    // カメラ範囲
    std::unique_ptr<CSprite> m_cameraIcon;

    // パス
    std::vector<Vector3> m_path;
    // パス用テクスチャ
    std::unique_ptr<CSprite> m_pathLine;

    // --------------------------------
    // アイコン座標
    // --------------------------------

    Vector3 m_playerPos;

    std::vector<Vector3> m_enemyPositions;
    std::vector<Vector3> m_bossPositions;

    std::vector<Vector3> m_towerPositions;
    Vector3 m_nexusPos;

    Vector3 m_cameraPosition;

    // --------------------------------
    // 画面上のミニマップ
    // --------------------------------
    // 中心座標
    float m_screenX = 0.0f;
    float m_screenY = 0.0f;

    // 表示サイズ
    float m_width = 300.0f;
    float m_height = 300.0f;

    // --------------------------------
    // ワールド座標からミニマップ座標
    // --------------------------------

    // ワールド原点(0,0,0)に対応する
    // ミニマップ上の座標
    float m_originPixelX = 125.0f;
    float m_originPixelY = 138.0f;

    // 1ワールド単位が何ピクセルになるか
    float m_pixelPerWorldX = 0.1f;
    float m_pixelPerWorldZ = 0.1f;
};

