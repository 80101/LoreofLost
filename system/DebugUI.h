#pragma once

#include <d3d11.h>
#include <vector>
#include <functional>
#include "../Application.h"

#include "imGui/imgui.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"

class DebugUI {

    static std::vector<std::function<void(void)>> m_debugfunction;
    static std::vector<std::function<void(void)>> m_hudFunctions;
public:

    static void Init(ID3D11Device* device, ID3D11DeviceContext* context);

    // デバッグ表示関数の登録
    static void RedistDebugFunction(std::function<void(void)> f);

    // シーン固有のデバッグ表示を全て解除
    static void ClearDebugFunctions();

    static void RegisterHUD(std::function<void(void)> draw);

    static void Render();

    static void DisposeUI();

    static bool WantCaptureMouse();
    static bool WantCaptureKeyboard();
    static bool IsInputCaptured();
};

