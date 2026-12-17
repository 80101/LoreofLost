/** @file
 * @brief （概要）BGMのシーン別選曲・遷移・音量・ループ設定を検証するテスト。
 */
#include "../system/audio/BgmState.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <fstream>
#include <cstdint>
#include <cstring>
#include <sstream>

/** @brief （概要）ゲーム・音声出力を起動せず、場面遷移と既存ローダーに渡すPCM WAVを確認する。 */
int main() {
    using Phase=BgmState::Phase;
    for(const int fps:{60,120,144}) {
        BgmState state; BgmState::Volumes volumes;
        const auto advance=[&](double seconds) {for(int i=0;i<static_cast<int>(seconds*fps);++i) state.Advance(1./fps,volumes);};
        state.SetPhase(Phase::Menu); advance(2);
        assert(std::abs(state.MenuGain()-volumes.menu)<.0001f);
        state.SetPhase(Phase::Drawing); advance(1);
        assert(state.MenuWanted() && std::abs(state.MenuGain()-volumes.menu*.55f)<.0001f);
        state.SetPhase(Phase::Menu); advance(2);
        assert(std::abs(state.MenuGain()-volumes.menu)<.0001f);
        state.SetPhase(Phase::Silent); advance(.6);
        assert(state.MenuGain()==0 && state.BattleGain()==0);
        state.SetPhase(Phase::Countdown); advance(1);
        assert(std::abs(state.BattleGain()-volumes.battle*.22f)<.0001f);
        state.SetPhase(Phase::Battle); advance(.5);
        assert(std::abs(state.BattleGain()-volumes.battle*.22f)<.0001f);
        // @details （詳細）毎フレーム同じ場面を通知しても、開戦音を待つ時計を巻き戻さない。
        for(int i=0;i<fps*2;++i) {state.SetPhase(Phase::Battle); state.Advance(1./fps,volumes);}
        assert(std::abs(state.BattleGain()-volumes.battle)<.0001f);
        state.SetPhase(Phase::Ending); advance(.3);
        assert(state.BattleGain()==0);
        state.SetPhase(Phase::Silent); advance(1);
        assert(state.BattleGain()==0 && !state.BattleWanted());
        state.SetPhase(Phase::Countdown); advance(1);
        assert(state.BattleWanted() && state.BattleGain()>0);
        volumes={0,0}; advance(2); assert(state.BattleGain()==0 && state.MenuGain()==0);
        state.Advance(std::numeric_limits<double>::quiet_NaN(),volumes);
        assert(std::isfinite(state.BattleGain()));
        volumes={.24f,.2f,.31f,.13f};
        state.SetPhase(Phase::ResultVictory); advance(.25);
        assert(!state.VictoryWanted() && state.VictoryGain()==0 && state.DefeatGain()==0);
        advance(2);
        assert(state.VictoryWanted() && std::abs(state.VictoryGain()-.31f)<.0001f && state.DefeatGain()==0);
        // @details （詳細）毎フレームの通知・設定変更でも勝敗の曲を混同しない。
        state.SetPhase(Phase::ResultVictory); volumes.defeat=.75f; advance(.5);
        assert(std::abs(state.VictoryGain()-.31f)<.0001f && state.DefeatGain()==0);
        state.SetPhase(Phase::ResultExit); advance(.25);
        assert(!state.ResultSilent() && state.VictoryGain()>0 && state.VictoryGain()<.31f);
        advance(.4); assert(state.ResultSilent());
        state.SetPhase(Phase::Menu); advance(2);
        assert(state.ResultSilent() && std::abs(state.MenuGain()-volumes.menu)<.0001f);
        state.SetPhase(Phase::Silent); advance(1);
        state.SetPhase(Phase::ResultDefeat); advance(2.5);
        assert(state.DefeatWanted() && state.VictoryGain()==0 && std::abs(state.DefeatGain()-.75f)<.0001f);
        state.SetPhase(Phase::ResultExit); advance(.6); assert(state.ResultSilent());
        state.SetPhase(Phase::Countdown); advance(1);
        assert(state.BattleWanted() && state.ResultSilent());
        state.SetPhase(Phase::ResultVictory); volumes.victory=0; advance(2); assert(state.VictoryGain()==0);
    }
    std::istringstream oldSettings("1 0.12 0.34");
    const auto migrated=BgmState::Volumes::Read(oldSettings);
    assert(migrated.menu==.12f && migrated.battle==.34f && migrated.victory==.24f && migrated.defeat==.18f);
    std::stringstream settings; BgmState::Volumes{.11f,.22f,.33f,.44f}.Write(settings);
    const auto restored=BgmState::Volumes::Read(settings);
    assert(restored.menu==.11f && restored.battle==.22f && restored.victory==.33f && restored.defeat==.44f);
    std::istringstream broken("2 0.1"); assert(BgmState::Volumes::Read(broken).victory==.24f);
    const auto invalid=BgmState::Volumes{std::numeric_limits<float>::quiet_NaN(),2}.Validated();
    assert(invalid.menu==.24f && invalid.battle==1);
    const char* paths[]={"sound/BGM/ScottBuckley/sanctuary_loop.wav","sound/BGM/ScottBuckley/legionnaire2022_loop.wav",
        "sound/BGM/ScottBuckley/Result/the_restoration.wav","sound/BGM/ScottBuckley/Result/solace.wav"};
    for(const auto* path:paths) {
        std::ifstream in(path,std::ios::binary|std::ios::ate); assert(in);
        const auto length=in.tellg(); in.seekg(0);
        char header[44]{}; in.read(header,sizeof(header)); assert(in);
        const auto u16=[&](int offset) {uint16_t value=0;std::memcpy(&value,header+offset,2);return value;};
        const auto u32=[&](int offset) {uint32_t value=0;std::memcpy(&value,header+offset,4);return value;};
        assert(std::memcmp(header,"RIFF",4)==0 && std::memcmp(header+8,"WAVEfmt ",8)==0);
        assert(u32(16)==16 && u16(20)==1 && u16(22)==2 && u32(24)==44100 && u16(34)==16);
        assert(u16(32)==4 && u32(28)==176400 && std::memcmp(header+36,"data",4)==0);
        assert(u32(4)+8==length && u32(40)+44==length && u32(40)%4==0);
        const double seconds=u32(40)/176400.; assert(seconds>60);
        std::cout<<path<<": PCM WAV 44100 Hz / stereo / 16-bit / "<<seconds<<" s\n";
    }
    std::cout<<"BGM transitions (60/120/144 fps), result delay/fades, independent win/loss, settings migration, restart, mute and PCM WAV validation passed. No game or audio output started.\n";
}
