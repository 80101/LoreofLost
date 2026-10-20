#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include "SpacingApp.h"
#include "SpacingSimulation.h"
#include "../system/imgui/imgui.h"
#include "../system/imgui/imgui_impl_win32.h"
#include "../system/imgui/imgui_impl_dx11.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace spacing {
namespace {
constexpr ImU32 Background = IM_COL32(12, 18, 27, 255);
constexpr ImU32 Panel = IM_COL32(20, 29, 40, 255);
constexpr ImU32 Border = IM_COL32(42, 56, 72, 255);
constexpr ImU32 White = IM_COL32(230, 238, 245, 255);
constexpr ImU32 Muted = IM_COL32(136, 155, 175, 255);
constexpr ImU32 Cyan = IM_COL32(87, 225, 207, 255);
constexpr ImU32 Orange = IM_COL32(255, 146, 112, 255);
constexpr ImU32 Gold = IM_COL32(240, 202, 112, 255);
constexpr float Pi = 3.14159265359f;

ID3D11Device* device = nullptr;
ID3D11DeviceContext* context = nullptr;
IDXGISwapChain* swapChain = nullptr;
ID3D11RenderTargetView* renderTarget = nullptr;
UINT resizeWidth = 0, resizeHeight = 0;
bool focused = true;
ImFont* font = nullptr;

ImVec2 Add(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }
ImU32 Alpha(ImU32 c, int a) { return (c & 0x00ffffff) | (static_cast<ImU32>(a) << 24); }
ImVec4 Color(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void Text(ImDrawList* draw, ImVec2 pos, float size, ImU32 color, const char* text) {
    draw->AddText(font, size, pos, color, text);
}
void Centered(ImDrawList* draw, ImVec2 pos, float size, ImU32 color, const char* text) {
    ImVec2 measured = font->CalcTextSizeA(size, FLT_MAX, 0, text);
    Text(draw, {pos.x - measured.x * .5f, pos.y}, size, color, text);
}
void Box(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 color = Panel) {
    draw->AddRectFilled(min, max, color, 12);
    draw->AddRect(min, max, Border, 12);
}
void Bar(ImDrawList* draw, ImVec2 pos, float width, float progress, ImU32 color, float height = 4) {
    draw->AddRectFilled(pos, {pos.x + width, pos.y + height}, IM_COL32(45, 58, 71, 255), height * .5f);
    if (progress > 0)
        draw->AddRectFilled(pos, {pos.x + width * std::clamp(progress, 0.f, 1.f), pos.y + height},
            color, height * .5f);
}
void Dashed(ImDrawList* draw, ImVec2 a, ImVec2 b, ImU32 color) {
    const float dx = b.x - a.x, dy = b.y - a.y;
    float length = std::sqrt(dx * dx + dy * dy);
    if (length < 1) return;
    for (float d = 0; d < length; d += 13) {
        const float end = std::min(d + 6, length);
        draw->AddLine({a.x + dx * d / length, a.y + dy * d / length},
            {a.x + dx * end / length, a.y + dy * end / length}, color, 1.5f);
    }
}
void DashedCircle(ImDrawList* draw, ImVec2 center, float radius, ImU32 color) {
    for (int i = 0; i < 48; ++i) {
        float a = i * 2 * Pi / 48;
        draw->PathArcTo(center, radius, a, a + Pi / 48, 3);
        draw->PathStroke(color, ImDrawFlags_None, 1.5f);
    }
}
void Diamond(ImDrawList* draw, ImVec2 center, float size, ImU32 color) {
    draw->AddQuadFilled({center.x, center.y - size}, {center.x + size, center.y},
        {center.x, center.y + size}, {center.x - size, center.y}, color);
}

bool CreateTarget() {
    ID3D11Texture2D* buffer = nullptr;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&buffer)))) return false;
    HRESULT result = device->CreateRenderTargetView(buffer, nullptr, &renderTarget);
    buffer->Release();
    return SUCCEEDED(result);
}
void CleanupDevice() {
    if (renderTarget) { renderTarget->Release(); renderTarget = nullptr; }
    if (swapChain) { swapChain->Release(); swapChain = nullptr; }
    if (context) { context->Release(); context = nullptr; }
    if (device) { device->Release(); device = nullptr; }
}
bool CreateDevice(HWND window) {
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 2;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = window;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL feature;
    HRESULT result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        levels, 2, D3D11_SDK_VERSION, &desc, &swapChain, &device, &feature, &context);
    if (FAILED(result)) {
        CleanupDevice();
        result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            levels, 2, D3D11_SDK_VERSION, &desc, &swapChain, &device, &feature, &context);
    }
    return SUCCEEDED(result) && CreateTarget();
}
LRESULT WINAPI WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, message, wParam, lParam)) return true;
    switch (message) {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            resizeWidth = LOWORD(lParam);
            resizeHeight = HIWORD(lParam);
        }
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = {1060, 740};
        return 0;
    case WM_ACTIVATEAPP:
        focused = wParam != 0;
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

class Client {
    Simulation sim;
    Settings pending;
    bool intro = true, paused = false, ranges = true, intentions = true, slow = false;
    bool help = false;
    float accumulator = 0;
    float markerLife = 0;
    Vec2 marker;
    ImVec2 arenaOrigin{}, arenaSize{};
    float scale = 1;

    ImVec2 Screen(Vec2 p) const { return {arenaOrigin.x + p.x * scale, arenaOrigin.y + p.y * scale}; }
    Vec2 World(ImVec2 p) const { return {(p.x - arenaOrigin.x) / scale, (p.y - arenaOrigin.y) / scale}; }
    void Restart(bool start = true) {
        sim.Reset(pending);
        intro = !start;
        paused = false;
        help = false;
        accumulator = 0;
        markerLife = 0;
    }
    bool Running() const { return !intro && !paused && !help && focused && sim.outcome == Outcome::Playing; }
    void TogglePause() {
        if (sim.outcome != Outcome::Playing) return;
        if (intro) intro = false;
        else paused = !paused;
        help = false;
        accumulator = 0;
    }
    void Input(float dt) {
        if (!focused || ImGui::GetIO().WantTextInput || ImGui::IsAnyItemActive()) return;
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) TogglePause();
        if (ImGui::IsKeyPressed(ImGuiKey_R, false)) Restart();
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) { paused = true; help = false; }
        if (!Running()) return;
        if (ImGui::IsKeyPressed(ImGuiKey_A, false)) sim.Command(Order::Enemy);
        if (ImGui::IsKeyPressed(ImGuiKey_E, false)) sim.Command(Order::Resource);
        if (ImGui::IsKeyPressed(ImGuiKey_S, false)) sim.Command(Order::Stop);
        Vec2 direction{};
        if (ImGui::IsKeyDown(ImGuiKey_LeftArrow)) direction.x -= 1;
        if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) direction.x += 1;
        if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) direction.y -= 1;
        if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) direction.y += 1;
        if (Length(direction) > 0)
            sim.Command(Order::Move, sim.fighters[0].position + Unit(direction) * (sim.settings.speed * dt + 4));

        ImVec2 mouse = ImGui::GetIO().MousePos;
        bool inside = mouse.x >= arenaOrigin.x && mouse.x <= arenaOrigin.x + arenaSize.x &&
            mouse.y >= arenaOrigin.y && mouse.y <= arenaOrigin.y + arenaSize.y;
        if (inside && (ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
                       ImGui::IsMouseClicked(ImGuiMouseButton_Left))) {
            Vec2 point = World(mouse);
            if (Distance(point, sim.fighters[1].position) < 30) sim.Command(Order::Enemy);
            else if (sim.resource.active && Distance(point, sim.resource.position) < 30)
                sim.Command(Order::Resource);
            else {
                sim.Command(Order::Move, point);
                marker = ClampPosition(point);
                markerLife = .7f;
            }
        }
    }
    void ScoreCard(ImDrawList* draw, ImVec2 pos, float width, int actor) {
        const Fighter& f = sim.fighters[actor];
        const ImU32 color = actor == 0 ? Cyan : Orange;
        Box(draw, pos, {pos.x + width, pos.y + 95});
        draw->AddCircleFilled({pos.x + 18, pos.y + 20}, 4, color);
        Text(draw, {pos.x + 30, pos.y + 10}, 17, color, actor == 0 ? "YOU" : "RIVAL / AI");
        char status[80];
        if (f.windup > 0) std::snprintf(status, sizeof status, "発射まで %.2f s", f.windup);
        else if (f.cooldown > 0) std::snprintf(status, sizeof status, "次の攻撃 %.2f s", f.cooldown);
        else std::snprintf(status, sizeof status, "READY");
        Text(draw, {pos.x + width - 155, pos.y + 12}, 15, f.cooldown <= 0 ? color : Muted, status);
        Text(draw, {pos.x + 16, pos.y + 40}, 15, Muted, "HIT");
        for (int i = 0; i < 5; ++i)
            draw->AddCircleFilled({pos.x + 63 + i * 19, pos.y + 51}, 5, i < f.hits ? color : Border);
        Text(draw, {pos.x + width * .53f, pos.y + 40}, 15, Muted, "資源");
        for (int i = 0; i < 5; ++i)
            Diamond(draw, {pos.x + width * .53f + 49 + i * 17, pos.y + 51}, 5,
                i < f.resources ? Gold : Border);
        Bar(draw, {pos.x + 16, pos.y + 76}, width - 32,
            1 - f.cooldown / sim.settings.cycle, color, 5);
    }
    void DrawFighter(ImDrawList* draw, int actor) {
        const Fighter& f = sim.fighters[actor];
        ImVec2 point = Screen(f.position);
        const ImU32 color = actor == 0 ? Cyan : Orange;
        const float radius = sim.settings.range * scale;
        if (ranges) {
            draw->AddCircleFilled(point, radius, Alpha(color, f.cooldown <= 0 ? 13 : 5), 100);
            if (f.cooldown <= 0) draw->AddCircle(point, radius, Alpha(color, 125), 100, 1.6f);
            else DashedCircle(draw, point, radius, Alpha(color, 70));
        }
        draw->AddCircleFilled(Add(point, {0, 5}), 20 * scale, IM_COL32(0, 0, 0, 100));
        draw->AddCircleFilled(point, 23 * scale, Alpha(color, 22), 32);
        draw->AddCircleFilled(point, 15 * scale, f.flash > 0 ? White : color, 32);
        draw->AddCircleFilled(point, 9 * scale, Panel, 32);
        Vec2 facing = f.facing;
        ImVec2 tip = Add(point, {facing.x * 23 * scale, facing.y * 23 * scale});
        draw->AddCircleFilled(tip, 4 * scale, color, 12);
        draw->AddLine(point, tip, color, 2);
        if (f.windup > 0) {
            float progress = 1 - f.windup / sim.settings.windup;
            draw->PathArcTo(point, 28 * scale, -Pi * .5f, -Pi * .5f + 2 * Pi * std::max(.01f, progress), 40);
            draw->PathStroke(Gold, ImDrawFlags_None, 3.f);
            Centered(draw, Add(point, {0, -56 * scale}), 15, Gold, "発射準備");
        }
        Centered(draw, Add(point, {0, -37 * scale}), 14, color, actor == 0 ? "YOU" : "AI");
        Bar(draw, Add(point, {-28, 28 * scale}), 56, 1 - f.cooldown / sim.settings.cycle, color);
        char buffer[40];
        std::snprintf(buffer, sizeof buffer, f.cooldown > 0 ? "%.2f s" : "READY", f.cooldown);
        Centered(draw, Add(point, {0, 35 * scale}), 12, f.cooldown <= 0 ? color : Muted, buffer);
    }
    void DrawArena(ImDrawList* draw) {
        draw->AddRectFilled(arenaOrigin, Add(arenaOrigin, arenaSize), IM_COL32(15, 25, 34, 255), 10);
        draw->PushClipRect(arenaOrigin, Add(arenaOrigin, arenaSize), true);
        for (int x = 0; x <= 1000; x += 50)
            draw->AddLine(Screen({static_cast<float>(x), 0}), Screen({static_cast<float>(x), 650}),
                IM_COL32(34, 48, 59, x % 250 == 0 ? 150 : 70));
        for (int y = 0; y <= 650; y += 50)
            draw->AddLine(Screen({0, static_cast<float>(y)}), Screen({1000, static_cast<float>(y)}),
                IM_COL32(34, 48, 59, y % 250 == 0 ? 150 : 70));
        draw->AddCircle(Screen({500, 325}), 120 * scale, IM_COL32(51, 62, 68, 150), 80);
        Text(draw, Add(arenaOrigin, {16, 12}), 12, Muted, "SPACING ARENA   /   通常攻撃のみ");
        const Vec2 player = sim.fighters[0].position;
        const Vec2 enemy = sim.fighters[1].position;
        if (intentions) {
            ImU32 intentColor = sim.intent == Intent::Resource ? Gold :
                sim.intent == Intent::Retreat ? Muted : Orange;
            Vec2 target = sim.intent == Intent::Resource ? sim.resource.position : sim.aiDestination;
            Dashed(draw, Screen(enemy), Screen(target), Alpha(intentColor, 140));
            draw->AddCircle(Screen(target), 7, intentColor, 20);
        }
        const Fighter& p = sim.fighters[0];
        if (p.order == Order::Move) Dashed(draw, Screen(player), Screen(p.destination), Alpha(Cyan, 75));
        if (p.order == Order::Enemy)
            draw->AddCircle(Screen(enemy), 25 * scale, White, 40, 1.5f);
        if (p.order == Order::Resource && sim.resource.active)
            draw->AddCircle(Screen(sim.resource.position), 26 * scale, Cyan, 40);

        DrawFighter(draw, 0);
        DrawFighter(draw, 1);
        const ImVec2 resourcePoint = Screen(sim.resource.position);
        char resourceText[60];
        if (sim.resource.active) {
            const float pulse = 1 + .15f * std::sin(sim.time * 4);
            draw->AddCircleFilled(resourcePoint, 27 * scale * pulse, Alpha(Gold, 18), 40);
            Diamond(draw, resourcePoint, 13 * scale, Gold);
            Diamond(draw, resourcePoint, 6 * scale, Panel);
            Centered(draw, Add(resourcePoint, {0, -42 * scale}), 14, Gold, "資源 +1");
        } else {
            DashedCircle(draw, resourcePoint, 20 * scale, Alpha(Gold, 100));
            Diamond(draw, resourcePoint, 7 * scale, Alpha(Gold, 80));
            std::snprintf(resourceText, sizeof resourceText, "出現まで %.1f s", sim.resource.timer);
            Centered(draw, Add(resourcePoint, {0, -43 * scale}), 14, Gold, resourceText);
        }
        for (const Projectile& shot : sim.projectiles) {
            ImVec2 pos = Screen(shot.position);
            ImU32 color = shot.owner == 0 ? Cyan : Orange;
            Vec2 destination = shot.target == 2 ? sim.resource.position : sim.fighters[shot.target].position;
            Vec2 direction = Unit(destination - shot.position);
            draw->AddLine(Add(pos, {-direction.x * 17 * scale, -direction.y * 17 * scale}), pos, color, 3);
            draw->AddCircleFilled(pos, 4 * scale, White, 12);
            draw->AddCircleFilled(pos, 8 * scale, Alpha(color, 60), 12);
        }
        for (const Effect& effect : sim.effects) {
            ImVec2 pos = Screen(effect.position);
            const float age = .85f - effect.life;
            draw->AddCircle(pos, (18 + age * 45) * scale,
                Alpha(effect.owner == 0 ? Cyan : Orange, static_cast<int>(effect.life * 130)), 32, 2);
            Centered(draw, Add(pos, {0, -55 - age * 22}), 17,
                Alpha(effect.owner == 0 ? Cyan : Orange, static_cast<int>(std::min(1.f, effect.life * 2) * 255)),
                effect.text.c_str());
        }
        if (markerLife > 0) {
            ImVec2 pos = Screen(marker);
            draw->AddCircle(pos, 7 + (1 - markerLife) * 10, Alpha(Cyan, static_cast<int>(markerLife * 200)), 30, 2);
            draw->AddLine(Add(pos, {-5, 0}), Add(pos, {5, 0}), Cyan);
            draw->AddLine(Add(pos, {0, -5}), Add(pos, {0, 5}), Cyan);
        }
        draw->PopClipRect();
        draw->AddRect(arenaOrigin, Add(arenaOrigin, arenaSize), Border, 10);
    }
    void SidePanel(ImVec2 pos, ImVec2 size) {
        ImGui::SetNextWindowPos(pos);
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {20, 18});
        ImGui::Begin("##sidebar", nullptr, ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
        ImGui::TextColored(Color(Muted), "ENEMY INTENT");
        ImGui::Spacing();
        ImU32 color = sim.intent == Intent::Resource ? Gold :
            sim.intent == Intent::Retreat ? Muted : Orange;
        const char* title = sim.intent == Intent::Resource ? "資源を取りたい" :
            sim.intent == Intent::Retreat ? "撃ち返されたくない" : "一発当てたい";
        ImGui::TextColored(Color(color), "%s", title);
        ImGui::PushTextWrapPos(0);
        ImGui::TextColored(Color(Muted), "%s", sim.reason.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        char commitment[90];
        std::snprintf(commitment, sizeof commitment, "次の判断まで %.2f s", sim.intentRemaining);
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, Color(color));
        ImGui::ProgressBar(sim.intentRemaining / sim.settings.commitment, {-1, 19}, commitment);
        ImGui::PopStyleColor();
        ImGui::TextColored(Color(Muted), "観測の遅れ %.2f s", sim.settings.reaction);
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(Color(Muted), "VISIBILITY");
        ImGui::Checkbox("射程を表示", &ranges);
        ImGui::Checkbox("AIの目的地を表示", &intentions);
        ImGui::Checkbox("スロー再生  /  0.5x", &slow);
        ImGui::Spacing();
        if (ImGui::CollapsingHeader("バランス調整")) {
            ImGui::TextWrapped("変更は「設定を適用して再戦」で反映。両者の基本性能は共通です。");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderFloat("##range", &pending.range, 130, 260, "射程  %.0f");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderFloat("##cycle", &pending.cycle, .65f, 1.6f, "攻撃周期  %.2f s");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderFloat("##windup", &pending.windup, .12f, .4f, "発射準備  %.2f s");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderFloat("##speed", &pending.speed, 160, 330, "移動速度  %.0f");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderFloat("##reaction", &pending.reaction, .08f, .45f, "AI反応時間  %.2f s");
            ImGui::SetNextItemWidth(-1);
            ImGui::SliderFloat("##commit", &pending.commitment, .2f, .8f, "AI判断の維持  %.2f s");
            if (ImGui::Button("設定を適用して再戦", {-1, 34})) Restart();
            if (ImGui::Button("初期設定に戻して再戦", {-1, 30})) { pending = {}; Restart(); }
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(Color(Muted), "TRADE LOG");
        for (const auto& event : sim.events) {
            ImGui::TextColored(Color(Muted), "%05.1f", event.time);
            ImGui::SameLine(65);
            ImGui::PushTextWrapPos(0);
            ImGui::TextColored(Color(event.owner == 0 ? Cyan : event.owner == 1 ? Orange : Muted),
                "%s %s", event.owner == 0 ? "YOU" : event.owner == 1 ? "AI" : "", event.text.c_str());
            ImGui::PopTextWrapPos();
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(Color(Muted), "CONTROLS");
        ImGui::TextWrapped("右クリック：移動 / 対象を攻撃\nA：敵を攻撃    E：資源を攻撃\nS：停止    矢印キー：移動\nSpace：一時停止    R：再戦");
        ImGui::Spacing();
        ImGui::TextColored(Color(Muted), "左クリックでも移動・攻撃可能");
        ImGui::End();
        ImGui::PopStyleVar();
    }
    void Overlay() {
        const bool ended = sim.outcome != Outcome::Playing;
        if (!intro && !paused && focused && !ended && !help) return;
        ImDrawList* draw = ImGui::GetBackgroundDrawList();
        draw->AddRectFilled(arenaOrigin, Add(arenaOrigin, arenaSize), IM_COL32(7, 13, 20, 195), 10);
        ImVec2 center = Add(arenaOrigin, {arenaSize.x * .5f, arenaSize.y * .5f});
        float width = std::min(490.f, arenaSize.x - 40);
        ImGui::SetNextWindowPos({center.x - width * .5f, center.y - 166});
        ImGui::SetNextWindowSize({width, 332});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {28, 25});
        ImGui::Begin("##overlay", nullptr, ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollWithMouse);
        // Overlay uses its own window draw list, above the arena dimming layer below.
        ImGui::TextColored(Color(ended ? (sim.outcome == Outcome::Player ? Cyan : Orange) : Cyan),
            "%s", ended ? (sim.outcome == Outcome::Player ? "YOU WIN" :
                sim.outcome == Outcome::Draw ? "DRAW" : "RIVAL WINS") :
                intro ? "距離で勝つ。" : !focused ? "フォーカスを外しています" : "PAUSED");
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0);
        if (ended) {
            ImGui::Text("%s", sim.resultReason.c_str());
            ImGui::Spacing();
            ImGui::Text("あなた   HIT %d / 5    資源 %d / 5", sim.fighters[0].hits, sim.fighters[0].resources);
            ImGui::Text("敵 AI     HIT %d / 5    資源 %d / 5", sim.fighters[1].hits, sim.fighters[1].resources);
            ImGui::Text("攻撃待ちへの差し込み  %d 回", sim.fighters[0].punishes);
            ImGui::Text("ラウンド時間  %.1f 秒", sim.time);
        } else {
            ImGui::TextWrapped("先に5発当てるか、金色の資源を5個取れば勝利。");
            ImGui::Spacing();
            ImGui::TextWrapped("右クリックで移動。敵をクリック、または A で攻撃。E で資源を狙います。");
            ImGui::Spacing();
            ImGui::TextColored(Color(Gold), "資源を取った直後が、差し込むチャンス。");
            ImGui::TextWrapped("攻撃中は短く停止します。発射後すぐに移動して、撃ち返しを避けよう。");
        }
        ImGui::PopTextWrapPos();
        ImGui::SetCursorPosY(265);
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(35, 109, 101, 255));
        if (ImGui::Button(ended ? "もう一戦  /  R" : intro ? "対戦を始める  /  Space" : "再開  /  Space", {-1, 40})) {
            if (ended) Restart();
            else { intro = false; paused = false; help = false; accumulator = 0; }
        }
        ImGui::PopStyleColor();
        ImGui::End();
        ImGui::PopStyleVar();
    }
public:
    void Frame(float dt) {
        auto& io = ImGui::GetIO();
        const float w = io.DisplaySize.x, h = io.DisplaySize.y;
        constexpr float margin = 24, sideWidth = 318, gap = 20;
        const float leftWidth = w - margin * 2 - sideWidth - gap;
        const float areaHeight = h - 274;
        scale = std::min(leftWidth / 1000.f, areaHeight / 650.f);
        arenaSize = {1000 * scale, 650 * scale};
        arenaOrigin = {margin + (leftWidth - arenaSize.x) * .5f, 215 + (areaHeight - arenaSize.y) * .5f};
        Input(dt * (slow ? .5f : 1.f));
        if (Running()) {
            accumulator += std::min(dt, .10f) * (slow ? .5f : 1.f);
            while (accumulator >= Simulation::Step) {
                sim.Tick();
                accumulator -= Simulation::Step;
            }
            markerLife = std::max(0.f, markerLife - dt);
        } else accumulator = 0;
        ImDrawList* draw = ImGui::GetBackgroundDrawList();
        draw->AddRectFilled({0, 0}, {w, h}, Background);
        Text(draw, {margin, 20}, 30, White, "SPACING LAB");
        Text(draw, {margin + 255, 32}, 13, Cyan, "PROTOTYPE  /  01");
        Text(draw, {margin, 62}, 15, Muted, "一歩で誘う。一発を取る。");
        char clockText[64];
        std::snprintf(clockText, sizeof clockText, "%02d:%02d  /  %s", static_cast<int>(sim.time) / 60,
            static_cast<int>(sim.time) % 60, slow ? "0.5x" : "1.0x");
        Text(draw, {margin + leftWidth - 138, 62}, 15, Muted, clockText);
        ScoreCard(draw, {margin, 103}, (leftWidth - 12) * .5f, 0);
        ScoreCard(draw, {margin + (leftWidth + 12) * .5f, 103}, (leftWidth - 12) * .5f, 1);
        DrawArena(draw);
        const float distance = Distance(sim.fighters[0].position, sim.fighters[1].position);
        char info[130];
        std::snprintf(info, sizeof info, "距離 %.0f   /   射程 %.0f   /   %s %.0f",
            distance, sim.settings.range, distance <= sim.settings.range ? "射程内" : "あと", std::abs(distance - sim.settings.range));
        Text(draw, {margin, h - 47}, 15, distance <= sim.settings.range ? Gold : Muted, info);
        Text(draw, {margin + leftWidth - 170, h - 47}, 13, Muted, "実線 READY / 破線 WAIT");
        SidePanel({w - margin - sideWidth, 103}, {sideWidth, h - 127});

        ImGui::SetNextWindowPos({w - 342, 24});
        ImGui::SetNextWindowSize({318, 54});
        ImGui::PushStyleColor(ImGuiCol_WindowBg, Color(Background));
        ImGui::Begin("##toolbar", nullptr, ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
        if (ImGui::Button(paused || intro ? "再開" : "一時停止", {100, 34})) TogglePause();
        ImGui::SameLine();
        if (ImGui::Button("再戦", {75, 34})) Restart();
        ImGui::SameLine();
        if (ImGui::Button("遊び方", {95, 34})) { help = !help; paused = help; }
        ImGui::End();
        ImGui::PopStyleColor();
        Overlay();
    }
};
}

int Run() {
    ImGui_ImplWin32_EnableDpiAwareness();
    WNDCLASSEXW wc{sizeof(WNDCLASSEXW), CS_CLASSDC, WindowProc, 0, 0, GetModuleHandleW(nullptr),
        nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"SpacingLabPrototype", nullptr};
    if (!RegisterClassExW(&wc)) return 1;
    const int width = std::min(1440, GetSystemMetrics(SM_CXSCREEN) - 60);
    const int height = std::min(940, GetSystemMetrics(SM_CYSCREEN) - 80);
    HWND window = CreateWindowW(wc.lpszClassName, L"SPACING LAB | Prototype", WS_OVERLAPPEDWINDOW,
        (GetSystemMetrics(SM_CXSCREEN) - width) / 2, (GetSystemMetrics(SM_CYSCREEN) - height) / 2,
        width, height, nullptr, nullptr, wc.hInstance, nullptr);
    if (!window || !CreateDevice(window)) {
        CleanupDevice();
        MessageBoxW(window, L"DirectX 11 の初期化に失敗しました。", L"Spacing Lab", MB_OK | MB_ICONERROR);
        if (window) DestroyWindow(window);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    // Space / arrows belong to gameplay. ImGui keyboard navigation would also
    // activate the last focused button and could toggle pause twice.
    char windowsPath[MAX_PATH]{};
    GetWindowsDirectoryA(windowsPath, MAX_PATH);
    const std::string fontPath = std::string(windowsPath) + "\\Fonts\\meiryo.ttc";
    if (std::filesystem::exists(fontPath))
        font = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 17, nullptr, io.Fonts->GetGlyphRangesJapanese());
    if (!font) font = io.Fonts->AddFontDefault();
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.WindowRounding = 12;
    style.FrameRounding = 5;
    style.FramePadding = {8, 6};
    style.ItemSpacing = {8, 9};
    style.WindowBorderSize = 1;
    style.Colors[ImGuiCol_WindowBg] = Color(Panel);
    style.Colors[ImGuiCol_Border] = Color(Border);
    style.Colors[ImGuiCol_Text] = Color(White);
    style.Colors[ImGuiCol_FrameBg] = Color(IM_COL32(30, 43, 55, 255));
    style.Colors[ImGuiCol_Button] = Color(IM_COL32(34, 51, 64, 255));
    style.Colors[ImGuiCol_ButtonHovered] = Color(IM_COL32(51, 79, 90, 255));
    style.Colors[ImGuiCol_CheckMark] = Color(Cyan);
    style.Colors[ImGuiCol_SliderGrab] = Color(Cyan);
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(device, context);
    ShowWindow(window, SW_SHOWDEFAULT);
    UpdateWindow(window);
    Client client;
    auto previous = std::chrono::steady_clock::now();
    bool done = false;
    while (!done) {
        MSG message;
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessage(&message);
            if (message.message == WM_QUIT) done = true;
        }
        if (done) break;
        if (IsIconic(window)) { Sleep(30); previous = std::chrono::steady_clock::now(); continue; }
        if (resizeWidth && resizeHeight) {
            renderTarget->Release();
            renderTarget = nullptr;
            const HRESULT resized = swapChain->ResizeBuffers(0, resizeWidth, resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            resizeWidth = resizeHeight = 0;
            if (FAILED(resized) || !CreateTarget()) { done = true; continue; }
        }
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        client.Frame(dt);
        ImGui::Render();
        const float clear[] = {.047f, .071f, .106f, 1};
        context->OMSetRenderTargets(1, &renderTarget, nullptr);
        context->ClearRenderTargetView(renderTarget, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if (FAILED(swapChain->Present(1, 0))) break;
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDevice();
    if (IsWindow(window)) DestroyWindow(window);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}
}
