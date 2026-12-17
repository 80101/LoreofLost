/** @file
 * @brief （概要）敵選択・リザルトの枠を巡る光の速さ・明るさ・休止時間と保存を管理する。
 */
#pragma once
#include "../system/platform/RuntimePaths.h"
#include "../system/audio/BgmManager.h"
#include "GlobalAudioSettings.h"
#include "../ui/common/ForestUi.h"
#include "../system/audio/MenuAudio.h"
#include <cmath>
#include <fstream>
#include <functional>

/** @brief （概要）敵選択とリザルトで共有する、一周する光の調整値と保存処理。 */
namespace MenuLightSettings {
struct Loop {
    float speed=1; ///< @brief （概要）一周の速度倍率。選択直後と定期再生の両方へ適用する。
    float strength=0.5f; ///< @brief （概要）定期再生の光の強さ。直後の発光を1とした倍率。
    float pause=2.5f; ///< @brief （概要）一周が終わってから次の一周まで休む秒数。
};
struct Values {
    Loop card{}; ///< @brief （概要）選択中の敵カードに使う設定。
    Loop result{1,0.35f,4}; ///< @brief （概要）勝敗プレートはカードより弱く、長めに休ませる。
};
inline Values current;
inline bool loaded=false,saveFailed=false;
inline bool debugOpen=false; ///< @brief （概要）調整中のキー入力をゲームの決定操作へ渡さないための状態。

/** @brief （概要）不正な値を既定値へ戻し、速度・強さ・休止時間を有効範囲へ収める。
 * @param value （引数）検証する調整値。
 * @param fallback （引数）不正値の置き換えに使う既定値。
 * @return （戻り値）検証済みの調整値。 */
inline Loop Validated(Loop value,Loop fallback)
{
    value.speed=std::isfinite(value.speed) ? (std::clamp)(value.speed,0.25f,4.0f) : fallback.speed;
    value.strength=std::isfinite(value.strength) ? (std::clamp)(value.strength,0.0f,1.0f) : fallback.strength;
    value.pause=std::isfinite(value.pause) ? (std::clamp)(value.pause,0.0f,15.0f) : fallback.pause;
    return value;
}

/** @brief （概要）初回だけ専用の設定を読み、未保存なら既定値を使う。
 * @return （戻り値）両画面から共通に参照する現在の設定。 */
inline Values& Get()
{
    if(!loaded) {
        loaded=true;
        std::ifstream in(RuntimePaths::Settings("menu_light_settings.txt"));
        int version=0; Values value;
        if(in>>version>>value.card.speed>>value.card.strength>>value.card.pause>>value.result.speed>>value.result.strength>>value.result.pause && version==1) {
            current.card=Validated(value.card,Values{}.card);
            current.result=Validated(value.result,Values{}.result);
        }
    }
    return current;
}

/** @brief （概要）一周する光の設定だけを一時ファイル経由で保存する。
 * @return （戻り値）保存に成功した場合はtrue。AIやタイトルの既存調整値は書き換えない。 */
inline bool Save()
{
    auto& value=Get();
    value.card=Validated(value.card,Values{}.card); value.result=Validated(value.result,Values{}.result);
    const auto path=RuntimePaths::Settings("menu_light_settings.txt");
    std::ofstream out(RuntimePaths::TemporarySettings(path)); out.precision(9);
    out<<1<<' '<<value.card.speed<<' '<<value.card.strength<<' '<<value.card.pause<<' '
        <<value.result.speed<<' '<<value.result.strength<<' '<<value.result.pause<<'\n';
    saveFailed=!RuntimePaths::CommitSettings(out,path);
    return !saveFailed;
}

struct Sample {
    float progress=-1; ///< @brief （概要）一周の進行率。負値は休止中を表す。
    float opacity=0; ///< @brief （概要）出始め・消え際と定期再生の減光を含む光の強さ。
};

/** @brief （概要）初回の一周、休止、弱い一周の繰り返しを時刻から求める。
 * @param elapsed （引数）選択確定または結果演出開始からの経過秒数。
 * @param baseDuration （引数）速度1倍で一周する秒数。
 * @param settings （引数）対象画面の調整値。
 * @return （戻り値）現在の進行率と光の不透明度。 */
inline Sample Evaluate(double elapsed,float baseDuration,const Loop& settings)
{
    if(elapsed<0 || !std::isfinite(elapsed)) return {};
    const Loop value=Validated(settings,Loop{});
    const double duration=baseDuration/value.speed;
    double phase=elapsed; float strength=1;
    if(elapsed>=duration) {
        /** @details （詳細）初回の完了後にも休止を入れ、定期再生では光だけを弱める。0秒休止でも周期は一周分ある。 */
        if(elapsed<duration+value.pause) return {};
        phase=std::fmod(elapsed-duration-value.pause,duration+value.pause);
        if(phase>=duration) return {};
        strength=value.strength;
    }
    const float progress=static_cast<float>(phase/duration);
    const float envelope=ForestUi::Reveal(progress,0,0.06f)*(1-ForestUi::Reveal(progress,0.84f,0.16f));
    return {progress,strength*envelope};
}

/** @brief （概要）画面ごとの3項目をImGuiで調整し、専用ファイルへ保存する。
 * @param result （引数）trueなら勝敗BGM、falseならタイトルBGMの調整を追加する。 */
inline void DrawControls(bool result=false)
{
    auto& value=Get();
    const auto text=[](const char8_t* s){return reinterpret_cast<const char*>(s);};
    ImGui::TextUnformatted(text(u8"敵選択・リザルト：一周する光"));
    const auto group=[&](const char* name,Loop& loop,float baseDuration) {
        ImGui::PushID(name); ImGui::Separator(); ImGui::TextUnformatted(name);
        ImGui::SliderFloat(text(u8"一周の速さ"),&loop.speed,0.25f,4.0f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat(text(u8"待機中の光の強さ"),&loop.strength,0.0f,1.0f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat(text(u8"一周後の休止時間"),&loop.pause,0.0f,15.0f,text(u8"%.2f 秒"),ImGuiSliderFlags_AlwaysClamp);
        ImGui::Text(text(u8"一周 %.2f 秒 / 定期再生の周期 %.2f 秒"),baseDuration/loop.speed,baseDuration/loop.speed+loop.pause);
        ImGui::PopID();
    };
    group(text(u8"選択中の敵カード"),value.card,0.65f);
    group(text(u8"リザルトの勝敗プレート"),value.result,0.65f);
    ImGui::TextWrapped(text(u8"速さは最初の一周にも反映します。強さは定期再生だけに適用し、0で定期的な光を消します。敗北時の一周は勝利時よりゆっくり・控えめです。"));
    if(ImGui::Button(text(u8"一周する光の設定を保存"))) Save();
    ImGui::SameLine();
    if(ImGui::Button(text(u8"光の設定を初期値に戻す"))) value=Values{};
    if(saveFailed) ImGui::TextUnformatted(text(u8"設定を保存できませんでした。"));
    MenuAudio::DrawControls();
    GlobalAudio::DrawDebugControls();
    if(result) BgmManager::DrawResultControls();
    else BgmManager::DrawControls();
}

/** @brief （概要）Debug版だけF2で開く調整画面。ゲームの見た目を確認しながら変更できる。
 * @param result （引数）リザルトの勝利・敗北BGM設定を表示するか。
 * @param extra （引数）既存のタイトル演出等の追加調整。ゲーム用設定からは分離する。 */
inline void DrawDebugWindow(bool result=false,const std::function<void()>& extra={})
{
#if defined(_DEBUG) || defined(LORE_SUBMISSION_DEBUG)
    const char* name=reinterpret_cast<const char*>(u8"UIの光・効果音の調整###MenuLightTuning");
    if(ImGui::IsKeyPressed(ImGuiKey_F2,false)) {
        debugOpen=!debugOpen;
        if(debugOpen) ImGui::OpenPopup(name);
    }
    ImGui::SetNextWindowSize({520,0},ImGuiCond_Appearing);
    if(ImGui::BeginPopupModal(name,nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)) {
        DrawControls(result);
        if(extra)extra();
        if(!debugOpen || ImGui::Button(reinterpret_cast<const char*>(u8"閉じる")) || ImGui::IsKeyPressed(ImGuiKey_Escape,false)) {
            debugOpen=false; ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
#endif
}
}
