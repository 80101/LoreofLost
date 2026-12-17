/** @file
 * @brief （概要）対戦床の外側に森へつながる斜面を生成・描画し、外周の岩・木の接地高さを返す。
 */
#pragma once
#include "../../system/rendering/CShader.h"
#include "../../system/rendering/CTexture.h"
#include "../../system/rendering/CMaterial.h"
#include "../../system/rendering/CVertexBuffer.h"
#include "../../system/rendering/CIndexBuffer.h"

/** @brief （概要）対戦フィールドの縁から下がる、苔むした土と岩の側面を描く。
 * @details （詳細）外周を連続した起伏のあるメッシュにし、通行範囲には登録しない。 */
class ArenaSkirt
{
public:
    /** @brief （概要）平面の端に合う側面を一度だけ作成する。
     * @param minimum （引数）フィールド左下端のXZ座標と地面の高さ。
     * @param maximum （引数）フィールド右上端のXZ座標と地面の高さ。 */
    void Initialize(const Vector3& minimum, const Vector3& maximum);
    /** @brief （概要）高さと広さを変更し、同じバッファの頂点だけを更新する。
     * @param height （引数）床から森までの高低差。
     * @param width （引数）床の端から裾までの基準の広さ。 */
    void SetDimensions(float height, float width);
    /** @brief （概要）地面の下へ段階的に暗くなる側面を描画する。 */
    void Draw();
    /** @brief （概要）装飾用の斜面の高さを、描画に使う三角形から調べる。
     * @param x （引数）配置する位置のX座標。
     * @param z （引数）配置する位置のZ座標。
     * @return （戻り値）斜面の高さ。床の内側は床、裾の外側は森の高さを返す。 */
    float GetGroundHeight(float x, float z) const;
    /** @brief （概要）斜面の裾と接続する森の高さを返す。
     * @return （戻り値）最外周の頂点と共通のY座標。 */
    float GetForestHeight() const { return m_forestHeight; }
private:
    /** @brief （概要）表示面と装飾用高さ照会を同じ形へ更新する。 */
    void RebuildGeometry();
    static constexpr int kSegments = 80;
    static constexpr int kRings = 6;
    Vector3 m_minimum{}, m_maximum{};
    float m_forestHeight = 0.0f; ///< @brief （概要）裾と森の両方で使う高さ。
    float m_height = 40.0f; ///< @brief （概要）調整可能な高低差。初期値は従来の見た目。
    float m_width = 210.0f; ///< @brief （概要）調整可能な斜面の広さ。
    std::vector<VERTEX_3D> m_groundVertices; ///< @brief （概要）装飾の配置を、実際に描く斜面へ合わせるための頂点。
    std::vector<unsigned int> m_groundIndices; ///< @brief （概要）高さの補間に使う三角形の頂点番号。
    CShader m_shader;
    CTexture m_texture;
    CMaterial m_material;
    CVertexBuffer<VERTEX_3D> m_vertices;
    CIndexBuffer m_indices;
    ComPtr<ID3D11SamplerState> m_sampler;
    unsigned int m_indexCount = 0; ///< @brief （概要）描画する三角形のインデックス数。
};
