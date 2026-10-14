#include	"scenemanager.h"
#include	"SceneClassFactory.h"

std::unique_ptr<MouseCursor> SceneManager::m_mouseCursor;

// 登録されているシーンを全て破棄する
void SceneManager::Dispose() 
{
	// 現在のシーンを終了
	if (m_currentScene)
	{
		m_currentScene->dispose();
		m_currentScene.reset();
	}

    // マウスカーソル終了
    if (m_mouseCursor)
    {
        m_mouseCursor->dispose();
        m_mouseCursor.reset();
    }

	m_currentSceneName.clear();
}

void SceneManager::SetCurrentScene(std::string sceneName)
{
    // すぐに切り替えず、次のシーン名だけ記録
    m_nextSceneName = sceneName;
    m_sceneChangeRequested = true;
}

void SceneManager::ApplySceneChange()
{
    if (!m_sceneChangeRequested)
    {
        return;
    }

    // 現在のシーンを終了
    if (m_currentScene)
    {
        m_currentScene->dispose();
        m_currentScene.reset();
    }

    // シーン名変更
    m_currentSceneName = m_nextSceneName;
    m_nextSceneName.clear();
    m_sceneChangeRequested = false;

    // 新しいシーン生成
    m_currentScene =
        SceneClassFactory::getInstance().create(m_currentSceneName);

    if (m_currentScene)
    {
        m_currentScene->init();
        // ゲーム全体で共有するマウスカーソルを渡す
        m_currentScene->SetMouseCursor(m_mouseCursor.get());
    }
}

void SceneManager::Init()
{
    // ゲーム全体で使用するマウスカーソル生成
    m_mouseCursor = std::make_unique<MouseCursor>();
    m_mouseCursor->init();
}

void SceneManager::Draw(uint64_t deltatime)
{
	// 現在のシーンを描画
    if (m_currentScene)
    {
        m_currentScene->draw(deltatime);
    }
}

void SceneManager::Update(uint64_t deltatime)
{
	// 現在のシーンを更新
    if (m_currentScene)
    {
        m_currentScene->update(deltatime);
    }
}

MouseCursor* SceneManager::GetMouseCursor()
{
    return m_mouseCursor.get();
}