/** @file
 * @brief （概要）描画・入力・音声・シーンの初期化とフレーム更新を接続し、Presentとフレーム時間を管理する。
 */
#include "ui/UiRuntime.h"
#include "ui/CursorController.h"
#include "Application.h"
#include "diagnostics/DeveloperUi.h"
#include	<cstdint>
#include	"system/rendering/Renderer.h"
#include    "system/input/CDirectInput.h"
#include	"system/scene/SceneManager.h"
#include	"system/core/FrameLimiter.h"
#include	"system/input/InputManager.h"
#include "system/rendering/PlaneDrawer.h"
#include "system/rendering/SphereDrawer.h"
#include "system/resources/SharedCharacterAssets.h"
#include <chrono>
#include <algorithm>

namespace
{
    using FrameClock=std::chrono::steady_clock;
    DeveloperUi::FrameTiming g_frameTiming; ///< @brief （概要）次フレーム開始時に全体時間を確定する計測値。
    /** @brief （概要）2時刻の差を小数ミリ秒で取得する。 */
    double ElapsedMs(FrameClock::time_point from,FrameClock::time_point to)
    { return std::chrono::duration<double,std::milli>(to-from).count(); }
}

/** @brief （概要）ゲームで共有する描画・入力・UIと開始シーンを初期化する。 */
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
	UiRuntime::Init(Renderer::GetDevice(), Renderer::GetDeviceContext());

	// シーンマネージャの初期化
	SceneManager::Init();

	//　シーン選択
	SceneManager::SetCurrentScene("TitleScene");

	/** @details （詳細）カーソルの表示と制限は、設定画面との前後関係を管理する処理へまとめる。 */
	CursorController::UpdateCursorMode();

}

/** @brief （概要）入力を取得し、安全な境界でシーン変更を適用してからシーンを更新する。
 * @param deltatime （引数）前回からの経過時間（マイクロ秒）。シーン側で必要な秒へ換算する。 */
void gameupdate(uint64_t deltatime)
{
	CInputManager::GetInstance().Update();

	if (CInputManager::GetInstance().IsKeyTriggered(DIK_ESCAPE) &&
		(!SceneManager::GetCurrentScene() || !SceneManager::GetCurrentScene()->UsesGameMenu()))
	{
		CursorController::ToggleCursorRelease();
	}
	CursorController::UpdateCursorMode();

	SceneManager::ApplySceneChange();

	// シーンマネージャの更新
	SceneManager::Update(deltatime);

	// SceneのUpdateが完全に終わってから切り替える
	SceneManager::ApplySceneChange();
}

/** @brief （概要）シーン・UI・カーソルを描き、Present完了をシーンへ通知する。
 * @param deltatime （引数）今回の経過時間（マイクロ秒）。 */
void gamedraw(uint64_t deltatime) 
{
    const auto drawStart=FrameClock::now();
	// レンダリング前処理
	Renderer::Begin();

	// シーンマネージャの描画
	SceneManager::Draw(deltatime);

	// デバッグUIの描画
	UiRuntime::Render();

	// マウスカーソル描画
	MouseCursor* mouseCursor = SceneManager::GetMouseCursor();

	if (mouseCursor && CursorController::IsGameMouseActive() && !CursorController::AreCursorsHidden())
	{
		mouseCursor->draw(deltatime);
	}

	// レンダリング後処理
	const auto presentStart=FrameClock::now();
	g_frameTiming.drawMs=ElapsedMs(drawStart,presentStart);
	Renderer::End();
	g_frameTiming.presentMs=ElapsedMs(presentStart,FrameClock::now());
	/** @details （詳細）暗転待ちとカーソル切り替えは、描画命令ではなくPresent完了後に進める。 */
	SceneManager::OnFramePresented();
}

/** @brief （概要）シーンと共有モデルを解放してから描画装置を終了する。 */
void gamedispose() 
{
	// デバッグUIの終了処理
	UiRuntime::DisposeUI();

	// シーンマネージャの終了処理
	SceneManager::Dispose();
	/** @details （詳細）シーンの参照を解除してから、描画装置より先に共有モデルとモーションを解放する。 */
	SharedCharacterAssets::Release();

	// レンダラの終了処理
	Renderer::Dispose();

}

/** @brief （概要）実経過時間を測り、入力・更新・描画・Present・任意のソフト待機を1回進める。 */
void gameloop()
{
	const auto frameStart=FrameClock::now();
	static FrameClock::time_point previousStart;
	static bool hasPrevious=false;
	/** @details （詳細）待機とWindowsメッセージ処理まで含めるため、前フレームを次の開始時に記録する。
	 * 各処理時間と全体時間は同じフレームに対応させ、初回の未成立な間隔は集計しない。 */
	if(hasPrevious)
	{
		g_frameTiming.frameMs=ElapsedMs(previousStart,frameStart);
		g_frameTiming.otherMs=(std::max)(0.0,g_frameTiming.frameMs-g_frameTiming.updateMs-
			g_frameTiming.drawMs-g_frameTiming.presentMs-g_frameTiming.limitWaitMs);
		DeveloperUi::RecordFrameTiming(g_frameTiming);
	}
	previousStart=frameStart;
	hasPrevious=true;
	/** @details （詳細）フレーム途中のImGui操作では待機状態を変えず、次フレームから適用する。 */
	g_frameTiming.limitEnabled=DeveloperUi::IsFrameLimitEnabled();
	uint64_t delta_time = 0;

	// フレームの待ち時間を計算する
	static FPS fpsrate(65);

	// 前回実行されてからの経過時間を計算する
	delta_time = fpsrate.BeginFrame();

	// 更新処理、描画処理を呼び出す
	const auto updateStart=FrameClock::now();
	gameupdate(delta_time);
	g_frameTiming.updateMs=ElapsedMs(updateStart,FrameClock::now());
	gamedraw(delta_time);

	// 規定時間までWAIT
	const auto waiting=fpsrate.EndFrame(g_frameTiming.limitEnabled);
	g_frameTiming.limitWaitMs=waiting.actualMs;
	g_frameTiming.limitPlannedMs=waiting.plannedMs;
	g_frameTiming.limitOvershootMs=waiting.overshootMs;

}
