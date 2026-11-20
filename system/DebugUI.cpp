#include "DebugUI.h"
#include "renderer.h"
#include "RuntimePaths.h"
#include "CDirectInput.h"
#include <algorithm>
#include <array>

namespace {
    using TimingRow=std::array<double,8>;
    std::array<TimingRow,120> g_timingHistory{}; ///< @brief （概要）直近120フレームの値。毎フレームの動的確保を避ける。
    TimingRow g_timingLast{},g_timingSum{},g_timingPeak{};
    size_t g_timingCount=0,g_timingCursor=0;
    bool g_frameLimitEnabled=false; ///< @brief （概要）起動時はOFF。比較用の一時設定で、次フレームから適用する。
    bool g_timingLimitEnabled=false; ///< @brief （概要）現在の集計に対応する制限状態。
    /** @brief （概要）比較時に異なる制限状態やロード時間が集計へ混ざらないよう履歴を空にする。 */
    void ResetFrameTimings()
    {
        g_timingHistory={}; g_timingLast={}; g_timingSum={}; g_timingPeak={};
        g_timingCount=0; g_timingCursor=0;
    }
    template <typename Character>
    const char* UiUtf8(const Character* text) noexcept
    {
        return reinterpret_cast<const char*>(text);
    }
}

void DebugUI::RecordFrameTiming(const FrameTiming& timing)
{
    /** @details （詳細）旧状態で完了した最後のフレームまで記録した後、新状態の最初の計測で履歴を切り替える。 */
    if(timing.limitEnabled!=g_timingLimitEnabled)
    {
        ResetFrameTimings();
        g_timingLimitEnabled=timing.limitEnabled;
    }
    const TimingRow row{timing.updateMs,timing.drawMs,timing.presentMs,timing.limitWaitMs,timing.otherMs,timing.frameMs,
        timing.limitPlannedMs,timing.limitOvershootMs};
    /** @details （詳細）平均は直近120件、最大はリセット以降。ロードの最大値を消して通常時を比較できる。 */
    for(size_t i=0;i<row.size();++i)
    {
        if(g_timingCount==g_timingHistory.size()) g_timingSum[i]-=g_timingHistory[g_timingCursor][i];
        g_timingSum[i]+=row[i];
        g_timingPeak[i]=(std::max)(g_timingPeak[i],row[i]);
    }
    g_timingLast=row;
    g_timingHistory[g_timingCursor]=row;
    g_timingCursor=(g_timingCursor+1)%g_timingHistory.size();
    g_timingCount=(std::min)(g_timingCount+1,g_timingHistory.size());
}

bool DebugUI::IsFrameLimitEnabled()
{
    return g_frameLimitEnabled;
}

std::vector<std::function<void(void)>> DebugUI::m_debugfunction;
std::vector<std::function<void(void)>> DebugUI::m_hudFunctions;
namespace {
    bool g_fieldSettings = false;
    bool g_titleScreen = false; ///< @brief （概要）タイトルのメニュー中は調整窓・ゲーム用カーソル制限を使わない。
    bool g_initialLayout = true; ///< @brief （概要）起動直後だけ配置と前後関係を整える。
    enum class FrontRequest { None, Settings, Game }; ///< @brief （概要）前面へ出すウィンドウの指定。
    FrontRequest g_frontRequest = FrontRequest::Settings; ///< @brief （概要）OSウィンドウ生成後に実行する前後切り替え。
    HWND g_settingsWindow = nullptr; ///< @brief （概要）設定画面の独立したOSウィンドウ。
    ImGuiID g_settingsViewportId = 0; ///< @brief （概要）設定画面だけを識別し、演出用ウィンドウとの取り違えを防ぐ。
    bool g_manualCursorRelease = false; ///< @brief （概要）Escapeでゲーム中のカーソルを解放したか。
    bool g_gameMenuOpen=false; ///< @brief （概要）ゲーム内メニューによるカーソル解放。F1の前後関係とは独立する。
    bool g_gameMouseActive = false; ///< @brief （概要）ゲームが前面でマウスを制限しているか。
    bool g_cursorVisibilityKnown = false; ///< @brief （概要）OSカーソルの表示状態を設定済みか。
    bool g_systemCursorVisible = true; ///< @brief （概要）直前に指定したOSカーソルの表示状態。
    bool g_cursorsHidden = false; ///< @brief （概要）決着演出からリザルト提示まで、ゲーム画面内の両カーソルを隠す指定。
}

void DebugUI::UpdateCursorMode()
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

void DebugUI::ToggleCursorRelease()
{
    g_manualCursorRelease = !g_manualCursorRelease;
    UpdateCursorMode();
}

bool DebugUI::IsGameMouseActive() { return g_gameMouseActive; }
void DebugUI::SetGameMenuOpen(bool open){g_gameMenuOpen=open;UpdateCursorMode();}

/** @brief （概要）カーソルの種類と独立した非表示指定を反映する。
 * @param hidden （引数）決着演出やリザルトの初回表示待ちでtrue。 */
void DebugUI::SetCursorsHidden(bool hidden) {g_cursorsHidden=hidden; UpdateCursorMode();}
bool DebugUI::AreCursorsHidden() {return g_cursorsHidden;}

void DebugUI::SetFieldSettings(bool field) { g_fieldSettings = field; }

/** @brief （概要）画面切り替え時に、設定窓よりゲーム画面を優先して操作できるようにする。 */
void DebugUI::BringGameToFront()
{
    g_manualCursorRelease=false;
    g_frontRequest=FrontRequest::Game;
}

void DebugUI::SetTitleScreen(bool title)
{
    g_titleScreen=title; g_manualCursorRelease=false; g_gameMenuOpen=false;
    /** @details （詳細）終了時はImGuiを先に破棄するため、シーン破棄から呼ばれてもカーソル解放を取り消さない。 */
    if (!ImGui::GetCurrentContext())
    { g_manualCursorRelease=true; g_frontRequest=FrontRequest::None; UpdateCursorMode(); return; }
    /** @details （詳細）起動時に別窓へフォーカスが奪われるのを防ぐ。本編へ進んだ後はF1で従来の調整窓を操作できる。 */
    g_frontRequest=FrontRequest::Game;
    UpdateCursorMode();
}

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
    g_cursorsHidden = false;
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

void DebugUI::DisposeUI() {
    g_cursorsHidden=false;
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
#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
    if (!g_titleScreen && ImGui::IsKeyPressed(ImGuiKey_F1, false))
    {
        g_manualCursorRelease = false;
        g_frontRequest = GetForegroundWindow() == g_settingsWindow ? FrontRequest::Game : FrontRequest::Settings;
    }
#endif

    // Gameplay HUD remains visible independently of the tuning window.
    for (auto& draw : m_hudFunctions)
    {
        draw();
    }

#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
    if (!g_titleScreen)
    {
        /** @details （詳細）ゲームと重なっても別窓を維持し、ゲームの背面にも移せるよう所有関係を外す。 */
        ImGuiWindowClass windowClass;
        windowClass.ParentViewportId = 0;
        /** @details （詳細）設定用のOSウィンドウを新しく表示する際に、ゲームのフォーカスを奪わない。 */
        windowClass.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge | ImGuiViewportFlags_NoFocusOnAppearing;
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
        const bool expanded = ImGui::Begin(UiUtf8(u8"対戦調整 / F1で前後切替###Prototype Match Controls"), nullptr, ImGuiWindowFlags_NoFocusOnAppearing);
        g_settingsViewportId = ImGui::GetWindowViewport()->ID;
        if (expanded)
        {
            if (g_frontRequest != FrontRequest::Game && ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
                !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
            {
                ImGui::SetWindowFocus();
            }
            ImGui::Text(UiUtf8(u8"平均 %.3f ms/フレーム (%.1f FPS)"), 1000.0f / io.Framerate, io.Framerate);
            if(ImGui::CollapsingHeader(UiUtf8(u8"フレーム時間の内訳")))
            {
                ImGui::Checkbox(UiUtf8(u8"ソフト側の65fps制限を有効にする（次フレームから）"),&g_frameLimitEnabled);
                ImGui::Text(UiUtf8(u8"集計中の制限：%s / Present同期：有効のまま"),g_timingLimitEnabled ? "ON" : "OFF");
                ImGui::TextWrapped(UiUtf8(u8"ON/OFF切替後の最初のフレームで集計を自動リセットします。この切替設定は保存せず、次回起動はOFFです。"));
                ImGui::TextWrapped(UiUtf8(u8"前フレームの確定値 / 平均は直近120件 / 最大はリセット以降 / 単位ms"));
                if(g_timingCount && ImGui::BeginTable("FrameTimingTable",4,ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
                {
                    ImGui::TableSetupColumn(UiUtf8(u8"処理"));
                    ImGui::TableSetupColumn(UiUtf8(u8"直近"));
                    ImGui::TableSetupColumn(UiUtf8(u8"平均"));
                    ImGui::TableSetupColumn(UiUtf8(u8"最大"));
                    ImGui::TableHeadersRow();
                    const char* labels[]={UiUtf8(u8"更新"),UiUtf8(u8"描画（CPU側）"),UiUtf8(u8"Present"),
                        UiUtf8(u8"65fps制限の実待機"),UiUtf8(u8"その他"),UiUtf8(u8"実際のフレーム時間"),
                        UiUtf8(u8"待機予定（内訳）"),UiUtf8(u8"待機超過（内訳）")};
                    for(size_t i=0;i<g_timingLast.size();++i)
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(labels[i]);
                        ImGui::TableSetColumnIndex(1); ImGui::Text("%.3f",g_timingLast[i]);
                        ImGui::TableSetColumnIndex(2); ImGui::Text("%.3f",g_timingSum[i]/g_timingCount);
                        ImGui::TableSetColumnIndex(3); ImGui::Text("%.3f",g_timingPeak[i]);
                    }
                    ImGui::EndTable();
                    const double average=g_timingSum[5]/g_timingCount;
                    ImGui::Text(UiUtf8(u8"実測平均 %.2f FPS / 60fpsの目安 16.667ms"),average>0 ? 1000.0/average : 0);
                }
                ImGui::TextWrapped(UiUtf8(u8"描画は命令発行・ImGuiと別窓の表示を含み、メインPresentは除外します。GPU実行時間ではありません。待機予定はsleep直前の残り時間、実待機はsleepの実測、超過は実待機－予定の正の部分です。予定・超過は内訳で、全体時間へ加算しません。制限OFF・待機不要時は全て0です。その他はメッセージ処理・計測など区間外の時間です。最大値は発生フレームが異なるため合算しません。"));
                if(ImGui::Button(UiUtf8(u8"フレーム時間の集計をリセット")))
                {
                    ResetFrameTimings();
                }
            }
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

#endif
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
            const HWND game = Application::GetWindow();
            const bool settingsReady = g_settingsWindow && IsWindow(g_settingsWindow) &&
                g_settingsWindow != game && IsWindowVisible(g_settingsWindow);
            const HWND front = g_frontRequest == FrontRequest::Settings ? g_settingsWindow : game;
            /** @details （詳細）本編では設定窓が表示されるまで要求を保持する。
             * 生成前に要求を消すと、後から表示された設定窓がゲームに重なる場合がある。 */
            if (front && IsWindow(front) && (g_titleScreen || settingsReady))
            {
                if (g_frontRequest == FrontRequest::Game && settingsReady)
                {
                    /** @details （詳細）ゲームを最前面に出すだけでなく、設定窓をその直後に配置する。
                     * 最前面固定にはせず、F1や通常のウィンドウ操作は引き続き使用できる。 */
                    SetWindowPos(g_settingsWindow, game, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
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
