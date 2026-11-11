#include "TitleScene.h"
#include "../system/scenemanager.h"
#include "../system/Inputmanager.h"
#include "../Application.h"

void TitleScene::init()
{
    // 画面全体にタイトル画像を表示
    m_titleSprite = std::make_unique<CSprite>(
        static_cast<int>(Application::GetWidth()),
        static_cast<int>(Application::GetHeight()),
        "assets/texture/Title.png",
        std::array<Vector2, 4>{
        Vector2(0.0f, 0.0f),
            Vector2(1.0f, 0.0f),
            Vector2(0.0f, 1.0f),
            Vector2(1.0f, 1.0f)
    }
    );
}

void TitleScene::update(uint64_t deltatime)
{
    auto& input = CInputManager::GetInstance();

    // Enterキーでゲーム開始
    if (input.IsKeyTriggered(DIK_RETURN))
    {
        /** @details （詳細）タイトルからの開始は前回の探索状態を引き継がない。 */
        SceneManager::Campaign() = FieldCampaignState{};
        SceneManager::SetCurrentScene("FieldScene");
    }
}

void TitleScene::draw(uint64_t deltatime)
{
    if (!m_titleSprite)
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

    m_titleSprite->Draw(world);
}

void TitleScene::dispose()
{
}

REGISTER_CLASS(TitleScene)
