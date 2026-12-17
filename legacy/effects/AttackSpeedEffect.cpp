/** @file
 * @brief （概要）旧攻撃速度効果の表示。現行の成功特典とは別の既存処理として保持する。
 */
#include "AttackSpeedEffect.h"

void AttackSpeedEffect::init()
{
    std::vector<VERTEX_3D> vertices;
    vertices.resize(4);

    // fieldと同じXZ平面
    vertices[0].Position = Vector3(-25, 0, 25);
    vertices[1].Position = Vector3(25, 0, 25);
    vertices[2].Position = Vector3(-25, 0, -25);
    vertices[3].Position = Vector3(25, 0, -25);

    vertices[0].Diffuse = Color(1, 1, 1, 1);
    vertices[1].Diffuse = Color(1, 1, 1, 1);
    vertices[2].Diffuse = Color(1, 1, 1, 1);
    vertices[3].Diffuse = Color(1, 1, 1, 1);

    vertices[0].TexCoord = Vector2(0, 0);
    vertices[1].TexCoord = Vector2(1, 0);
    vertices[2].TexCoord = Vector2(0, 1);
    vertices[3].TexCoord = Vector2(1, 1);

    m_VertexBuffer.Create(vertices);

    std::vector<unsigned int> indices =
    {
        0, 1, 2, 3
    };

    m_IndexBuffer.Create(indices);

    m_Shader.Create(
        "shader/unlitTextureVS.hlsl",
        "shader/unlitTexturePS.hlsl"
    );

    MATERIAL mtrl;

    mtrl.Ambient = Color(0, 0, 0, 0);
    mtrl.Diffuse = Color(1, 1, 1, 0.55f);
    mtrl.Emission = Color(0, 0, 0, 0);
    mtrl.Specular = Color(0, 0, 0, 0);
    mtrl.Shiness = 0;
    mtrl.TextureEnable = TRUE;

    m_Material.Create(mtrl);

    bool sts =
        m_Texture.Load(
            "assets/texture/orange_glow.png"
        );

    assert(sts == true);

    // 初期値設定
    m_lights = { {
      {  0.0f, m_innerOrbitRadius,  1.2f, 0.22f },
      { 60.0f,  m_outerOrbitRadius, -1.8f, 0.28f },
      { 120.0f, m_innerOrbitRadius,  2.2f, 0.20f },
      {180.0f,  m_outerOrbitRadius, -1.1f, 0.25f },
      {240.0f, m_innerOrbitRadius,  1.6f, 0.30f },
      {300.0f,  m_outerOrbitRadius, -2.4f, 0.22f }//,
      //{270.0f, 33.0f,  0.9f, 0.26f },
      //{315.0f, 46.0f, -1.5f, 0.20f }
  } };

    constexpr float DEG_TO_RAD = 3.14159265f / 180.0f;

    for (auto& light : m_lights)
    {
        light.angle *= DEG_TO_RAD;
    }
}

void AttackSpeedEffect::update(float delta)
{
    for (auto& light : m_lights)
    {
        light.angle += light.speed * delta;

        // 角度が大きくなりすぎないようにする
        constexpr float TWO_PI = 6.28318530f;

        if (light.angle >= TWO_PI)
        {
            light.angle -= TWO_PI;
        }
        else if (light.angle < 0.0f)
        {
            light.angle += TWO_PI;
        }
    }
}

void AttackSpeedEffect::draw(Vector3 playerPos, int stack)
{
    // スタック数に応じて透明度を変更
    //float stackRate = static_cast<float>(stack) / 5.0f;
    //float alpha = 0.10f + stackRate * 0.50f;

    float alpha = 1.0f;

    m_Material.SetDiffuse(Color(1, 1, 1, alpha));
    m_Material.Update();

    auto* context = Renderer::GetDeviceContext();

    context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
    );

    m_Shader.SetGPU();
    m_VertexBuffer.SetGPU();
    m_IndexBuffer.SetGPU();
    m_Material.SetGPU();
    m_Texture.SetGPU();

    // スタック数に応じて描画する光の数を決める
    int lightCount = 0;

    if (stack > 0)
    {
        lightCount = 1 + (stack * (LIGHT_COUNT - 1))
            / 5;
    }

    // 必要な数だけ光を描画
    for (int i = 0; i < lightCount; ++i)
    {
        const auto& light = m_lights[i];

        // 公転位置
        float x = playerPos.x
            + cosf(light.angle) * light.radius;

        float z = playerPos.z
            + sinf(light.angle) * light.radius;

        // 光の大きさ
        Matrix4x4 scale = Matrix4x4::CreateScale(
            light.size,
            1.0f,
            light.size
        );

        // 光自体の回転
        Matrix4x4 rotation =
            Matrix4x4::CreateRotationY(light.angle);

        // 公転先へ移動
        Matrix4x4 translation =
            Matrix4x4::CreateTranslation(
                x,
                playerPos.y + 2.0f,
                z
            );

        Matrix4x4 world =
            scale * rotation * translation;

        Renderer::SetWorldMatrix(&world);

        context->DrawIndexed(4, 0, 0);
    }
}

void AttackSpeedEffect::dispose()
{
}
