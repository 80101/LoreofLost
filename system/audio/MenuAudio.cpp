/** @file
 * @brief （概要）ホバー・選択・決定・戻るの入力音を整理して、シーンをまたいで再生する。
 */
#include "MenuAudio.h"
#include "Sound.h"
#include "../platform/RuntimePaths.h"
#include "../imgui/imgui.h"
#include <chrono>
#include <fstream>

namespace MenuAudio {
namespace {
    Sound sound; ///< @brief （概要）シーンのSoundとは分け、アプリ終了までメニューの声を保持する。
    MenuAudioState state;
    MenuAudioState::Volumes volumes;
    bool initialized=false,ready=false,saveFailed=false;
    /** @brief （概要）他の調整値を変更せず、メニューの音量だけを一時ファイル経由で保存する。 */
    void Save() {
        volumes=volumes.Validated();
        const auto path=RuntimePaths::Settings("menu_audio_settings.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path)); out.precision(9);
        out<<1<<' '<<volumes.selection<<' '<<volumes.action<<'\n';
        saveFailed=!RuntimePaths::CommitSettings(out,path);
    }
}
void Initialize() {
    if (initialized) return;
    initialized=true;
    std::ifstream in(RuntimePaths::Settings("menu_audio_settings.txt"));
    int version=0; MenuAudioState::Volumes saved;
    if (in>>version>>saved.selection>>saved.action && version==1) volumes=saved.Validated();
    /** @details （詳細）共通BGMは専用管理だけが読み込み、メニュー音には重複して保持しない。 */
    ready=sound.Init(SOUND_LABEL_UI_HOVER,SOUND_LABEL_BGM_MENU)==S_OK;
}
void Shutdown() {sound.Uninit(); initialized=ready=false; state.ResetInput();}
void ResetInput() {state.ResetInput();}
void BeginFrame(int page,bool active) {
    const auto delta=ImGui::GetIO().MouseDelta;
    const double now=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    state.Begin(page,active,delta.x!=0 || delta.y!=0,
        ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseReleased(ImGuiMouseButton_Left),now);
}
void HoverItem() {if (ImGui::IsItemHovered()) state.Hover(ImGui::GetItemID());}
void HoverBowIcon() {state.Hover(ImGui::GetID("##TitleBowIcon"),Cue::BowHover);}
void Request(Cue cue) {state.Request(cue);}
void EndFrame() {
    sound.SetMasterVolume(1);
    const auto cue=state.End();
    if (!ready || cue==Cue::None) return;
    const auto settings=volumes.Validated();
    const float volume=cue==Cue::Hover || cue==Cue::BowHover || cue==Cue::CardSelect ? settings.selection : settings.action;
    /** @details （詳細）ホバー同士も重ねず、決定時はどちらの余韻も止めて操作音を聞き取りやすくする。 */
    sound.Stop(SOUND_LABEL_UI_HOVER);
    sound.Stop(SOUND_LABEL_UI_BOW_HOVER);
    if (volume<=0) return;
    const SOUND_LABEL labels[]={SOUND_LABEL_UI_HOVER,SOUND_LABEL_UI_CARD_SELECT,SOUND_LABEL_UI_CONFIRM,SOUND_LABEL_UI_BACK,SOUND_LABEL_UI_BOW_HOVER};
    sound.Play(labels[static_cast<int>(cue)-1],1,volume);
}
void DrawControls() {
    const auto text=[](const char8_t* value){return reinterpret_cast<const char*>(value);};
    ImGui::Separator();
    ImGui::TextUnformatted(text(u8"タイトル・敵選択・リザルト共通の効果音"));
    ImGui::SliderFloat(text(u8"選択音（ホバー・カード選択）"),&volumes.selection,0,1,"%.2f");
    ImGui::SliderFloat(text(u8"決定・戻る音"),&volumes.action,0,1,"%.2f");
    volumes=volumes.Validated();
    ImGui::TextWrapped(text(u8"0で無音、1で素材の最大音量。初期値は選択音0.80、決定・戻る音0.90です。3画面で共有し、次に鳴る音から反映します。"));
    if (ImGui::Button(text(u8"メニュー効果音の設定を保存"))) Save();
    ImGui::SameLine();
    if (ImGui::Button(text(u8"メニュー効果音を初期値に戻す"))) volumes={};
    if (saveFailed) ImGui::TextUnformatted(text(u8"効果音の設定を保存できませんでした。"));
    if (initialized && !ready) ImGui::TextUnformatted(text(u8"メニュー効果音を初期化できませんでした。音素材と音声出力を確認してください。"));
}
}
