/** @file
 * @brief （概要）タイトル・対戦・リザルトに共通のBGM・SE音量倍率と保存。
 */
#include "GlobalAudioSettings.h"
#include "../system/platform/RuntimePaths.h"
#include "../system/imgui/imgui.h"
#include <fstream>
namespace GlobalAudio {
namespace {GlobalAudioValues values;bool initialized=false,failed=false;}
void Initialize() {if(initialized)return;initialized=true;std::ifstream in(RuntimePaths::Settings("global_audio_settings.txt"));values=GlobalAudioValues::Read(in);}
GlobalAudioValues& Get(){Initialize();return values;}
bool Save(){values=Get().Validated();const auto path=RuntimePaths::Settings("global_audio_settings.txt");std::ofstream out(RuntimePaths::TemporarySettings(path));out.precision(9);values.Write(out);failed=!RuntimePaths::CommitSettings(out,path);return !failed;}
bool SaveFailed(){return failed;}
void DrawDebugControls(){
 const auto text=[](const char8_t* s){return reinterpret_cast<const char*>(s);};
 auto& v=Get();ImGui::PushID("GlobalAudio");ImGui::Separator();ImGui::TextUnformatted(text(u8"全画面共通の音量"));
 ImGui::SliderFloat(text(u8"SE全体"),&v.se,0,1,"%.2f");ImGui::SliderFloat(text(u8"BGM全体"),&v.bgm,0,1,"%.2f");
 if(ImGui::Button(text(u8"全体音量を保存")))Save();if(failed)ImGui::TextUnformatted(text(u8"音量を保存できませんでした。"));ImGui::PopID();
}
}
