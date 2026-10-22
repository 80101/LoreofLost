#include	<cstdint>
#include	"system/renderer.h"
#include    "system/DebugUI.h"
#include    "system/CDirectInput.h"
#include	"system/scenemanager.h"
#include	"fpscontrol.h"
#include	"system/Inputmanager.h"
#include "system/PlaneDrawer.h"
#include "system/SphereDrawer.h"

void gameinit() 
{
	// レンダラの初期化    
	Renderer::Init();

	// DirectInputの初期化
	CDirectInput::GetInstance().Init(Application::GetHInstance(), 
		Application::GetWindow(),
		Application::GetWidth(),
		Application::GetHeight());

	// Plane描画用リソースの初期化
	PlaneDrawerInit();

	// Sphere描画用リソースの初期化
	SphereDrawerInit();

	// デバッグUIの初期化
	DebugUI::Init(Renderer::GetDevice(), Renderer::GetDeviceContext());

	// シーンマネージャの初期化
	SceneManager::Init();

	//　シーン選択
	SceneManager::SetCurrentScene("TitleScene");

	// カーソルをウィンドウの中に閉じ込める
	CDirectInput::GetInstance().ClipCursorToWindow();

	// Windowsカーソルを非表示
	ShowCursor(FALSE);

}

void gameupdate(uint64_t deltatime)
{
	CInputManager::GetInstance().Update();

	if (CInputManager::GetInstance().IsKeyTriggered(DIK_ESCAPE))
	{
		auto& input = CDirectInput::GetInstance();

		if (input.IsCursorLocked())
		{
			input.ReleaseCursor();
			// Windowsカーソルを表示
			ShowCursor(TRUE);
		}
		else
		{
			input.ClipCursorToWindow();
			// Windowsカーソルを表示
			ShowCursor(FALSE);
		}
	}

	SceneManager::ApplySceneChange();

	if (DebugUI::IsInputCaptured())
	{
		return;
	}


	// シーンマネージャの更新
	SceneManager::Update(deltatime);

	// SceneのUpdateが完全に終わってから切り替える
	SceneManager::ApplySceneChange();
}

void gamedraw(uint64_t deltatime) 
{
	// レンダリング前処理
	Renderer::Begin();

	// シーンマネージャの描画
	SceneManager::Draw(deltatime);

	// デバッグUIの描画
	DebugUI::Render();

	// マウスカーソル描画
	MouseCursor* mouseCursor = SceneManager::GetMouseCursor();

	if (mouseCursor)
	{
		mouseCursor->draw(deltatime);
	}

	// レンダリング後処理
	Renderer::End();
}

void gamedispose() 
{
	// ウィンドウに閉じ込めたカーソルの解放
	CDirectInput::GetInstance().ReleaseCursor();

	// Windowsカーソルを表示
	ShowCursor(TRUE);

	// デバッグUIの終了処理
	DebugUI::DisposeUI();

	// シーンマネージャの終了処理
	SceneManager::Dispose();

	// レンダラの終了処理
	Renderer::Dispose();

}

void gameloop()
{
	uint64_t delta_time = 0;

	// フレームの待ち時間を計算する
	static FPS fpsrate(65);

	// 前回実行されてからの経過時間を計算する
	delta_time = fpsrate.BeginFrame();

	// 更新処理、描画処理を呼び出す
	gameupdate(delta_time);
	gamedraw(delta_time);

	// 規定時間までWAIT
	fpsrate.EndFrame();

}