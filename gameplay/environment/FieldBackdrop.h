/** @file
 * @brief （概要）床範囲を囲む森の背景・外周の影・霧を生成し、環境設定に従って描画する。
 */
#pragma once
#include "../../system/rendering/CShader.h"
#include "../../system/rendering/CTexture.h"
#include "../../system/rendering/CVertexBuffer.h"
#include "../../system/rendering/CIndexBuffer.h"

/** @brief （概要）探索マップや対戦アリーナの外側に、低い森・外周の影・薄い霧を描画する。
 * @details （詳細）装飾だけを担当し、地形・当たり判定・歩行グリッドには影響しない。 */
class FieldBackdrop
{
public:
    /** @brief （概要）フィールド設定で編集する遠景の表示値。
     * @details （詳細）設定がない場合と、初期値に戻す操作では同じ既定値を使う。 */
    struct Settings
    {
        bool showForest = true; ///< @brief （概要）森の背景を表示するか。
        bool showShadow = true; ///< @brief （概要）外周の影を表示するか。
        bool showMist = true; ///< @brief （概要）外周と遠方の霧を表示するか。
        float brightness = 1.0f; ///< @brief （概要）既存の森の色に掛ける明るさ倍率。
        float forestScale = 1.0f; ///< @brief （概要）樹冠の表示サイズ倍率。大きいほど木々の模様が大きくなる。
        float shadowOpacity = 0.55f; ///< @brief （概要）外周の影の最大濃度。
        float mistDensity = 1.0f; ///< @brief （概要）既存の薄い霧に掛ける濃度倍率。
    };
    /** @brief （概要）素材と描画バッファを初回だけ準備する。
     * @param localMin （引数）表示モデルのローカル座標の最小値。
     * @param localMax （引数）表示モデルのローカル座標の最大値。
     * @param mapWorld （引数）地形と同じ拡大率・配置を適用する行列。
     * @param rectangular （引数）対戦アリーナならtrue。探索用地図画像を使わず、角を丸めた矩形の輪郭を使う。 */
    void Initialize(const Vector3& localMin, const Vector3& localMax, const Matrix4x4& mapWorld, bool rectangular = false);
    /** @brief （概要）対戦用の森を、斜面の裾と同じ高さへ接続する。
     * @param height （引数）森を投影する平面のY座標。 */
    void SetForestHeight(float height) { m_parameters.settings.x = height; }
    /** @brief （概要）斜面の広さに合わせ、影と霧の輪郭を更新する。
     * @param minimum （引数）ワールド座標での左手前端。
     * @param maximum （引数）ワールド座標での右奥端。 */
    void SetOutlineBounds(const Vector3& minimum, const Vector3& maximum);
    /** @brief （概要）森の遠景または外周の霧を、現在のカメラに合わせて描画する。
     * @param view （引数）ゲームカメラのビュー行列。
     * @param projection （引数）ゲームカメラの射影行列。
     * @param edgeMist （引数）falseなら地形より先に森、trueなら地形の後に薄い霧を描く。
     * @param tuning （引数）即時反映する背景の表示・明るさ・大きさ・影と霧の濃度。 */
    void Draw(const Matrix4x4& view, const Matrix4x4& projection, bool edgeMist, const Settings& tuning);
private:
    /** @brief （概要）シェーダーへ渡す行列と描画範囲。float4単位で配置する。 */
    struct Parameters
    {
        Matrix4x4 inverseViewProjection;
        Vector4 bounds; ///< @brief （概要）マップの左端・奥端・横幅の逆数・奥行きの逆数。
        Vector4 settings; ///< @brief （概要）背景の高さ・基準の地面高さ・森の繰り返し幅・描画種別。
        Vector4 appearance; ///< @brief （概要）明るさ・模様サイズ・影の濃さ・霧の濃さ。
        Vector4 visibility; ///< @brief （概要）森・影・霧の表示フラグと予備値。
        Vector4 silhouette; ///< @brief （概要）矩形輪郭を使うか、角の丸み、輪郭のぼかし幅、予備値。
    } m_parameters{};
    CShader m_shader;
    CTexture m_forest;
    CTexture m_outline; ///< @brief （概要）モデルから生成した地図の透明度を、地形の輪郭として利用する。
    CVertexBuffer<VERTEX_3D> m_vertices;
    CIndexBuffer m_indices;
    ComPtr<ID3D11Buffer> m_buffer;
    ComPtr<ID3D11SamplerState> m_sampler;
    bool m_ready = false; ///< @brief （概要）必要な素材とGPUバッファを準備できたか。
};
