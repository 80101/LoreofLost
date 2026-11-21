/** @file
 * @brief （概要）BGM場面ごとの音量とフェード進行。音声装置を直接操作しない。
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

/** @brief （概要）音声装置と分離したBGMの場面・秒数基準の音量制御。 */
class BgmState {
public:
    enum class Phase { Silent, Menu, Drawing, Countdown, Battle, Ending, ResultVictory, ResultDefeat, ResultExit };
    struct Volumes {
        float menu=.24f,battle=.20f;
        float victory=.24f,defeat=.18f; ///< @brief （概要）勝利・敗北リザルト専用の音量。
        /** @brief （概要）保存値や入力に非数が混入しても、安全な音量へ戻す。
         * @return （戻り値）0～1に制限した音量。 */
        Volumes Validated() const {
            return {std::isfinite(menu) ? std::clamp(menu,0.f,1.f) : .24f,
                std::isfinite(battle) ? std::clamp(battle,0.f,1.f) : .20f,
                std::isfinite(victory) ? std::clamp(victory,0.f,1.f) : .24f,
                std::isfinite(defeat) ? std::clamp(defeat,0.f,1.f) : .18f};
        }
        /** @brief （概要）旧2音量の形式も読み、保存済みのタイトル・戦闘音量を維持する。
         * @param in （引数）設定入力。
         * @return （戻り値）検証済み音量。壊れた形式は初期値。 */
        static Volumes Read(std::istream& in) {
            int version=0; Volumes saved;
            if(!(in>>version>>saved.menu>>saved.battle) || (version!=1 && version!=2)) return {};
            if(version==2 && !(in>>saved.victory>>saved.defeat)) return {};
            return saved.Validated();
        }
        /** @brief （概要）4音量を新版へ保存する。
         * @param out （引数）設定出力。 */
        void Write(std::ostream& out) const {
            const auto value=Validated(); out<<2<<' '<<value.menu<<' '<<value.battle<<' '<<value.victory<<' '<<value.defeat<<'\n';
        }
    };
    /** @brief （概要）場面が変わった時だけ演出時間を初期化し、同じ曲の再生継続を妨げない。
     * @param next （引数）新しい場面。 */
    void SetPhase(Phase next) { if(next!=phase) {phase=next;age=0;} }
    /** @brief （概要）長いロード時間を除き、直線補間で音量を目標へ近づける。
     * @param seconds （引数）前回更新からの秒数。
     * @param settings （引数）メニュー曲と戦闘曲の個別音量。 */
    void Advance(double seconds,Volumes settings) {
        const float dt=std::isfinite(seconds) ? static_cast<float>(std::clamp(seconds,0.,.1)) : 0;
        age+=dt; settings=settings.Validated();
        const float menuTarget=MenuWanted() ? settings.menu*(phase==Phase::Drawing ? .55f : 1.f) : 0;
        const float battleTarget=phase==Phase::Countdown || (phase==Phase::Battle && age<.65) ? settings.battle*.22f :
            (phase==Phase::Battle ? settings.battle : 0);
        const auto approach=[dt](Envelope& envelope,float target,float duration) {
            if(envelope.target!=target) {envelope.from=envelope.value; envelope.target=target; envelope.elapsed=0;}
            envelope.elapsed=std::min(duration,envelope.elapsed+dt);
            envelope.value=envelope.elapsed>=duration ? target : envelope.from+(target-envelope.from)*(envelope.elapsed/duration);
        };
        approach(menu,menuTarget,phase==Phase::Drawing ? .18f : (MenuWanted() ? 1.5f : .45f));
        approach(battle,battleTarget,phase==Phase::Ending ? .18f : .9f);
        /** @details （詳細）提示後0.35秒は余韻を残し、1.5秒で登場、遷移前0.5秒で完全に消す。 */
        approach(victory,VictoryWanted() ? settings.victory : 0,VictoryWanted() ? 1.5f : .5f);
        approach(defeat,DefeatWanted() ? settings.defeat : 0,DefeatWanted() ? 1.5f : .5f);
    }
    bool MenuWanted() const {return phase==Phase::Menu || phase==Phase::Drawing;}
    bool BattleWanted() const {return phase==Phase::Countdown || phase==Phase::Battle;}
    float MenuGain() const {return menu.value;}
    float BattleGain() const {return battle.value;}
    bool VictoryWanted() const {return phase==Phase::ResultVictory && age>=.35;}
    bool DefeatWanted() const {return phase==Phase::ResultDefeat && age>=.35;}
    float VictoryGain() const {return victory.value;}
    float DefeatGain() const {return defeat.value;}
    bool ResultSilent() const {return victory.value==0 && defeat.value==0;}
private:
    /** @brief （概要）目標が変わった瞬間の音量と経過時間を保持し、指定時間で正確に到達させる。 */
    struct Envelope {float value=0,from=0,target=0,elapsed=0;};
    Phase phase=Phase::Silent;
    double age=0;
    Envelope menu,battle,victory,defeat;
};
