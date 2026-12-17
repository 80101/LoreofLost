/** @file
 * @brief （概要）キャラクター照明の設定・定数配置とシェーダーを検証するテスト。
 */
#include "../system/rendering/CharacterLighting.h"
#include "../system/rendering/Renderer.h"
#include <d3dcompiler.h>
#include <d3d11shader.h>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

/** @details （詳細）CPUテストではGPUを初期化しない。装置はnullとし、誤って描画関数を呼んだら失敗させる。 */
ComPtr<ID3D11Device> Renderer::m_Device;
ComPtr<ID3D11DeviceContext> Renderer::m_DeviceContext;
void CShader::Create(std::string,std::string,std::string){assert(false);}
void CShader::SetGPU(){assert(false);}

/** @brief （概要）ゲーム・描画装置なしで照明方向・設定の制限・シェーダーとCPUの定数配置を検証する。 */
int main(){
    CharacterLighting unavailable;assert(!unavailable.Init()&&!unavailable.Bind());unavailable.Unbind();
    using Settings=CharacterLighting::Settings;
    const auto checkClose=[](float a,float b){assert(std::abs(a-b)<.0001f);};
    Settings s;s.fillAzimuth=0;s.fillElevation=0;s.backAzimuth=180;s.backElevation=0;
    auto data=CharacterLighting::MakeConstants(s,{0,-2,0},{0,400,-250},{0,0,0});
    checkClose(data.keyDirection.y,-1);checkClose(data.fillDirection.z,1);checkClose(data.backDirection.z,-1);
    s.fillAzimuth=90;data=CharacterLighting::MakeConstants(s,{0,0,0},{0,400,-250},{0,0,0});
    checkClose(data.fillDirection.x,-1);checkClose(data.keyDirection.y,-1);
    s.fillAzimuth=0;data=CharacterLighting::MakeConstants(s,{0,-1,0},{250,400,0},{0,0,0});
    checkClose(data.fillDirection.x,-1);
    s.fillIntensity=0;data=CharacterLighting::MakeConstants(s,{0,-1,0},{0,1,0},{0,0,0});
    checkClose(data.fillColor.x,0);checkClose(data.fillColor.y,0);checkClose(data.fillColor.z,0);
    s.keyIntensity=std::numeric_limits<float>::quiet_NaN();s.backIntensity=99;s.fillElevation=-999;s.ambientColor[0]=-1;
    s.Sanitize();checkClose(s.keyIntensity,Settings{}.keyIntensity);checkClose(s.backIntensity,2);checkClose(s.fillElevation,-80);checkClose(s.ambientColor[0],0);
    const auto compile=[](const wchar_t* path,const char* profile){
        ComPtr<ID3DBlob> code,error;
        const auto hr=D3DCompileFromFile(path,nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,"main",profile,
            D3DCOMPILE_ENABLE_STRICTNESS,0,code.GetAddressOf(),error.GetAddressOf());
        if(error)std::cerr<<static_cast<const char*>(error->GetBufferPointer());assert(SUCCEEDED(hr));return code;
    };
    auto vs=compile(L"shader/characterLightingVS.hlsl","vs_5_0");
    auto ps=compile(L"shader/characterLightingPS.hlsl","ps_5_0");
    ComPtr<ID3D11ShaderReflection> reflection;
    assert(SUCCEEDED(D3DReflect(ps->GetBufferPointer(),ps->GetBufferSize(),__uuidof(ID3D11ShaderReflection),
        reinterpret_cast<void**>(reflection.GetAddressOf()))));
    auto* buffer=reflection->GetConstantBufferByName("CharacterLightingBuffer");D3D11_SHADER_BUFFER_DESC desc{};
    assert(SUCCEEDED(buffer->GetDesc(&desc))&&desc.Size==sizeof(CharacterLighting::Constants)&&desc.Variables==7);
    const char* names[]={"KeyDirection","KeyColor","FillDirection","FillColor","BackDirection","BackColor","AmbientColor"};
    for(UINT i=0;i<7;++i){D3D11_SHADER_VARIABLE_DESC variable{};
        assert(SUCCEEDED(buffer->GetVariableByName(names[i])->GetDesc(&variable))&&variable.StartOffset==16*i&&variable.Size==16);}
    D3D11_SHADER_INPUT_BIND_DESC binding{};
    assert(SUCCEEDED(reflection->GetResourceBindingDescByName("CharacterLightingBuffer",&binding))&&binding.BindPoint==10);
    std::cout<<"PASS: camera-relative fill/back, key direction normalization, zero intensity, invalid settings, VS/PS compilation and b10 CPU/HLSL layout. No GPU/game launched.\n";
}

