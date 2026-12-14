/** @file
 * @brief （概要）床高さの取得、壁接触と三角形の空間分割。歩行経路の生成は呼び出し側が担当する。
 */
#pragma once
#include <vector>
#include <array>
#include <cstdint>
#include "../core/CommonTypes.h"

class CStaticMesh;

class MapCollision
{
public:
    /** @brief （概要）縦カプセルの全ての球で使い回す壁候補。毎回のメモリ確保も避ける。
     * @details （詳細）空間分割はXZなので、同じXZ中心を持つ全ての高さの球をこの候補で調べられる。 */
    struct WallQuery
    {
        std::vector<int> indices;
        Vector2 minimum{},maximum{}; ///< @brief （概要）候補に含めたセル全体のXZ範囲。球全体が外へ出たら再取得する。
        uint64_t revision=0;
        bool valid=false;
    };
    /** @brief （概要）1フレームの押し戻しで使った検索・接触計算の時間と回数。時間の単位はms。 */
    struct WallPushMetrics
    {
        double candidateMs=0,contactMs=0;
        uint64_t queries=0,spheres=0,triangleTests=0;
        int iterations=0;
    };
private:

    struct Triangle
    {
        Vector3 v0;
        Vector3 v1;
        Vector3 v2;

        Vector3 normal;
    };

    // 壁のTriangleを入れるSpatial Gridの1セル
    struct WallGridCell
    {
        std::vector<int> triangleIndices;
    };

    std::vector<Triangle> m_floorTriangles;
    std::vector<Triangle> m_wallTriangles;
    std::vector<WallGridCell> m_floorGrid; ///< @brief （概要）高さ取得時に、周辺の床三角形だけを探すXZ空間分割。
    int m_floorGridWidth=0, m_floorGridHeight=0;
    float m_floorGridOriginX=0, m_floorGridOriginZ=0;
    float m_floorGridCellSize=100.0f; ///< @brief （概要）検索範囲だけを区切る幅。床判定の精度は変えない。
    uint64_t m_revision=0; ///< @brief （概要）再構築時に更新し、利用側の判定キャッシュを無効化する番号。
    /** @brief （概要）各床三角形を、そのXZ範囲が重なる全セルへ登録する。 */
    void BuildFloorGrid();
    /** @brief （概要）壁三角形の現内容から検索用空間分割だけを作り直す。床は変更しない。 */
    void BuildWallGrid();

    // =========================
    // 壁Spatial Grid
    // =========================

    std::vector<WallGridCell> m_wallGrid;

    int m_wallGridWidth = 0;
    int m_wallGridHeight = 0;

    float m_wallGridCellSize = 50.0f;

    float m_wallGridOriginX = 0.0f;
    float m_wallGridOriginZ = 0.0f;


    // ワールド座標 → Spatial GridのX座標
    int GetWallGridX(float x) const;

    // ワールド座標 → Spatial GridのZ座標
    int GetWallGridZ(float z) const;

    // Grid座標 → 配列番号
    int GetWallGridIndex(int x, int z) const;

    // TriangleをSpatial Gridへ登録
    void AddWallTriangleToGrid(
        int triangleIndex,
        const Triangle& tri);

    /** @brief （概要）球のXZ範囲と重なる壁グリッドから、判定候補の三角形番号だけを取り出す。
     * @param center （引数）現在の球の中心。
     * @param radius （引数）球の半径。
     * @param indices （引数）番号順かつ重複なしで返す出力先。領域は再検索でも再利用する。
     * @param coveredMinimum （引数）取得したセル全体のXZ最小値。不要なら省略する。
     * @param coveredMaximum （引数）取得したセル全体のXZ最大値。不要なら省略する。
     * @details （詳細）大きい三角形は複数セルに登録されるため、候補の重複を除いてから正確な接触判定へ渡す。 */
    void CollectNearbyWallTriangles(const Vector3& center,float radius,std::vector<int>& indices,
        Vector2* coveredMinimum=nullptr,Vector2* coveredMaximum=nullptr) const;
    /** @brief （概要）共有候補が球の全範囲を覆わなくなった場合だけ、候補と計測値を更新する。 */
    void EnsureWallQuery(const Vector3& center,float radius,WallQuery& query,WallPushMetrics& metrics) const;


public:
    /** @brief （概要）コリジョンが作り直されたか確認するための番号を返す。 */
    uint64_t GetRevision() const { return m_revision; }
    /** @brief （概要）変換後の床・壁の頂点内容を識別する。実行ごとの更新番号と異なり、次回起動時も比較できる。 */
    uint64_t GetContentFingerprint() const;

    /** @brief （概要）指定範囲の床三角形を取り出し、地形に沿う装飾の描画に使う。
     * @param center （引数）ワールド座標の中心。
     * @param radius （引数）XZ方向の取得半径。描画用なので歩行可否は変更しない。
     * @return （戻り値）範囲と重なる床三角形のワールド座標。 */
    std::vector<std::array<Vector3, 3>> GetGroundTriangles(const Vector3& center, float radius) const;

    /** @brief （概要）実際の床・壁判定に登録された三角形の辺を描画する。 */
    void DrawDebug(const Vector3& center, float radius, const Color& color) const;

    bool Build(CStaticMesh* mesh, const Matrix4x4& world, bool includePerimeterWalls = false);

    /** @brief （概要）閉じた固定障害物の面を追加し、既存の外周壁と同じ判定へ登録する。
     * @param triangles （引数）ワールド座標の壁面。読み込み時のみ呼ぶ。
     * @details （詳細）更新番号と内容指紋が変わり、古い経路キャッシュは再利用されない。床高さは追加しない。 */
    void AppendWallTriangles(const std::vector<std::array<Vector3,3>>& triangles);

    /** @brief （概要）指定XZの床高さをワールド単位で取得する。
     * @return （戻り値）床に当たれば高さ、当たらなければ0。
     * @details （詳細）床の欠落と高さ0を区別する用途では、成功可否を返すオーバーロードを使う。 */
    float GetGroundHeight(const float& x, const float& z) const;

    bool RayTriangle(
        const Vector3& rayOrigin,
        const Vector3& rayDir,
        const Triangle& tri,
        float& t) const;

    Vector3 ResolveWallCollision(
        const Vector3& position,
        float radius) const;

    void ClosestPointTriangle(
        const Vector3& point,
        const Vector3& a,
        const Vector3& b,
        const Vector3& c,
        Vector3& closest) const;

    // 床コリジョンマップとのレイ当たり判定
    bool RayCastGround(
        const Vector3& rayOrigin,
        const Vector3& rayDir,
        Vector3& hitPos) const;

    /** @brief （概要）閉じた壁モデルの内部かどうかを判定する。
     * @param position （引数）ワールド座標の判定点。
     * @return （戻り値）壁の内部ならtrue。表面との距離による接触判定とは別に使う。
     * @details （詳細）閉じた形状と、一つの形状内で統一された面の向きを前提とする。
     * フィールドのグリッド構築時に使い、厚い壁の中心まで歩行不可にする。 */
    bool IsInsideWallVolume(const Vector3& position) const;

    /** @brief （概要）空間分割で球の近くの壁だけを調べ、従来と同じ最近接点の計算で押し戻す。
     * @param center （引数）補正前の球の中心。
     * @param radius （引数）球の半径。
     * @return （戻り値）壁との重なりを補正した中心位置。
     * @details （詳細）補正で別のセルへ移った場合は候補を再取得する。三角形の判定順と押し戻す量は従来を維持する。 */
    Vector3 ResolveSphere(
        const Vector3& center,
        float radius) const;

    /** @brief （概要）カプセル全体の初回の壁候補を取得し、各球と反復処理で共有する。
     * @param foot （引数）縦カプセルの足元。同じXZ中心を全ての球が使う。
     * @param radius （引数）接触余裕を含む球の半径。
     * @param query （引数）再利用する候補領域。
     * @param metrics （引数）候補検索の時間と回数の加算先。 */
    void PrepareCapsuleWallQuery(const Vector3& foot,float radius,WallQuery& query,WallPushMetrics& metrics) const;
    /** @brief （概要）共有候補を使って球を押し戻し、接触計算の時間を検索時間と分けて測る。
     * @param center （引数）判定する球の中心。
     * @param radius （引数）球の半径。
     * @param query （引数）カプセル全体で共有する壁候補。
     * @param metrics （引数）処理時間と回数の加算先。
     * @return （戻り値）従来と同じ順番と補正量で押し戻した球の中心。
     * @details （詳細）押し戻しで候補範囲を外れた場合は再検索し、新しく近づいた壁の見落としを防ぐ。 */
    Vector3 ResolveSphereWithCandidates(const Vector3& center,float radius,WallQuery& query,WallPushMetrics& metrics) const;

    bool GetGroundHeight(
        float x,
        float z,
        float& y) const;

    bool IsBlocked(
        const Vector3& pos,
        float radius = 8.0f) const;

    // 経路探索用 壁にぶつかるか
    bool IsLineWalkable(
        const Vector3& start,
        const Vector3& end,
        float playerradius = 8.0f) const;

};
