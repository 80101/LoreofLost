#include "ResultScene.h"
#include "../system/scenemanager.h"
#include "../system/Inputmanager.h"
#include "../Application.h"

void ResultScene::init()
{
    // 画面全体にリザルト画像を表示
    m_resultSprite = std::make_unique<CSprite>(
        static_cast<int>(Application::GetWidth()),
        static_cast<int>(Application::GetHeight()),
        "assets/texture/Result.png",
        std::array<Vector2, 4>{
        Vector2(0.0f, 0.0f),
            Vector2(1.0f, 0.0f),
            Vector2(0.0f, 1.0f),
            Vector2(1.0f, 1.0f)
    }
    );
}

void ResultScene::update(uint64_t deltatime)
{
    auto& input = CInputManager::GetInstance();

    // Enterキーでゲームをもう一度開始
    if (input.IsKeyTriggered(DIK_RETURN))
    {
        SceneManager::Campaign() = FieldCampaignState{};
        SceneManager::SetCurrentScene("FieldScene");
    }

    // Tキーでタイトルへ戻る
    if (input.IsKeyTriggered(DIK_T))
    {
        SceneManager::SetCurrentScene("TitleScene");
    }
}

void ResultScene::draw(uint64_t deltatime)
{
    if (!m_resultSprite)
    {
        return;
    }

    // 画面中央
    Matrix4x4 world =
        Matrix4x4::CreateTranslation(
            Application::GetWidth() * 0.5f,
            Application::GetHeight() * 0.5f,
            0.0f
        );

    m_resultSprite->Draw(world);
}

void ResultScene::dispose()
{
}

REGISTER_CLASS(ResultScene)
