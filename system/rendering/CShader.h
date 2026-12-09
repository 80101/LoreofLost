#pragma once
#include	<wrl/client.h>
#include	<string>

#include	<d3d11.h>
#include	"../core/NonCopyable.h"

using Microsoft::WRL::ComPtr;

class CShader : NonCopyable{
public:
	void Create(std::string vs, std::string ps, std::string gs = "");
	void SetGPU();
    /** @brief （概要）通常描画に必要な頂点・ピクセルシェーダーと入力レイアウトが作成済みか。 */
    bool IsReady() const { return m_pVertexShader.Get()!=nullptr && m_pPixelShader.Get()!=nullptr && m_pVertexLayout.Get()!=nullptr; }
private:
	ComPtr<ID3D11VertexShader> m_pVertexShader;		// 頂点シェーダー
	ComPtr<ID3D11PixelShader>  m_pPixelShader;		// ピクセルシェーダー
	ComPtr<ID3D11InputLayout>  m_pVertexLayout;		// 頂点レイアウト
	ComPtr<ID3D11GeometryShader> m_pGeometryShader;	// ジオメトリシェーダー
};

