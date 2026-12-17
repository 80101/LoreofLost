/** @file
 * @brief （概要）Win32ウィンドウとメッセージ処理を管理し、ゲームの初期化・更新・描画・終了を呼び出す。
 */
#include "system/platform/RuntimePaths.h"
#include "system/scene/SceneManager.h"
//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include <Windows.h>
#include <cstdint>
#include "Application.h"
#include "game.h"
#include "system/imgui/imgui.h"

//-----------------------------------------------------------------------------
// Constant Values.
//-----------------------------------------------------------------------------
constexpr auto ClassName = TEXT("Lore-of-Last");        //!< ウィンドウクラス名.
constexpr auto WindowName = TEXT("Lore-of-Last");        //!< ウィンドウ名.

//-----------------------------------------------------------------------------
// Class Static
//-----------------------------------------------------------------------------
HINSTANCE  Application::m_hInst;        //!< インスタンスハンドルです.
HWND       Application::m_hWnd;         //!< ウィンドウハンドルです.
uint32_t   Application::m_Width;        //!< ウィンドウの横幅です.
uint32_t   Application::m_Height;       //!< ウィンドウの縦幅です.

// ImGuiのWin32プロシージャハンドラ(マウス対応)
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

///////////////////////////////////////////////////////////////////////////////
// Application class
///////////////////////////////////////////////////////////////////////////////

Application::Application(uint32_t width, uint32_t height)
{
    m_Height = height;
    m_Width = width;

    timeBeginPeriod(1);
}

Application::~Application()
{
    timeEndPeriod(1);
}

/**
 * @brief （概要） アプリケーションを実行します.
 * @details （詳細） 初期化に成功した場合、メインループを開始します。
 */
void Application::Run()
{
    if (InitApp())
    {
        MainLoop();
    }

    TermApp();
}

/**
 * @brief （概要） アプリケーションの初期化を行います.
 * @return （戻り値） 初期化が成功した場合にtrueを返します。
 * @details （詳細） ウィンドウの初期化が含まれます。
 */
bool Application::InitApp()
{
    // ウィンドウの初期化.
    if (!InitWnd())
    {
        return false;
    }

    // 正常終了.
    return true;
}

/**
 * @brief （概要） アプリケーションの終了処理を行います.
 * @details （詳細） ウィンドウの終了処理が含まれます。
 */
void Application::TermApp()
{
    // ウィンドウの終了処理.
    TermWnd();
}

/**
 * @brief （概要） ウィンドウを初期化します.
 * @return （戻り値） 初期化に成功した場合にtrueを返します。
 * @details （詳細） ウィンドウクラスの登録とウィンドウの生成を行います。
 */
bool Application::InitWnd()
{
    // インスタンスハンドルを取得.
    auto hInst = GetModuleHandle(nullptr);
    if (hInst == nullptr)
    {
        return false;
    }

    // ウィンドウの設定.
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hIcon = LoadIcon(hInst, IDI_APPLICATION);
    wc.hCursor = LoadCursor(hInst, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = ClassName;
    wc.hIconSm = LoadIcon(hInst, IDI_APPLICATION);

    // ウィンドウの登録.
    if (!RegisterClassEx(&wc))
    {
        return false;
    }

    // インスタンスハンドル設定.
    m_hInst = hInst;

    // ウィンドウのサイズを設定.
    RECT rc = {};
    rc.right = static_cast<LONG>(m_Width);
    rc.bottom = static_cast<LONG>(m_Height);


    // ウィンドウサイズを調整.
    auto style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&rc, style, FALSE);


    // 調整後のウィンドウ全体サイズ
    int windowWidth = rc.right - rc.left;
    int windowHeight = rc.bottom - rc.top;


    // 画面中央に配置
    int x = (GetSystemMetrics(SM_CXSCREEN) - windowWidth) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - windowHeight) / 2;

    // ウィンドウを生成.
    m_hWnd = CreateWindowEx(
        0,
        ClassName,
        WindowName,
        style,
        x,
        y,
        windowWidth,
        windowHeight,
        nullptr,
        nullptr,
        m_hInst,
        nullptr);

    // ウィンドウを表示.
    ShowWindow(m_hWnd, SW_SHOWNORMAL);

    // ウィンドウを更新.
    UpdateWindow(m_hWnd);

    // ウィンドウにフォーカスを設定.
    SetFocus(m_hWnd);

    // 正常終了.
    return true;
}

/**
 * @brief （概要） ウィンドウの終了処理を行います.
 * @details （詳細） ウィンドウクラスの登録解除を行います。
 */
void Application::TermWnd()
{
    // ウィンドウの登録を解除.
    if (m_hInst != nullptr)
    {
        UnregisterClass(ClassName, m_hInst);
    }

    m_hInst = nullptr;
    m_hWnd = nullptr;
}

/**
 * @brief （概要） メインループを実行します.
 * @details （詳細） メッセージを処理します。WM_QUITメッセージを受け取るまで続きます。
 */
void Application::MainLoop()
{
    MSG msg = {};
    unsigned validationFrame = 0;

    gameinit();

    while (WM_QUIT != msg.message)
    {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) == TRUE)
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        else {
            // ゲームループ
            gameloop();
            if (RuntimePaths::smokeTest) {
                ++validationFrame;
                if (validationFrame == 30 || validationFrame == 390)
                    SceneManager::SetCurrentScene("BattleScene");
                if (validationFrame == 360)
                    SceneManager::SetCurrentScene("TitleScene");
                if (validationFrame == 720)
                    PostMessage(m_hWnd, WM_CLOSE, 0, 0);
            }
        }
    }

    gamedispose();

}

/**
 * @brief （概要） ウィンドウプロシージャです.
 * @param hWnd （引数）ウィンドウハンドルです.
 * @param msg （引数）メッセージです.
 * @param wp （引数）WPARAM パラメータです.
 * @param lp （引数）LPARAM パラメータです.
 * @return （戻り値） 処理結果を返します.
 * @details （詳細） ウィンドウのメッセージを処理します。
 */
LRESULT CALLBACK Application::WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wp, lp))
        return true;

    switch (msg)
    {
    case WM_DESTROY:
    {
        PostQuitMessage(0);
    }
    break;

    default:
    { /* DO_NOTHING */ }
    break;
    }

    return DefWindowProc(hWnd, msg, wp, lp);
}
