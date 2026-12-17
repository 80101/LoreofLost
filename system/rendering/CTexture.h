/** @file
 * @brief （概要）画像からDirect3Dテクスチャを読み込み、シェーダー参照ビューと寿命を管理する。
 */
#pragma once

#include	<d3d11.h>
#include	<string>
#include	<wrl/client.h>							// ComPtrの定義を含むヘッダファイル
#include	<filesystem>
#include	"../core/NonCopyable.h"

using Microsoft::WRL::ComPtr;

// テクスチャを扱うクラス
class CTexture : NonCopyable
{
	std::string m_texname{};						// ファイル名
	ComPtr<ID3D11ShaderResourceView> m_srv{};		// シェーダーリソースビュー

	int m_width{};									///< @brief （概要）読み込んだ画像の幅（画素）。
	int m_height{};									///< @brief （概要）読み込んだ画像の高さ（画素）。
	int m_bpp{};									///< @brief （概要）stb_imageが返す元画像のチャンネル数。名前に反してビット数ではなく、GPU出力はRGBA4チャンネル。
public:
	bool Load(const std::string& filename);
    /** @brief （概要）メモリ内の符号化画像をRGBAへ展開してテクスチャを作る。既存の関数名を維持する。
     * @param data （引数）画像ファイル相当のバイト列。生のRGBA画素配列ではない。
     * @param len （引数）入力バイト数。入力メモリは呼び出し側が所有する。 */
	bool LoadFromFemory(const unsigned char* data,int len);

	bool Load(const std::u8string& filename);		// 20250711

    /** @brief （概要）保持する画像をピクセルシェーダーのt0へ設定する。
     * @pre （前提）画像の読み込みとGPU資源の生成を終えていること。 */
	void SetGPU();
	ID3D11ShaderResourceView* GetShaderResourceView() const { return m_srv.Get(); }

	int GetWidth() { return m_width; }				// 20260414
	int GetHeight() { return m_height; }			// 20260414

};