/** @file
 * @brief （概要）ゲーム窓・メニュー・演出の状態に応じたOSカーソル表示とクリッピング。
 */
#include "CursorController.h"
#include "../Application.h"
#include "../system/input/CDirectInput.h"
namespace {
    bool g_titleScreen=false;
    bool g_manualCursorRelease = false; ///< @brief （概要）Escapeでゲーム中のカーソルを解放したか。
    bool g_gameMenuOpen=false; ///< @brief （概要）ゲーム内メニューによるカーソル解放。F1の前後関係とは独立する。
    bool g_gameMouseActive = false; ///< @brief （概要）ゲームが前面でマウスを制限しているか。
    bool g_cursorVisibilityKnown = false; ///< @brief （概要）OSカーソルの表示状態を設定済みか。
    bool g_systemCursorVisible = true; ///< @brief （概要）直前に指定したOSカーソルの表示状態。
    bool g_cursorsHidden = false; ///< @brief （概要）決着演出からリザルト提示まで、ゲーム画面内の両カーソルを隠す指定。
}
void CursorController::Initialize(){
    g_manualCursorRelease=false;g_gameMouseActive=false;g_cursorVisibilityKnown=false;g_cursorsHidden=false;
}
void CursorController::Shutdown(){g_cursorsHidden=false;g_manualCursorRelease=true;UpdateCursorMode();}
void CursorController::SetManualRelease(bool released){g_manualCursorRelease=released;}
void CursorController::SetTitleMode(bool title){g_titleScreen=title;g_manualCursorRelease=false;g_gameMenuOpen=false;}
bool CursorController::IsTitleScreen(){return g_titleScreen;}
void CursorController::UpdateCursorMode()
{
    /** @details （詳細）別アプリや設定画面を操作する間は解放し、ゲームへ戻った時だけ制限を復元する。 */
    const HWND gameWindow = Application::GetWindow();
    g_gameMouseActive = !g_titleScreen && !g_manualCursorRelease && !g_gameMenuOpen && GetForegroundWindow() == gameWindow &&
        IsWindow(gameWindow) && !IsIconic(gameWindow);
    auto& input = CDirectInput::GetInstance();
    if (g_gameMouseActive)
        input.ClipCursorToWindow(); // 移動・リサイズ後も現在のクライアント領域を使う。
    else
        input.ReleaseCursor();

    const bool suppressSystem=g_cursorsHidden && GetForegroundWindow()==gameWindow && !IsIconic(gameWindow);
    const bool visible = !g_gameMouseActive && !suppressSystem;
    if (!g_cursorVisibilityKnown || visible != g_systemCursorVisible)
    {
        /** @details （詳細）ShowCursorはカウンタ式なので、切り替え時だけ目的の表示状態まで調整する。 */
        if (visible)
        {
            while (ShowCursor(TRUE) < 0) {}
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
        }
        else
            while (ShowCursor(FALSE) >= 0) {}
        g_systemCursorVisible = visible;
        g_cursorVisibilityKnown = true;
    }
}

void CursorController::ToggleCursorRelease()
{
    g_manualCursorRelease = !g_manualCursorRelease;
    UpdateCursorMode();
}

bool CursorController::IsGameMouseActive() { return g_gameMouseActive; }
void CursorController::SetGameMenuOpen(bool open){g_gameMenuOpen=open;UpdateCursorMode();}

/** @brief （概要）カーソルの種類と独立した非表示指定を反映する。
 * @param hidden （引数）決着演出やリザルトの初回表示待ちでtrue。 */
void CursorController::SetCursorsHidden(bool hidden) {g_cursorsHidden=hidden; UpdateCursorMode();}
bool CursorController::AreCursorsHidden() {return g_cursorsHidden;}

