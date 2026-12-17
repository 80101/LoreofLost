/** @file
 * @brief （概要）既存画像から柔らかい表示用の画像を作る計算を検証するテスト。
 */
#include "../ui/common/UiSoftTexture.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

/** @brief （概要）ウィンドウやゲームを起動せず、ソフトウェア描画装置で平滑化の透過・端の扱いを確認する。
 * @return （戻り値）全検証に通過すると0。 */
int main()
{
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    D3D_FEATURE_LEVEL feature{};
    assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
        device.GetAddressOf(),&feature,context.GetAddressOf())));
    /** @details （詳細）透明画素に別の色が入っていても、端にある不透明な金色を黒くにじませない。 */
    std::array<std::uint8_t,36> pixels{};
    pixels[0]=20; pixels[1]=250; pixels[2]=255;
    pixels[32]=240; pixels[33]=120; pixels[34]=60; pixels[35]=255;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=3; desc.Height=3; desc.MipLevels=1; desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT; desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{}; data.pSysMem=pixels.data(); data.SysMemPitch=12;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> original;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> source;
    assert(SUCCEEDED(device->CreateTexture2D(&desc,&data,original.GetAddressOf())));
    assert(SUCCEEDED(device->CreateShaderResourceView(original.Get(),nullptr,source.GetAddressOf())));
    UiSoftTexture soft;
    assert(soft.Initialize(device.Get(),context.Get(),source.Get()));
    assert(soft.MaxLevel()==1 && soft.Get(0)==source.Get());
    assert(soft.Get(100)==soft.Get(1) && soft.Get(-1)==source.Get());
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    soft.Get(1)->GetResource(resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> reduced;
    assert(SUCCEEDED(resource.As(&reduced)));
    reduced->GetDesc(&desc);
    assert(desc.Width==1 && desc.Height==1);
    desc.BindFlags=0; desc.Usage=D3D11_USAGE_STAGING; desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> readback;
    assert(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,readback.GetAddressOf())));
    context->CopyResource(readback.Get(),reduced.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    assert(SUCCEEDED(context->Map(readback.Get(),0,D3D11_MAP_READ,0,&map)));
    const auto* p=static_cast<const std::uint8_t*>(map.pData);
    assert(p[0]==240 && p[1]==120 && p[2]==60 && p[3]==28);
    context->Unmap(readback.Get(),0);
    /** @details （詳細）平滑化を準備できない場合も元画像を保持し、欠落素材は安全に空として扱う。 */
    assert(!soft.Initialize(nullptr,nullptr,source.Get()));
    assert(soft.MaxLevel()==0 && soft.Get(5)==source.Get());
    assert(!soft.Initialize(device.Get(),context.Get(),nullptr) && soft.Get(0)==nullptr);
    std::cout<<"UI soft texture tests passed: alpha-correct filtering, odd edges, source fallback.\n";
}
