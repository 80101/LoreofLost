/** @file
 * @brief （概要）クリック地点の地形追従マーカーと時間経過による表示演出。
 */
#pragma once
#include <array>
#include <vector>
#include "../../gameplay/objects/GameObject.h"
#include "../../system/scene/IScene.h"
#include "../../system/rendering/CVertexBuffer.h"
#include "../../system/rendering/CMaterial.h"
class MapCollision;
/** @brief （概要）地形に沿う3方向の矢印で移動指示を知らせる。
 * @details （詳細）床三角形で図形を切り抜き、斜面の折れ目にも追従させる。 */
class MoveIndicator : public gameobject
{
public:
    MoveIndicator(IScene* scene) : gameobject(scene) {}
    void init() override;
    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void dispose() override {}
    /** @brief （概要）投影先の床を指定する。所有権はシーンに残す。
     * @param ground （引数）このマーカーより長く存在する床判定。 */
    void SetGround(const MapCollision* ground) { m_ground=ground; }
    /** @brief （概要）クリック地点で演出を開始する。
     * @param pos （引数）ワールド位置。高さは床から求め直す。
     * @param attackMove （引数）攻撃移動なら赤金、通常なら金と緑。 */
    void Show(const Vector3& pos, bool attackMove);
    /** @brief （概要）歩行不可地点を三角形と感嘆符の警告で知らせる。代替移動先の表示は作らない。
     * @param pos （引数）補正する前のクリック地点。
     * @param baseHeight （引数）クリック地点に床がない場合の固定基準平面の高さ。
     * @details （詳細）床があれば既存の床投影を利用し、約0.45秒で消える。 */
    void ShowBlocked(const Vector3& pos, float baseHeight);
    /** @brief （概要）再戦やシーン移動時に表示を消す。 */
    void Reset() { m_active=false; m_lifeTime=0; m_triangles.clear(); }
    bool IsActive() const { return m_active; }
private:
    /** @brief （概要）凸多角形を床の面で切り抜き、地形上の描画頂点へ変換する。
     * @param shape （引数）XZ平面の図形。
     * @param color （引数）透明度を含む色。
     * @param vertices （引数）描画頂点の出力先。 */
    void Project(const std::vector<Vector3>& shape,const Color& color,std::vector<VERTEX_3D>& vertices) const;
    CVertexBuffer<VERTEX_3D> m_vertices;
    size_t m_vertexCapacity=0; ///< （変数）頂点数が増えた時だけGPUバッファを拡張する。
    CMaterial m_material;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_blockedDepth; ///< @brief （概要）壁の内側でも拒否表示を見失わない、深度書き込みなしの警告用設定。
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_raster;
    const MapCollision* m_ground=nullptr; ///< （変数）シーンが所有する投影先。
    std::vector<std::array<Vector3,3>> m_triangles; ///< （変数）クリック時に収集する近くの床。
    Vector3 m_center{};
    float m_lifeTime=0;
    bool m_attackMove=false;
    bool m_blocked=false; ///< @brief （概要）通常の矢印の代わりに琥珀色の警告を描くか。
    bool m_active=false;
};
