#include "DebugUI.h"
#include "renderer.h"
#include "RuntimePaths.h"
#include "CDirectInput.h"
#include <algorithm>

namespace {
    template <typename Character>
    const char* UiUtf8(const Character* text) noexcept
    {
        return reinterpret_cast<const char*>(text);
    }
}

std::vector<std::function<void(void)>> DebugUI::m_debugfunction;
std::vector<std::function<void(void)>> DebugUI::m_hudFunctions;
namespace {
    bool g_fieldSettings = false;
    bool g_initialLayout = true; ///< @brief （概要）起動直後だけ配置と前後関係を整える。
    enum class FrontRequest { None, Settings, Game }; ///< @brief （概要）前面へ出すウィンドウの指定。
    FrontRequest g_frontRequest = FrontRequest::Settings; ///< @brief （概要）OSウィンドウ生成後に実行する前後切り替え。
    HWND g_settingsWindow = nullptr; ///< @brief （概要）設定画面の独立したOSウィンドウ。
    ImGuiID g_settingsViewportId = 0; ///< @brief （概要）設定画面だけを識別し、演出用ウィンドウとの取り違えを防ぐ。
    bool g_manualCursorRelease = false; ///< @brief （概要）Escapeでゲーム中のカーソルを解放したか。
    bool g_gameMouseActive = false; ///< @brief （概要）ゲームが前面でマウスを制限しているか。
    bool g_cursorVisibilityKnown = false; ///< @brief （概要）OSカーソルの表示状態を設定済みか。
    bool g_systemCursorVisible = true; ///< @brief （概要）直前に指定したOSカーソルの表示状態。
}

void DebugUI::UpdateCursorMode()
{
    /** @details （詳細）別アプリや設定画面を操作する間は解放し、ゲームへ戻った時だけ制限を復元する。 */
    const HWND gameWindow = Application::GetWindow();
    g_gameMouseActive = !g_manualCursorRelease && GetForegroundWindow() == gameWindow &&
        IsWindow(gameWindow) && !IsIconic(gameWindow);
    auto& input = CDirectInput::GetInstance();
    if (g_gameMouseActive)
        input.ClipCursorToWindow(); // 移動・リサイズ後も現在のクライアント領域を使う。
    else
        input.ReleaseCursor();

    const bool visible = !g_gameMouseActive;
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

void DebugUI::ToggleCursorRelease()
{
    g_manualCursorRelease = !g_manualCursorRelease;
    UpdateCursorMode();
}

bool DebugUI::IsGameMouseActive() { return g_gameMouseActive; }

void DebugUI::SetFieldSettings(bool field) { g_fieldSettings = field; }

void DebugUI::RegisterHUD(std::function<void(void)> draw)
{
    m_hudFunctions.push_back(std::move(draw));
}

void DebugUI::Init(ID3D11Device* device, ID3D11DeviceContext* context) 
{

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    g_initialLayout = true;
    g_frontRequest = FrontRequest::Settings;
    g_settingsWindow = nullptr;
    g_settingsViewportId = 0;
    g_manualCursorRelease = false;
    g_gameMouseActive = false;
    g_cursorVisibilityKnown = false;
    ImGuiIO& io = ImGui::GetIO();
    static std::string iniPath;
    const auto iniUtf8 = RuntimePaths::Settings("imgui.ini").u8string();
    iniPath.assign(reinterpret_cast<const char*>(iniUtf8.data()), iniUtf8.size());
    io.IniFilename = iniPath.c_str();

    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    io.ConfigViewportsNoDefaultParent = true;

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    ImFontConfig fontConfig;
    fontConfig.OversampleH = 2;
    fontConfig.OversampleV = 1;
    ImFont* japaneseFont = io.Fonts->AddFontFromFileTTF(
        "assets/font/NotoSansJP-Regular.otf",
        18.0f,
        &fontConfig,
        io.Fonts->GetGlyphRangesJapanese());

    io.FontDefault = japaneseFont ? japaneseFont : io.Fonts->AddFontDefault();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(Application::GetWindow());
    ImGui_ImplDX11_Init(device, context);
}

void DebugUI::DisposeUI() {
    /** @details （詳細）終了時は設定画面の前後に関係なく、カーソルを表示して移動制限を解除する。 */
    g_manualCursorRelease = true;
    UpdateCursorMode();
    // Cleanup
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

// デバッグ表示関数の登録
void DebugUI::RedistDebugFunction(std::function<void(void)> f) {
    m_debugfunction.push_back(std::move(f));
}

// シーン固有のデバッグ表示を全て解除
void DebugUI::ClearDebugFunctions()
{
    m_debugfunction.clear();
    m_hudFunctions.clear();
    g_fieldSettings = false;
}

void DebugUI::Render() {
    // ImGuiの新しいフレームを開始
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    ImGuiIO& io = ImGui::GetIO();

    /** @details （詳細）表示は続けたまま、現在操作している窓ともう一方の窓の前後を切り替える。 */
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false))
    {
        g_manualCursorRelease = false;
        g_frontRequest = GetForegroundWindow() == g_settingsWindow ? FrontRequest::Game : FrontRequest::Settings;
    }

    // Gameplay HUD remains visible independently of the tuning window.
    for (auto& draw : m_hudFunctions)
    {
        draw();
    }

    {
        /** @details （詳細）ゲームと重なっても別窓を維持し、ゲームの背面にも移せるよう所有関係を外す。 */
        ImGuiWindowClass windowClass;
        windowClass.ParentViewportId = 0;
        windowClass.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge;
        ImGui::SetNextWindowClass(&windowClass);
        /** @details （詳細）初回のみ右上を既定位置とし、保存済みの位置・サイズは上書きしない。 */
        if (g_initialLayout)
        {
            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            const float width = (std::min)(520.0f, (std::max)(1.0f, viewport->WorkSize.x - 32.0f));
            const float height = (std::max)(1.0f, viewport->WorkSize.y - 32.0f);
            ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - width - 16.0f,
                viewport->WorkPos.y + 16.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
            g_initialLayout = false;
        }
        if (g_frontRequest == FrontRequest::Settings)
        {
            ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
            ImGui::SetNextWindowFocus();
        }
    
        // ウィンドウとデバッグ情報の描画
        const bool expanded = ImGui::Begin(UiUtf8(u8"対戦調整 / F1で前後切替###Prototype Match Controls"));
        g_settingsViewportId = ImGui::GetWindowViewport()->ID;
        if (expanded)
        {
            if (ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
                !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
            {
                ImGui::SetWindowFocus();
            }
            ImGui::Text(UiUtf8(u8"平均 %.3f ms/フレーム (%.1f FPS)"), 1000.0f / io.Framerate, io.Framerate);
            if (ImGui::Button(UiUtf8(u8"設定画面の位置・サイズを保存")))
            {
                /** @details （詳細）設定値とは別のimgui.iniへ配置を即時保存し、次回起動時に復元する。 */
                ImGui::SaveIniSettingsToDisk(io.IniFilename);
            }
        
            ImGui::Separator();
        
            /** @details （詳細）シーン別の見出しは文字だけにし、開閉操作なしで設定一覧を表示する。 */
            ImGui::TextUnformatted(g_fieldSettings ? UiUtf8(u8"フィールド設定") : UiUtf8(u8"1対1設定"));
            for (auto& f : m_debugfunction)
            {
                f();
            }
        
        }
    
        ImGui::End();
        // OSウィンドウはUpdatePlatformWindows後に作られるため、識別子を後段へ渡す。
        if (ImGuiViewport* viewport = ImGui::FindViewportByID(g_settingsViewportId))
            g_settingsWindow = static_cast<HWND>(viewport->PlatformHandle);
    }

    // デバッグ関数の実行
    //for (auto& f : m_debugfunction)
    //{
    //    f();
    //}

    // フレームのレンダリングを完了
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();

        /** @details （詳細）生成済みの窓へ一度だけ前面化を適用し、通常のクリック操作と競合させない。 */
        if (g_frontRequest != FrontRequest::None)
        {
            // 初回生成フレームも、設定画面に対応するビューポートからハンドルを取得する。
            if (ImGuiViewport* viewport = ImGui::FindViewportByID(g_settingsViewportId))
                g_settingsWindow = static_cast<HWND>(viewport->PlatformHandle);
            const HWND front = g_frontRequest == FrontRequest::Settings ? g_settingsWindow : Application::GetWindow();
            if (front && IsWindow(front))
            {
                SetWindowPos(front, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                SetForegroundWindow(front);
                SetFocus(front);
                g_frontRequest = FrontRequest::None;
            }
        }

        // ゲーム画面のレンダーターゲットに戻す
        Renderer::SetBackBuffer();
    }
    UpdateCursorMode();
}

bool DebugUI::WantCaptureMouse()
{
    return ImGui::GetIO().WantCaptureMouse;
}

bool DebugUI::WantCaptureKeyboard()
{
    return ImGui::GetIO().WantCaptureKeyboard;
}

bool DebugUI::IsInputCaptured()
{
    ImGuiIO& io = ImGui::GetIO();
    return io.WantCaptureMouse || io.WantCaptureKeyboard;
}
