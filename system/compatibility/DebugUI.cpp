/** @file
 * @brief （概要）旧DebugUI呼び出し元との互換窓口。
 * @details （詳細）状態を所有せず、UI基盤・開発画面・カーソルの各担当へ委譲する。 */
#include "DebugUI.h"
#include "../../ui/UiRuntime.h"
#include "../../ui/CursorController.h"
#include <utility>

void DebugUI::RecordFrameTiming(const FrameTiming& timing){DeveloperUi::RecordFrameTiming(timing);}
bool DebugUI::IsFrameLimitEnabled(){return DeveloperUi::IsFrameLimitEnabled();}
void DebugUI::Init(ID3D11Device* device, ID3D11DeviceContext* context){UiRuntime::Init(device,context);}
void DebugUI::RedistDebugFunction(std::function<void(void)> draw){DeveloperUi::RegisterDraw(std::move(draw));}
void DebugUI::ClearDebugFunctions(){UiRuntime::ClearSceneCallbacks();}
void DebugUI::RegisterHUD(std::function<void(void)> draw){UiRuntime::RegisterHUD(std::move(draw));}
void DebugUI::SetFieldSettings(bool field){DeveloperUi::SetFieldSettings(field);}
void DebugUI::SetTitleScreen(bool title){UiRuntime::SetTitleScreen(title);}
void DebugUI::BringGameToFront(){UiRuntime::BringGameToFront();}
void DebugUI::Render(){UiRuntime::Render();}
void DebugUI::DisposeUI(){UiRuntime::DisposeUI();}
void DebugUI::UpdateCursorMode(){CursorController::UpdateCursorMode();}
void DebugUI::ToggleCursorRelease(){CursorController::ToggleCursorRelease();}
void DebugUI::SetGameMenuOpen(bool open){CursorController::SetGameMenuOpen(open);}
void DebugUI::SetCursorsHidden(bool hidden){CursorController::SetCursorsHidden(hidden);}
bool DebugUI::IsGameMouseActive(){return CursorController::IsGameMouseActive();}
bool DebugUI::AreCursorsHidden(){return CursorController::AreCursorsHidden();}
bool DebugUI::WantCaptureMouse(){return UiRuntime::WantCaptureMouse();}
bool DebugUI::WantCaptureKeyboard(){return UiRuntime::WantCaptureKeyboard();}
bool DebugUI::IsInputCaptured(){return UiRuntime::IsInputCaptured();}
