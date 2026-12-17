/** @file
 * @brief （概要）キャラクター専用の主光・補助光・背面光・環境光を生成し、既存の地形照明と分けてGPUへ渡す。
 */
#include "CharacterLighting.h"
#include "Renderer.h"
#include <algorithm>
#include <cmath>

void CharacterLighting::Settings::Sanitize(){
    const Settings defaults;
    const auto clamp=[](float value,float fallback,float low,float high){return std::isfinite(value)?std::clamp(value,low,high):fallback;};
    for(int i=0;i<3;++i){
        keyColor[i]=clamp(keyColor[i],defaults.keyColor[i],0,1);fillColor[i]=clamp(fillColor[i],defaults.fillColor[i],0,1);
        backColor[i]=clamp(backColor[i],defaults.backColor[i],0,1);ambientColor[i]=clamp(ambientColor[i],defaults.ambientColor[i],0,1);
    }
    /** @details （詳細）主光3、補助光・背面光2、環境光1は編集用の強度上限。方位±180は度、高さ-80～89度は上下の極端な方向を制限する調整範囲。RGBは0～1。 */
    keyIntensity=clamp(keyIntensity,defaults.keyIntensity,0,3);fillIntensity=clamp(fillIntensity,defaults.fillIntensity,0,2);
    backIntensity=clamp(backIntensity,defaults.backIntensity,0,2);ambientIntensity=clamp(ambientIntensity,defaults.ambientIntensity,0,1);
    fillAzimuth=clamp(fillAzimuth,defaults.fillAzimuth,-180,180);backAzimuth=clamp(backAzimuth,defaults.backAzimuth,-180,180);
    fillElevation=clamp(fillElevation,defaults.fillElevation,-80,89);backElevation=clamp(backElevation,defaults.backElevation,-80,89);
}

CharacterLighting::Constants CharacterLighting::MakeConstants(Settings settings,Vector3 key,Vector3 camera,Vector3 lookAt){
    settings.Sanitize();
    /** @details （詳細）0.000001はベクトルの長さの二乗に対する退化判定。ゼロに近い向きを正規化せず、主光は下向き、水平カメラ向きは-Zへ代替する。 */
    if(key.LengthSquared()<.000001f)key=Vector3(0,-1,0);else key.Normalize();
    Vector3 front=camera-lookAt;front.y=0;
    if(front.LengthSquared()<.000001f)front=Vector3(0,0,-1);else front.Normalize();
    const Vector3 right(-front.z,0,front.x);
    const auto direction=[&](float azimuth,float elevation){
        const float a=DirectX::XMConvertToRadians(azimuth),e=DirectX::XMConvertToRadians(elevation);
        const Vector3 source=(front*std::cos(a)+right*std::sin(a))*std::cos(e)+Vector3(0,1,0)*std::sin(e);
        return Vector4(-source.x,-source.y,-source.z,0);
    };
    const auto color=[](const std::array<float,3>& rgb,float intensity){return Vector4(rgb[0]*intensity,rgb[1]*intensity,rgb[2]*intensity,0);};
    return {Vector4(key.x,key.y,key.z,0),color(settings.keyColor,settings.keyIntensity),
        direction(settings.fillAzimuth,settings.fillElevation),color(settings.fillColor,settings.fillIntensity),
        direction(settings.backAzimuth,settings.backElevation),color(settings.backColor,settings.backIntensity),
        color(settings.ambientColor,settings.ambientIntensity)};
}

bool CharacterLighting::Init(){
    auto* device=Renderer::GetDevice();if(!device)return false;
    D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(Constants);desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if(FAILED(device->CreateBuffer(&desc,nullptr,m_buffer.ReleaseAndGetAddressOf())))return false;
    m_shader.Create("shader/characterLightingVS.hlsl","shader/characterLightingPS.hlsl");
    m_ready=m_shader.IsReady();return m_ready;
}

void CharacterLighting::Update(const Settings& settings,Vector3 key,Vector3 camera,Vector3 lookAt){
    m_enabled=settings.enabled;if(!m_ready||!m_enabled)return;
    const auto data=MakeConstants(settings,key,camera,lookAt);
    Renderer::GetDeviceContext()->UpdateSubresource(m_buffer.Get(),0,nullptr,&data,0,0);
}

bool CharacterLighting::Bind(){
    if(!m_ready||!m_enabled)return false;
    auto* context=Renderer::GetDeviceContext();
    /** @details （詳細）10は人物専用照明の定数バッファースロットb10、1は渡すバッファー数。HLSLのregister番号と一致させ、他の描画の定数を上書きしない。 */
    if(!m_bound){context->PSGetConstantBuffers(10,1,m_previous.ReleaseAndGetAddressOf());m_bound=true;}
    context->PSSetConstantBuffers(10,1,m_buffer.GetAddressOf());m_shader.SetGPU();return true;
}

void CharacterLighting::Unbind(){
    if(!m_bound)return;
    ID3D11Buffer* previous=m_previous.Get();Renderer::GetDeviceContext()->PSSetConstantBuffers(10,1,&previous);
    m_previous.Reset();m_bound=false;
}
