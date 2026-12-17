/** @file
 * @brief （概要）HLSLの頂点・ピクセル・任意のジオメトリシェーダーと入力レイアウトを生成し、GPUへ設定する。
 */
#pragma once
#include	<wrl/client.h>
#include	<string>

#include	<d3d11.h>
#include	"../core/NonCopyable.h"

using Microsoft::WRL::ComPtr;

class CShader : NonCopyable{
public:
    /** @brief （概要）ファイルからシェーダーを生成する。
     * @param vs （引数）頂点シェーダーのファイルパス。
     * @param ps （引数）ピクセルシェーダーのファイルパス。
     * @param gs （引数）ジオメトリシェーダーのパス。空なら生成しない。
     * @post （事後条件）利用前にIsReadyで通常描画の必須資源を確認できる。 */
	void Create(std::string vs, std::string ps, std::string gs = "");
    /** @brief （概要）保持するシェーダーと入力レイアウトを現在の描画コンテキストへ設定する。
     * @pre （前提）Createを終え、描画に必要な資源が作成されていること。 */
	void SetGPU();
    /** @brief （概要）通常描画に必要な頂点・ピクセルシェーダーと入力レイアウトが作成済みか。 */
    bool IsReady() const { return m_pVertexShader.Get()!=nullptr && m_pPixelShader.Get()!=nullptr && m_pVertexLayout.Get()!=nullptr; }
private:
	ComPtr<ID3D11VertexShader> m_pVertexShader;		// 頂点シェーダー
	ComPtr<ID3D11PixelShader>  m_pPixelShader;		// ピクセルシェーダー
	ComPtr<ID3D11InputLayout>  m_pVertexLayout;		// 頂点レイアウト
	ComPtr<ID3D11GeometryShader> m_pGeometryShader;	// ジオメトリシェーダー
};

