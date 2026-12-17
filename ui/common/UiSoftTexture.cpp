/** @file
 * @brief （概要）既存UI画像からぼかした画像を用意し、決着演出などの柔らかい表示へ使う。
 */
#include "UiSoftTexture.h"
#include <cstdint>
#include <cstring>
#include <vector>
#include <utility>

/** @brief （概要）透過画像の輪郭を汚さず平滑化し、演出中の画像処理を省く。
 * @param device （引数）描画装置。
 * @param context （引数）GPU画像を読み出すコンテキスト。
 * @param source （引数）平滑化する既存の画像。
 * @return （戻り値）一段以上の平滑化を作成できた場合はtrue。 */
bool UiSoftTexture::Initialize(ID3D11Device* device,ID3D11DeviceContext* context,ID3D11ShaderResourceView* source)
{
    m_levels={}; m_count=0;
    if (!source) return false;
    m_levels[0]=source; m_count=1;
    if (!device || !context) return false;
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    source->GetResource(resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> original;
    if (FAILED(resource.As(&original))) return false;
    D3D11_TEXTURE2D_DESC desc{};
    original->GetDesc(&desc);
    if (desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM || desc.ArraySize!=1 || desc.SampleDesc.Count!=1) return false;
    D3D11_TEXTURE2D_DESC readbackDesc=desc;
    readbackDesc.MipLevels=1; readbackDesc.BindFlags=0; readbackDesc.MiscFlags=0;
    readbackDesc.Usage=D3D11_USAGE_STAGING; readbackDesc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> readback;
    if (FAILED(device->CreateTexture2D(&readbackDesc,nullptr,readback.GetAddressOf()))) return false;
    context->CopySubresourceRegion(readback.Get(),0,0,0,0,original.Get(),0,nullptr);
    UINT width=desc.Width,height=desc.Height;
    std::vector<std::uint8_t> pixels(static_cast<size_t>(width)*height*4);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped))) return false;
    for (UINT y=0;y<height;++y)
        std::memcpy(pixels.data()+static_cast<size_t>(y)*width*4,
            static_cast<const std::uint8_t*>(mapped.pData)+static_cast<size_t>(y)*mapped.RowPitch,static_cast<size_t>(width)*4);
    context->Unmap(readback.Get(),0);
    for (int level=1;level<static_cast<int>(m_levels.size()) && (width>1 || height>1);++level)
    {
        const UINT nextWidth=(std::max)(1u,width/2),nextHeight=(std::max)(1u,height/2);
        std::vector<std::uint8_t> next(static_cast<size_t>(nextWidth)*nextHeight*4);
        for (UINT y=0;y<nextHeight;++y) for (UINT x=0;x<nextWidth;++x)
        {
            unsigned alpha=0,r=0,g=0,b=0,count=0;
            /** @details （詳細）奇数寸法でも端の画素を含め、透明度で重み付けした色を平均する。透明な黒を輪郭へ混ぜない。 */
            for (UINT sy=y*height/nextHeight;sy<(y+1)*height/nextHeight;++sy)
                for (UINT sx=x*width/nextWidth;sx<(x+1)*width/nextWidth;++sx)
                {
                    const auto* p=&pixels[(static_cast<size_t>(sy)*width+sx)*4];
                    alpha+=p[3]; r+=p[0]*p[3]; g+=p[1]*p[3]; b+=p[2]*p[3]; ++count;
                }
            auto* p=&next[(static_cast<size_t>(y)*nextWidth+x)*4];
            p[0]=static_cast<std::uint8_t>(alpha ? r/alpha : 0);
            p[1]=static_cast<std::uint8_t>(alpha ? g/alpha : 0);
            p[2]=static_cast<std::uint8_t>(alpha ? b/alpha : 0);
            p[3]=static_cast<std::uint8_t>(alpha/count);
        }
        D3D11_TEXTURE2D_DESC textureDesc{};
        textureDesc.Width=nextWidth; textureDesc.Height=nextHeight;
        textureDesc.MipLevels=1; textureDesc.ArraySize=1; textureDesc.Format=desc.Format;
        textureDesc.SampleDesc.Count=1; textureDesc.Usage=D3D11_USAGE_IMMUTABLE; textureDesc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data{}; data.pSysMem=next.data(); data.SysMemPitch=nextWidth*4;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        if (FAILED(device->CreateTexture2D(&textureDesc,&data,texture.GetAddressOf())) ||
            FAILED(device->CreateShaderResourceView(texture.Get(),nullptr,m_levels[level].GetAddressOf()))) break;
        ++m_count; width=nextWidth; height=nextHeight; pixels=std::move(next);
    }
    return m_count>1;
}
