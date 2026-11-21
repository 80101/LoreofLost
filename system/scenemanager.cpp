#include	"scenemanager.h"
#include	"SceneClassFactory.h"
#include "MenuAudio.h"
#include "BgmManager.h"
#include "RuntimePaths.h"
#include <fstream>

std::unique_ptr<MouseCursor> SceneManager::m_mouseCursor;

SceneManager::PracticeSession& SceneManager::Practice(){
    static PracticeSession value=[](){PracticeSession loaded;int version=0,offered=0;
        std::ifstream in(RuntimePaths::Settings("battle_practice_settings.txt"));
        if(in>>version>>offered && version==1)loaded.offered=offered==1;
        return loaded;}();
    return value;
}
void SceneManager::MarkPracticeOffered(){
    Practice().offered=true;
    const auto path=RuntimePaths::Settings("battle_practice_settings.txt");
    std::ofstream out(RuntimePaths::TemporarySettings(path));out<<"1 1\n";
    RuntimePaths::CommitSettings(out,path);
}

// 登録されているシーンを全て破棄する
void SceneManager::Dispose() 
{
	// 現在のシーンを終了
	if (m_currentScene)
	{
		m_currentScene->dispose();
		m_currentScene.reset();
	}
	/** @details （詳細）対戦中に終了する場合も、保持したフィールドを描画装置より先に解放する。 */
	if (m_suspendedField)
	{
		m_suspendedField->dispose();
		m_suspendedField.reset();
	}

    // マウスカーソル終了
    if (m_mouseCursor)
    {
        m_mouseCursor->dispose();
        m_mouseCursor.reset();
    }

	m_currentSceneName.clear();
	/** @details （詳細）シーンをすべて破棄してから共通メニュー音を終了する。通常の遷移では終了しない。 */
	MenuAudio::Shutdown();
	BgmManager::Shutdown();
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

    /** @details （詳細）四曲のPCMは保持し、遷移先に応じてBGMの場面だけ変更する。リザルト曲は初回の画面提示から開始する。 */
    BgmManager::SetPhase(m_nextSceneName=="TitleScene" ? BgmState::Phase::Menu : BgmState::Phase::Silent);
    /** @details （詳細）前のシーンの攻撃待ちやホバー表示を、遷移先に持ち越さない。 */
    if (m_mouseCursor) m_mouseCursor->SetCursorType(MouseCursor::CursorType::Normal);

    /** @details （詳細）遭遇による探索から対戦への移動だけ、探索シーンを破棄せず保管する。 */
    const bool suspendField = m_currentScene && m_currentSceneName == "FieldScene" &&
        m_nextSceneName == "BattleScene" && Campaign().encounterPending;
    const bool resumeField = m_currentSceneName == "BattleScene" &&
        m_nextSceneName == "FieldScene" && m_suspendedField != nullptr;
    if (suspendField)
    {
        m_currentScene->OnSuspend();
        m_suspendedField = std::move(m_currentScene);
    }
    else if (m_currentScene)
    {
        m_currentScene->dispose();
        m_currentScene.reset();
    }

    /** @details （詳細）対戦から戻る以外の遷移では、古いフィールドを残さない。 */
    if (!suspendField && !resumeField && m_suspendedField)
    {
        m_suspendedField->dispose();
        m_suspendedField.reset();
    }

    // シーン名変更
    m_currentSceneName = m_nextSceneName;
    m_nextSceneName.clear();
    m_sceneChangeRequested = false;

    // 新しいシーン生成
    MenuAudio::ResetInput();
    if (resumeField)
    {
        m_currentScene = std::move(m_suspendedField);
        m_currentScene->OnResume();
        return;
    }
    m_currentScene = SceneClassFactory::getInstance().create(m_currentSceneName);

    if (m_currentScene)
    {
        m_currentScene->init();
        // ゲーム全体で共有するマウスカーソルを渡す
        m_currentScene->SetMouseCursor(m_mouseCursor.get());
    }
}

void SceneManager::Init()
{
	MenuAudio::Initialize();
	BgmManager::Initialize();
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
    /** @details （詳細）シーンが確定した抽選・秒読み・決着状態を、そのフレームで音量に反映する。 */
    BgmManager::Update(static_cast<double>(deltatime)/1000000.0);
}

/** @brief （概要）描画処理の呼び出しと、実際の画面提示を区別する。 */
void SceneManager::OnFramePresented()
{
    if (m_currentScene) m_currentScene->OnFramePresented();
}

MouseCursor* SceneManager::GetMouseCursor()
{
    return m_mouseCursor.get();
}
