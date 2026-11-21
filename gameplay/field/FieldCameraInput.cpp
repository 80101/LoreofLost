/** @file
 * @brief （概要）床へのクリック投影・対象選択・フィールドカメラ。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
#include "../../scene/FieldScene.h"
#include "../../system/collision/Collision.h"
#include "../../system/input/CDirectInput.h"
#include "FieldConstants.h"
#include "../../system/input/InputManager.h"
#include "../../system/math/Utility.h"
#include "../../Application.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>
using namespace FieldDetail;

/** @brief （概要）クリック位置を床または固定基準平面から取得する。 */
bool FieldScene::GetMouseGroundPosition(Vector3& hit) const
{
    const auto& input = CInputManager::GetInstance();
    const Matrix4x4 world = Matrix4x4::Identity;
    const auto unproject = [&](float depth)
    {
        return utility::UnprojectSimpleMath(
            Vector3(static_cast<float>(input.GetMouseX()), static_cast<float>(input.GetMouseY()), depth),
            0, 0, Application::GetWidth(), Application::GetHeight(), 0.0f, 1.0f,
            m_camera.GetProjMatrix(), m_camera.GetViewMatrix(), world);
    };
    const Vector3 nearPoint = unproject(0.0f);
    Vector3 direction = unproject(1.0f)-nearPoint;
    direction.Normalize();
    /** @details （詳細）壁の高い表面を拾うと、そのXZ座標を地面に置き直す時に画面上の位置がずれる。
     * クリック座標は床を優先し、歩けるかどうかだけを歩行グリッドで判定する。 */
    if (m_floorCollision.RayCastGround(nearPoint,direction,hit)) return true;
    /** @details （詳細）コリジョン自体のない場所でもクリック方向を得るため、固定の基準高さへ投影する。
     * ここで床を追加するわけではなく、実際の移動は到達可能ノードか障害物の手前までに制限する。 */
    if (std::abs(direction.y)<0.00001f) return false;
    const float distance=(m_cameraBaseHeight-nearPoint.y)/direction.y;
    if (distance<0 || !std::isfinite(distance)) return false;
    hit=nearPoint+direction*distance;
    return true;
}

/** @brief （概要）固定基準高さとズームを保ち、画面端とミニマップ目標へ追従する。 */
void FieldScene::UpdateFieldCamera(float dt, bool uiCapturingInput)
{
    auto& input = CInputManager::GetInstance();
    if (!uiCapturingInput)
    {
        const LONG wheel = CDirectInput::GetInstance().GetMouseWheel();
        if (wheel > 0) m_camera.SetZoomRate(-0.05f);
        else if (wheel < 0) m_camera.SetZoomRate(0.05f);
        if (input.IsKeyPressed(DIK_SPACE))
        {
            m_cameraTarget = Vector3(m_player.x, m_cameraBaseHeight, m_player.z);
            m_cameraFollowingTarget = false;
        }
        else
        {
            /** @details （詳細）1対1の画面端40ピクセルを使い、移動量は経過時間に合わせる。 */
            const int width=Application::GetWidth(), height=Application::GetHeight();
            const float step=600.0f*dt;
            if (width > 0 && height > 0)
            {
                /** @details （詳細）1対1と同様に画面外の座標を画面端へ収めてから移動方向を判定する。 */
                const int x=(std::clamp)(input.GetMouseX(),0,width-1);
                const int y=(std::clamp)(input.GetMouseY(),0,height-1);
                Vector3 offset{};
                if (x <= 40) offset.x -= step;
                if (x >= width-40) offset.x += step;
                if (y <= 40) offset.z += step;
                if (y >= height-40) offset.z -= step;
                if (offset.LengthSquared() > 0.0f)
                {
                    /** @details （詳細）画面端操作を優先し、現在表示中の位置から動かす。
                     * 追従中の古い目標へ飛ばず、通常の画面端移動には遅れを加えない。 */
                    m_cameraTarget = m_cameraFocus + offset;
                    m_cameraFollowingTarget = false;
                }
            }
        }
    }
    if (m_cameraMin.x < m_cameraMax.x && m_cameraMin.z < m_cameraMax.z)
    {
        m_cameraTarget.x = (std::clamp)(m_cameraTarget.x, m_cameraMin.x, m_cameraMax.x);
        m_cameraTarget.z = (std::clamp)(m_cameraTarget.z, m_cameraMin.z, m_cameraMax.z);
    }
    m_cameraTarget.y = m_cameraBaseHeight;
    if (m_cameraFollowingTarget)
    {
        /** @brief （概要）ミニマップが指定した目標へ、経過時間に基づいて滑らかに近づける。
         * @details （詳細）指数関数の追従率でFPSによる速度差を抑える。約0.17秒で残り距離を5%にし、
         * 微小な距離では到着させて収束する。ドラッグ終了後も追従を継続する。 */
        const float blend = 1.0f - std::exp(-18.0f * (std::max)(0.0f, dt));
        m_cameraFocus += (m_cameraTarget - m_cameraFocus) * blend;
        if ((m_cameraTarget - m_cameraFocus).LengthSquared() < 0.0001f)
        {
            m_cameraFocus = m_cameraTarget;
            m_cameraFollowingTarget = false;
        }
    }
    else m_cameraFocus = m_cameraTarget;
    /** @details （詳細）対戦と同じ高さ400×倍率・後方距離250×倍率を、フィールドの固定基準に加える。
     * 共通カメラの下限0.1より安全な倍率が必要なら、フィールド内だけ下限を引き上げる。 */
    m_cameraFocus.y = m_cameraBaseHeight;
    if (m_camera.GetZoomRate() < m_cameraMinimumZoom)
        m_camera.SetZoomRate(m_cameraMinimumZoom - m_camera.GetZoomRate());
    const float zoom=m_camera.GetZoomRate();
    m_camera.SetLookat(m_cameraFocus);
    m_camera.SetPosition(m_cameraFocus+Vector3(0,400.0f*zoom,-250.0f*zoom));
    m_camera.Draw();
}

/** @brief （概要）既存の選択カプセルと球を使って攻撃対象を選ぶ。 */
int FieldScene::PickTarget() const
{
    /** @details （詳細）対戦の敵クリックと同じレイ対カプセル判定を守護敵に使う。 */
    const auto& input = CInputManager::GetInstance();
    const Matrix4x4 world = Matrix4x4::Identity;
    const auto unproject = [&](float depth)
    {
        return utility::UnprojectSimpleMath(
            Vector3(static_cast<float>(input.GetMouseX()),static_cast<float>(input.GetMouseY()),depth),
            0,0,Application::GetWidth(),Application::GetHeight(),0.0f,1.0f,
            m_camera.GetProjMatrix(),m_camera.GetViewMatrix(),world);
    };
    const Vector3 origin = unproject(0.0f);
    Vector3 direction = unproject(1.0f)-origin;
    direction.Normalize();
    const int available = AvailableTarget();
    if (available < 0) return -1;
    float distance = 0.0f;
    if (available < 2)
    {
        const Vector3 foot = m_guardians[available];
        /** @details （詳細）クリック判定だけ半径を広げ、矢の命中範囲は変えない。 */
        const auto capsule = GM31::GE::Collision::SetBoundingCapsule(
            foot+Vector3(0,m_bodyRadius,0),foot+Vector3(0,m_bodyHeight-m_bodyRadius,0),
            m_bodyRadius*kGuardianPickRadiusScale);
        return GM31::GE::Collision::CollisionRayCapsule(origin,direction,capsule,distance)
            ? available : -1;
    }
    auto sphere = GM31::GE::Collision::BoundingSphere{};
    sphere.center = m_structures[available-2]+Vector3(0,50,0);
    sphere.radius = 52.0f;
    return GM31::GE::Collision::CollisionRaySphere(origin,direction,sphere,distance)
        ? available : -1;
}


