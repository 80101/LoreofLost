/** @file
 * @brief （概要）光源視点の深度描画と、通常描画へ戻すための影用描画資源。
 */
#pragma once

#include "../core/CommonTypes.h"
#include "CShader.h"
#include <d3d11.h>

/**
 * @brief （概要）キャラクターの深度シャドウマップを作り、地面で参照できるようにする。
 * @details （詳細）光から見た深さだけを別の画像へ描画する。描画先と画面範囲は終了時に元へ戻す。
 */
class ShadowMap
{
public:
    /** @brief （概要）深度画像と描画に必要なシェーダーを一度だけ作る。
     *  @return （戻り値）必要な画像やバッファーを作れた場合は true。
     */
    bool Init();

    /** @brief （概要）光の視点に切り替え、キャラクターの影用描画を開始する。
     *  @param center （引数）影を描く範囲の中心。
     *  @param extent （引数）光から見た影の描画範囲の一辺。
     *  @return （戻り値）描画を開始できた場合は true。
     */
    bool Begin(const Vector3& center, float extent);

    /** @brief （概要）影用の描画を終了し、元の描画先と画面範囲を復元する。 */
    void End();

    /** @brief （概要）地面用シェーダーに深度画像と光の行列を設定する。
     *  @param opacity （引数）影の濃さ。0は透明、1は最も濃い。
     */
    void BindGround(float opacity);

    /** @brief （概要）深度画像の参照を解除し、次の影用描画に備える。 */
    void UnbindGround();

private:
    static constexpr UINT kResolution = 2048; ///< （変数）影用の深度画像の縦横の画素数。
    ComPtr<ID3D11Texture2D> m_depthTexture; ///< （変数）光から見たキャラクターの深さを保存する画像。
    ComPtr<ID3D11DepthStencilView> m_depthView; ///< （変数）深度画像を書き込むためのビュー。
    ComPtr<ID3D11ShaderResourceView> m_depthResource; ///< （変数）地面のシェーダーから深度画像を読むためのビュー。
    ComPtr<ID3D11SamplerState> m_comparisonSampler; ///< （変数）地面とキャラクターの深さを比較する設定。
    ComPtr<ID3D11Buffer> m_lightBuffer; ///< （変数）光の行列と影の濃さをシェーダーに渡すバッファー。
    CShader m_depthShader; ///< （変数）アニメーション付きモデルを影用に描くシェーダー。
    CShader m_groundShader; ///< （変数）影を受け取る地面用シェーダー。
    ComPtr<ID3D11RenderTargetView> m_previousTarget; ///< （変数）影の描画前に使っていた描画先。
    ComPtr<ID3D11DepthStencilView> m_previousDepth; ///< （変数）影の描画前に使っていた深度ビュー。
    ComPtr<ID3D11RasterizerState> m_previousRasterizer; ///< （変数）影の描画前の描画範囲やカリングの設定。
    ComPtr<ID3D11DepthStencilState> m_previousDepthState; ///< （変数）影の描画前の深度テスト設定。
    ComPtr<ID3D11Buffer> m_previousVertexConstants; ///< （変数）地面描画前の頂点シェーダー用定数。
    ComPtr<ID3D11Buffer> m_previousPixelConstants; ///< （変数）地面描画前のピクセルシェーダー用定数。
    ComPtr<ID3D11ShaderResourceView> m_previousResource; ///< （変数）地面描画前に画像枠へ設定されていた画像。
    ComPtr<ID3D11SamplerState> m_previousSampler; ///< （変数）地面描画前の画像の読み取り設定。
    D3D11_VIEWPORT m_previousViewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
    UINT m_previousViewportCount = 0; ///< （変数）復元する画面範囲の個数。
    UINT m_previousStencilRef = 0; ///< （変数）復元するステンシル参照値。
    Matrix4x4 m_lightViewProjection = Matrix4x4::Identity; ///< （変数）地面の位置を光の座標へ変換する行列。
    bool m_ready = false; ///< （変数）深度画像などの準備が完了しているか。
    bool m_rendering = false; ///< （変数）影用の描画中か。
    bool m_groundBound = false; ///< （変数）地面描画用の画像や定数を設定中か。
};
