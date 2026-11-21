/** @file
 * @brief （概要）本番HUDと開発画面の描画フレーム、コールバックとImGui基盤の寿命。
 */
#include "UiRuntime.h"
#include "CursorController.h"
#include "../diagnostics/DeveloperUi.h"
#include "../system/rendering/Renderer.h"
#include "../system/platform/RuntimePaths.h"
#include "../system/imgui/imgui.h"
#include "../system/imgui/imgui_impl_dx11.h"
#include "../system/imgui/imgui_impl_win32.h"
#include "../Application.h"
#include <vector>
#include <utility>
namespace {std::vector<std::function<void(void)>> g_hudFunctions;}
void UiRuntime::Init(ID3D11Device* device, ID3D11DeviceContext* context) 
{

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    DeveloperUi::Initialize();
    CursorController::Initialize();
    ImGuiIO& io = ImGui::GetIO();
    static std::string iniPath;
    const auto iniUtf8 = RuntimePaths::Settings("imgui.ini").u8string();
    iniPath.assign(reinterpret_cast<const char*>(iniUtf8.data()), iniUtf8.size());
    io.IniFilename = iniPath.c_str();

    /** @details （詳細）Releaseでは調整窓と独立ウィンドウを作らず、ゲーム内HUDだけを描画する。 */
#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
#endif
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


void UiRuntime::RegisterHUD(std::function<void(void)> draw){g_hudFunctions.push_back(std::move(draw));}
void UiRuntime::ClearSceneCallbacks()
{
    /// @details （詳細）旧順序のまま開発登録、本番登録、見出しを解除する。
    DeveloperUi::ClearCallbacks();
    g_hudFunctions.clear();
    DeveloperUi::SetFieldSettings(false);
}
void UiRuntime::BringGameToFront()
{
    CursorController::SetManualRelease(false);
    DeveloperUi::RequestGameFront();
}
void UiRuntime::SetTitleScreen(bool title)
{
    CursorController::SetTitleMode(title);
    /// @details （詳細）UI破棄後のシーン終了から呼ばれても、OSカーソルの解放を取り消さない。
    if(!ImGui::GetCurrentContext())
    {
        CursorController::SetManualRelease(true);
        DeveloperUi::CancelFrontRequest();
        CursorController::UpdateCursorMode();
        return;
    }
    DeveloperUi::RequestGameFront();
    CursorController::UpdateCursorMode();
}
void UiRuntime::DisposeUI()
{
    CursorController::Shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}
/** @brief （概要）描画基盤の全体順序を維持し、本番HUDをReleaseでも実行する。 */
void UiRuntime::Render()
{
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    ImGuiIO& io=ImGui::GetIO();
    /// @details （詳細）F1入力→本番HUD→開発画面の順序を維持する。
    DeveloperUi::BeginFrame(CursorController::IsTitleScreen());
    for(auto& draw:g_hudFunctions)draw();
    DeveloperUi::DrawSettings(CursorController::IsTitleScreen());
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        DeveloperUi::ApplyFrontRequest(CursorController::IsTitleScreen());
        Renderer::SetBackBuffer();
    }
    CursorController::UpdateCursorMode();
}
bool UiRuntime::WantCaptureMouse()
{
    return ImGui::GetIO().WantCaptureMouse;
}

bool UiRuntime::WantCaptureKeyboard()
{
    return ImGui::GetIO().WantCaptureKeyboard;
}

bool UiRuntime::IsInputCaptured()
{
    ImGuiIO& io = ImGui::GetIO();
    return io.WantCaptureMouse || io.WantCaptureKeyboard;
}
