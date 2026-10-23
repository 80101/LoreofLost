#include "DebugUI.h"
#include "renderer.h"

namespace {
    template <typename Character>
    const char* UiUtf8(const Character* text) noexcept
    {
        return reinterpret_cast<const char*>(text);
    }
}

std::vector<std::function<void(void)>> DebugUI::m_debugfunction;
std::vector<std::function<void(void)>> DebugUI::m_hudFunctions;

void DebugUI::RegisterHUD(std::function<void(void)> draw)
{
    m_hudFunctions.push_back(std::move(draw));
}

void DebugUI::Init(ID3D11Device* device, ID3D11DeviceContext* context) 
{

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io = ImGui::GetIO();

    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    ImFontConfig fontConfig;
    fontConfig.OversampleH = 2;
    fontConfig.OversampleV = 1;
    ImFont* japaneseFont = io.Fonts->AddFontFromFileTTF(
        "assets/font/beaufortforlolja-bold.ttf",
        18.0f,
        &fontConfig,
        io.Fonts->GetGlyphRangesJapanese());
    if (!japaneseFont)
    {
        japaneseFont = io.Fonts->AddFontFromFileTTF(
            "C:\\Windows\\Fonts\\meiryo.ttc",
            18.0f,
            &fontConfig,
            io.Fonts->GetGlyphRangesJapanese());
    }
    io.FontDefault = japaneseFont ? japaneseFont : io.Fonts->AddFontDefault();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(Application::GetWindow());
    ImGui_ImplDX11_Init(device, context);
}

void DebugUI::DisposeUI() {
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
}

void DebugUI::Render() {
    // ImGuiの新しいフレームを開始
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // Gameplay HUD remains visible independently of the tuning window.
    for (auto& draw : m_hudFunctions)
    {
        draw();
    }

    // ウィンドウとデバッグ情報の描画
    ImGui::Begin(UiUtf8(u8"対戦調整###Prototype Match Controls"));
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
        !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
    {
        ImGui::SetWindowFocus();
    }
    ImGuiIO& io = ImGui::GetIO();
    ImGui::Text(UiUtf8(u8"平均 %.3f ms/フレーム (%.1f FPS)"), 1000.0f / io.Framerate, io.Framerate);

    ImGui::Separator();

    // 登録されたデバッグ項目を1つのウィンドウ内に表示
    if (ImGui::CollapsingHeader(UiUtf8(u8"対戦設定###Match Tuning")))
    {
        for (auto& f : m_debugfunction)
        {
            f();
        }
    }

    ImGui::End();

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

        // ゲーム画面のレンダーターゲットに戻す
        Renderer::SetBackBuffer();
    }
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
