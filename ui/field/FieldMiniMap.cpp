/** @file
 * @brief （概要）ミニマップの座標・画像・操作と描画。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "../../scene/FieldScene.h"
#include "../../gameplay/session/GameSession.h"
#include "../../system/input/InputManager.h"
#include "../../system/math/Utility.h"
#include "../../Application.h"
#include "../../system/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>

/** @brief （概要）ミニマップ全体の画面内の矩形を求める。 */
void FieldScene::GetMiniMapRect(Vector2& minimum, Vector2& maximum) const
{
    const float width = (std::max)(1.0f, static_cast<float>(Application::GetWidth()));
    const float height = (std::max)(1.0f, static_cast<float>(Application::GetHeight()));
    const float size = (std::min)(m_miniMapSize, (std::min)(width, height));
    const float x = (std::clamp)(width - size - m_miniMapRight, 0.0f, width - size);
    const float y = (std::clamp)(height - size - m_miniMapBottom, 0.0f, height - size);
    minimum = Vector2(x, y);
    maximum = minimum + Vector2(size, size);
}

/** @brief （概要）マップ倍率を反映したワールド位置を地図内の座標へ変換する。 */
Vector2 FieldScene::WorldToMiniMap(const Vector3& world) const
{
    Vector2 minimum, maximum;
    GetMiniMapContentRect(minimum, maximum);
    /** @details （詳細）マップ変換を逆に適用し、拡大しても背景の同じ地形へアイコンを重ねる。 */
    const Vector3 local = Vector3::Transform(world, m_mapWorld.Invert());
    const float width = (std::max)(0.001f, m_miniMapLocalMax.x - m_miniMapLocalMin.x);
    const float depth = (std::max)(0.001f, m_miniMapLocalMax.y - m_miniMapLocalMin.y);
    return Vector2(minimum.x + (local.x - m_miniMapLocalMin.x) / width * (maximum.x - minimum.x),
        minimum.y + (m_miniMapLocalMax.y - local.z) / depth * (maximum.y - minimum.y));
}

/** @brief （概要）金枠の内側にある地図画像の操作領域を求める。 */
void FieldScene::GetMiniMapContentRect(Vector2& minimum, Vector2& maximum) const
{
    GetMiniMapRect(minimum, maximum);
    /** @details （詳細）金枠の幅を除いた同じ矩形を、背景・アイコン・クリックの座標変換で共用する。 */
    const float inset = (maximum.x - minimum.x) * 0.047f;
    minimum += Vector2(inset, inset);
    maximum -= Vector2(inset, inset);
}

/** @brief （概要）地図内の座標を実際のマップ位置へ変換する。 */
Vector3 FieldScene::MiniMapToWorld(const Vector2& uv) const
{
    const Vector3 local(m_miniMapLocalMin.x + uv.x * (m_miniMapLocalMax.x - m_miniMapLocalMin.x), 0,
        m_miniMapLocalMax.y - uv.y * (m_miniMapLocalMax.y - m_miniMapLocalMin.y));
    return Vector3::Transform(local, m_mapWorld);
}

/** @brief （概要）地図内で始まったクリックとドラッグだけを処理する。 */
bool FieldScene::UpdateMiniMapInput(bool blocked)
{
    if (!m_showMiniMap || !m_mapReady || blocked || GetForegroundWindow() != Application::GetWindow())
    {
        m_miniMapDragging = false;
        return false;
    }
    auto& input = CInputManager::GetInstance();
    Vector2 minimum, maximum;
    GetMiniMapContentRect(minimum, maximum);
    const float x = static_cast<float>(input.GetMouseX()), y = static_cast<float>(input.GetMouseY());
    const bool inside = x >= minimum.x && x <= maximum.x && y >= minimum.y && y <= maximum.y;
    Vector2 outerMin, outerMax;
    GetMiniMapRect(outerMin, outerMax);
    const bool overFrame = x >= outerMin.x && x <= outerMax.x && y >= outerMin.y && y <= outerMax.y;
    const bool frameClick = overFrame && (input.IsMouseTriggered(CInputManager::MOUSE_LEFT) ||
        input.IsMouseTriggered(CInputManager::MOUSE_RIGHT));
    /** @details （詳細）金枠の上のクリックは移動先を指定せず消費し、背後の敵や地面へ伝えない。 */
    if (frameClick) m_attackMoveArmed = false;
    const bool wasDragging = m_miniMapDragging;
    /** @details （詳細）ミニマップ内で押し始めたクリックだけを受け取り、外から押したまま入っても開始しない。 */
    const bool leftClick = inside && input.IsMouseTriggered(CInputManager::MOUSE_LEFT);
    const bool rightClick = inside && input.IsMouseTriggered(CInputManager::MOUSE_RIGHT);
    if (leftClick)
    {
        m_miniMapDragging = true;
        m_attackMoveArmed = false;
    }
    if (!input.IsMousePressed(CInputManager::MOUSE_LEFT)) m_miniMapDragging = false;
    /** @details （詳細）描画と逆の座標変換を使い、ドラッグ中は地図の外へ出ても端で止める。 */
    const float u = (std::clamp)((x - minimum.x) / (maximum.x - minimum.x), 0.0f, 1.0f);
    const float v = (std::clamp)((y - minimum.y) / (maximum.y - minimum.y), 0.0f, 1.0f);
    Vector3 world = MiniMapToWorld(Vector2(u, v));
    if (m_miniMapDragging)
    {
        world.x = (std::clamp)(world.x, m_cameraMin.x, m_cameraMax.x);
        world.z = (std::clamp)(world.z, m_cameraMin.z, m_cameraMax.z);
        /** @details （詳細）ドラッグでは目標だけ更新する。カメラの実位置と行列はUpdateFieldCameraで一度だけ確定する。 */
        world.y = m_cameraBaseHeight;
        m_cameraTarget = world;
        m_cameraFollowingTarget = true;
    }
    if (rightClick)
    {
        m_attackMoveArmed = false;
        /** @details （詳細）アイコン上でも敵を指定せず、その地点への通常の経路探索移動にする。 */
        float ground = 0.0f;
        if (m_floorCollision.GetGroundHeight(world.x, world.z, ground))
        {
            world.y = ground;
            if (m_attacks[0].phase == AttackPhase::Prepare) m_attacks[0] = {};
            m_orderedTarget = -1;
            m_attackMoveActive = false;
            SetMovePath(world);
            m_clickIndicator.Show(world + Vector3(0, 0.5f, 0), false);
        }
    }
    /** @details （詳細）重ねただけなら画面端移動を妨げない。クリック・ドラッグ・終了フレームは背後へ伝えない。 */
    return frameClick || m_miniMapDragging || wasDragging;
}

/** @brief （概要）背景・各アイコン・最前面のカメラ枠を描く。 */
void FieldScene::DrawMiniMap()
{
    if (!m_showMiniMap || !m_mapReady) return;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (!viewport) return;
    Vector2 minimum, maximum;
    GetMiniMapContentRect(minimum, maximum);
    const ImVec2 a(viewport->Pos.x + minimum.x, viewport->Pos.y + minimum.y);
    const ImVec2 b(viewport->Pos.x + maximum.x, viewport->Pos.y + maximum.y);
    Vector2 outerMin, outerMax;
    GetMiniMapRect(outerMin, outerMax);
    const ImVec2 frameMin(viewport->Pos.x + outerMin.x, viewport->Pos.y + outerMin.y);
    const ImVec2 frameMax(viewport->Pos.x + outerMax.x, viewport->Pos.y + outerMax.y);
    ImDrawList* draw = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
    const auto image = [&](int index, const ImVec2& low, const ImVec2& high, ImU32 tint = IM_COL32_WHITE)
    {
        const Vector4& uv = m_miniMapSpriteUV[index];
        if (auto* texture = m_miniMapTextures[index].GetShaderResourceView())
            draw->AddImage(reinterpret_cast<ImTextureID>(texture), low, high,
                ImVec2(uv.x, uv.y), ImVec2(uv.z, uv.w), tint);
    };
    /** @details （詳細）地形は位置合わせ済みの背景を維持し、少し落ち着いた色調でアイコンの明暗差を確保する。 */
    draw->AddRectFilled(ImVec2(frameMin.x + 3, frameMin.y + 4), ImVec2(frameMax.x + 3, frameMax.y + 4), IM_COL32(0, 0, 0, 150), 5.0f);
    draw->AddRectFilled(frameMin, frameMax, IM_COL32(9, 17, 16, 255), 4.0f);
    image(0, a, b, IM_COL32(235, 240, 234, 255));
    draw->PushClipRect(a, b, true);
    /** @details （詳細）カメラの画面四隅から地面への投影を求め、ズームに合った表示範囲を描く。 */
    ImVec2 footprint[4];
    bool valid = true;
    const float width = static_cast<float>(Application::GetWidth());
    const float height = static_cast<float>(Application::GetHeight());
    const Vector2 corners[] = {Vector2(0, 0), Vector2(width, 0), Vector2(width, height), Vector2(0, height)};
    for (int i = 0; i < 4; ++i)
    {
        const auto unproject = [&](float depth)
        {
            return utility::UnprojectSimpleMath(Vector3(corners[i].x, corners[i].y, depth),
                0, 0, Application::GetWidth(), Application::GetHeight(), 0.0f, 1.0f,
                m_camera.GetProjMatrix(), m_camera.GetViewMatrix(), Matrix4x4::Identity);
        };
        const Vector3 origin = unproject(0.0f), direction = unproject(1.0f) - origin;
        if (std::abs(direction.y) < 0.00001f) { valid = false; break; }
        /** @details （詳細）実カメラの行列から、注視点と共通のフィールド固定基準面へ投影する。 */
        const float t = (m_cameraBaseHeight - origin.y) / direction.y;
        if (t < 0.0f) { valid = false; break; }
        const Vector2 p = WorldToMiniMap(origin + direction * t);
        footprint[i] = ImVec2(viewport->Pos.x + p.x, viewport->Pos.y + p.y);
    }
    const auto drawCameraFrame = [&]()
    {
        if (!valid) return;
        /** @brief （概要）固定基準面へ投影した範囲を、従来の長方形の画像枠で表示する。
         * @details （詳細）台形へ変形せず、投影範囲を囲む長方形を画像の縦横比に合わせる。
         * 横幅・縦幅の手動倍率と保存値を維持し、以前と同じ方法でサイズを調整できるようにする。 */
        ImVec2 low = footprint[0], high = footprint[0];
        for (int i = 1; i < 4; ++i)
        {
            low.x = (std::min)(low.x, footprint[i].x); low.y = (std::min)(low.y, footprint[i].y);
            high.x = (std::max)(high.x, footprint[i].x); high.y = (std::max)(high.y, footprint[i].y);
        }
        const ImVec2 center((low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f);
        const Vector4& uv = m_miniMapSpriteUV[6];
        const float aspect = m_miniMapTextures[6].GetWidth() * (uv.z - uv.x) /
            (std::max)(1.0f, m_miniMapTextures[6].GetHeight() * (uv.w - uv.y));
        const float baseWidth = (std::max)(high.x - low.x, (high.y - low.y) * aspect);
        const float frameWidth = baseWidth * m_miniMapCameraWidthScale;
        const float frameHeight = baseWidth / aspect * m_miniMapCameraHeightScale;
        image(6, ImVec2(center.x - frameWidth * 0.5f, center.y - frameHeight * 0.5f),
            ImVec2(center.x + frameWidth * 0.5f, center.y + frameHeight * 0.5f));
    };
    const float iconScale = (outerMax.x - outerMin.x) / 240.0f;
    const auto icon = [&](int index, const Vector3& world, float size, float rotation = 0.0f)
    {
        const Vector2 p = WorldToMiniMap(world);
        const Vector4& uv = m_miniMapSpriteUV[index];
        const float sourceWidth = m_miniMapTextures[index].GetWidth() * (uv.z - uv.x);
        const float sourceHeight = m_miniMapTextures[index].GetHeight() * (uv.w - uv.y);
        const float scale = size * iconScale / (std::max)(1.0f, (std::max)(sourceWidth, sourceHeight));
        const float halfWidth = sourceWidth * scale * 0.5f, halfHeight = sourceHeight * scale * 0.5f;
        /** @details （詳細）盾・塔・結晶を縦横比を保って描く。自分の矢じりだけは実際の向きに回す。 */
        ImVec2 corners[4];
        const Vector2 offsets[] = {Vector2(-halfWidth,-halfHeight), Vector2(halfWidth,-halfHeight),
            Vector2(halfWidth,halfHeight), Vector2(-halfWidth,halfHeight)};
        for (int i = 0; i < 4; ++i)
            corners[i] = ImVec2(viewport->Pos.x + p.x + offsets[i].x * std::cos(rotation) - offsets[i].y * std::sin(rotation),
                viewport->Pos.y + p.y + offsets[i].x * std::sin(rotation) + offsets[i].y * std::cos(rotation));
        if (auto* texture = m_miniMapTextures[index].GetShaderResourceView())
        {
            ImVec2 shadow[4];
            for (int i = 0; i < 4; ++i) shadow[i] = ImVec2(corners[i].x + iconScale, corners[i].y + iconScale);
            draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture), shadow[0], shadow[1], shadow[2], shadow[3],
                ImVec2(uv.x,uv.y), ImVec2(uv.z,uv.y), ImVec2(uv.z,uv.w), ImVec2(uv.x,uv.w), IM_COL32(0,0,0,180));
            draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture), corners[0], corners[1], corners[2], corners[3],
                ImVec2(uv.x,uv.y), ImVec2(uv.z,uv.y), ImVec2(uv.z,uv.w), ImVec2(uv.x,uv.w));
        }
    };
    const auto& campaign = GameSession::Campaign();
    /** @details （詳細）視界制限は設けず、生存中の守護敵と未破壊の建造物を最初から表示する。 */
    for (int i = 0; i < 2; ++i)
        if (!campaign.guardianDefeated[i]) icon(3, m_guardians[i], 21.0f);
    if (campaign.structureHp[0] > 0) icon(4, m_structures[0], 21.0f);
    if (campaign.structureHp[1] > 0) icon(5, m_structures[1], 21.0f);
    icon(2, m_player, 24.0f, m_playerYaw + PI);
    draw->PopClipRect();
    image(1, frameMin, frameMax);
    /** @details （詳細）カメラ枠は最後に描き、移動するアイコンで枠が隠れたり現れたりしないようにする。 */
    draw->PushClipRect(a, b, true);
    drawCameraFrame();
    draw->PopClipRect();
}

/** @brief （概要）ミニマップ画像と透明余白の切り出し情報を読み込む。 */
void FieldScene::LoadFieldMiniMapAssets()
{
    /** @details （詳細）カメラ枠は縮小表示でも線が途切れにくい太線版を使い、形と金属の質感を引き継ぐ。 */
    const char* miniImages[] = {"map.png", "frame.png", "player.png", "enemy.png", "tower.png", "nexus.png", "camera_thick.png"};
    for (std::size_t i = 0; i < m_miniMapTextures.size(); ++i)
    {
        m_miniMapTextures[i].Load(std::string("assets/UI/MiniMap/") + miniImages[i]);
        m_miniMapSpriteUV[i] = Vector4(0, 0, 1, 1);
    }
    /** @details （詳細）元画像を切り直さずUVで透明余白を除き、小さい表示でも絵柄の大きさを揃える。 */
    std::ifstream miniRegions("assets/UI/MiniMap/sprite_regions.txt");
    for (auto& uv : m_miniMapSpriteUV)
    {
        Vector4 region;
        if (!(miniRegions >> region.x >> region.y >> region.z >> region.w)) break;
        if (std::isfinite(region.x) && std::isfinite(region.y) && std::isfinite(region.z) && std::isfinite(region.w) &&
            region.x >= 0 && region.y >= 0 && region.z <= 1 && region.w <= 1 && region.x < region.z && region.y < region.w)
            uv = region;
    }
}

