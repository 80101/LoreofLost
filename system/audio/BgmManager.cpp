/** @file
 * @brief （概要）シーンをまたぐBGM素材・再生・フェードと場面別音量の管理。
 */
#include "BgmManager.h"
#include "Sound.h"
#include "../platform/RuntimePaths.h"
#include "../imgui/imgui.h"
#include <fstream>

namespace BgmManager {
namespace {
    Sound sound; ///< @brief （概要）既存のWAVローダーで四曲を一度だけ読み込み、アプリ終了まで保持する。
    constexpr SOUND_LABEL labels[]={SOUND_LABEL_BGM_MENU,SOUND_LABEL_BGM_BATTLE,SOUND_LABEL_BGM_RESULT_VICTORY,SOUND_LABEL_BGM_RESULT_DEFEAT};
    bool playing[4]{};
    BgmState state;
    BgmState::Volumes volumes;
    bool initialized=false,ready=false,saveFailed=false;
    /** @brief （概要）BGMだけを専用ファイルへ原子的に保存し、AI等の既存設定を上書きしない。 */
    void Save() {
        const auto path=RuntimePaths::Settings("bgm_settings.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path)); out.precision(9);
        volumes=volumes.Validated(); volumes.Write(out);
        saveFailed=!RuntimePaths::CommitSettings(out,path);
    }
}
void Initialize() {
    if(initialized) return;
    initialized=true;
    std::ifstream in(RuntimePaths::Settings("bgm_settings.txt"));
    volumes=BgmState::Volumes::Read(in);
    ready=sound.Init(SOUND_LABEL_BGM_MENU,SOUND_LABEL_MAX)==S_OK;
    if(!ready) sound.Uninit();
}
void Shutdown() {
    sound.Uninit(); for(auto& active:playing) active=false;
    state={}; initialized=ready=false;
}
void SetPhase(BgmState::Phase phase) {state.SetPhase(phase);}
bool ResultSilent() {return state.ResultSilent();}
void Update(double seconds) {
    sound.SetMasterVolume(1);
    state.Advance(seconds,volumes);
    if(!ready) return;
    const float gains[]={state.MenuGain(),state.BattleGain(),state.VictoryGain(),state.DefeatGain()};
    const bool wanted[]={state.MenuWanted(),state.BattleWanted(),state.VictoryWanted(),state.DefeatWanted()};
    for(int i=0;i<4;++i) {
        if(wanted[i] && !playing[i]) {
            /** @details （詳細）再生開始時だけPlayを呼ぶ。抽選や音量変更では再生位置を戻さない。 */
            sound.Play(labels[i],1,0);
            playing[i]=true;
        }
        sound.SetVolume(labels[i],gains[i]);
        if(!wanted[i] && gains[i]<=0 && playing[i]) {
            sound.Stop(labels[i]); playing[i]=false;
        }
    }
}
void DrawControls(bool battle) {
    const auto text=[](const char8_t* s){return reinterpret_cast<const char*>(s);};
    ImGui::PushID("BgmControls"); ImGui::Separator(); ImGui::TextUnformatted(text(u8"BGM"));
    float& volume=battle ? volumes.battle : volumes.menu;
    ImGui::SliderFloat(text(battle ? u8"一対一のBGM音量" : u8"タイトル・敵選択のBGM音量"),&volume,0,1,"%.2f");
    volumes=volumes.Validated();
    ImGui::TextWrapped(text(u8"0で無音。抽選・秒読み・開戦音の間は自動で音量を下げます。リザルトでは勝敗音の余韻を残します。"));
    if(ImGui::Button(text(u8"BGM音量を保存"))) Save();
    ImGui::SameLine(); if(ImGui::Button(text(u8"BGM音量を初期値に戻す"))) volume=battle ? BgmState::Volumes{}.battle : BgmState::Volumes{}.menu;
    if(saveFailed) ImGui::TextUnformatted(text(u8"BGM音量を保存できませんでした。"));
    if(initialized && !ready) ImGui::TextUnformatted(text(u8"BGMのWAV素材・音声装置を確認してください。"));
    ImGui::TextWrapped("Music: Sanctuary / Legionnaire (2022 Remaster) by Scott Buckley. CC BY 4.0. www.scottbuckley.com.au");
    ImGui::TextWrapped("License: https://creativecommons.org/licenses/by/4.0/ - Playback edits: silence trim and loop crossfade. Full credits: sound/BGM/ScottBuckley/CREDITS.txt");
    ImGui::PopID();
}
void DrawResultControls() {
    const auto text=[](const char8_t* s){return reinterpret_cast<const char*>(s);};
    ImGui::PushID("ResultBgmControls"); ImGui::Separator();
    ImGui::TextUnformatted(text(u8"リザルト専用BGM"));
    ImGui::SliderFloat(text(u8"勝利BGM音量（The Restoration）"),&volumes.victory,0,1,"%.2f");
    ImGui::SliderFloat(text(u8"敗北BGM音量（Solace）"),&volumes.defeat,0,1,"%.2f");
    volumes=volumes.Validated();
    ImGui::TextWrapped(text(u8"0で無音。結果の画面提示後0.35秒待ち、1.5秒でフェードイン。画面を離れる時は0.5秒で消します。タイトル・戦闘の音量は変更しません。"));
    if(ImGui::Button(text(u8"リザルトBGM音量を保存"))) Save();
    ImGui::SameLine();
    if(ImGui::Button(text(u8"リザルトBGM音量を初期値に戻す"))) {volumes.victory=.24f; volumes.defeat=.18f;}
    if(saveFailed) ImGui::TextUnformatted(text(u8"BGM音量を保存できませんでした。"));
    if(initialized && !ready) ImGui::TextUnformatted(text(u8"BGMのWAV素材・音声装置を確認してください。"));
    ImGui::TextWrapped("The Restoration / Solace by Scott Buckley. CC BY 4.0. www.scottbuckley.com.au");
    ImGui::TextWrapped("https://creativecommons.org/licenses/by/4.0/ - Changes: MP3 converted to PCM WAV.");
    ImGui::PopID();
}
}
