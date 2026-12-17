/** @file
 * @brief （概要）勝敗決着の登場・表示・退場・音の段階を検証するテスト。
 */
#include "../gameplay/battle/BattleEndingTimeline.h"
#include <cassert>
#include <iostream>
#include <limits>

/** @brief （概要）表示時間を変えても音が対応段階で1度ずつ鳴り、暗転で無音になることを検証する。
 * @param settings （引数）登場・保持・退場時間と音量の設定。
 * @param won （引数）勝利ならtrue。
 * @param fps （引数）仮想フレームレート。 */
void VerifyAudio(const BattleEndingSettings& settings,bool won,int fps)
{
    BattleEndingTimeline audio;
    audio.Configure(settings,won);
    assert(audio.ConsumeAudioCue(settings,won)==BattleEndingTimeline::AudioCue::Decision);
    assert(audio.ConsumeAudioCue(settings,won)==BattleEndingTimeline::AudioCue::None);
    const double revealAt=settings.enterSeconds*BattleEndingTimeline::RevealStart/BattleEndingSettings::Defaults(won).enterSeconds;
    const double chimeAt=settings.enterSeconds*BattleEndingTimeline::TextRevealStart(won)/BattleEndingSettings::Defaults(won).enterSeconds;
    int lastCue=0;
    float previousGain=1;
    while (audio.Elapsed()<audio.TotalSeconds()+1.0/fps) {
        audio.Advance(1.0/fps);
        const auto cue=audio.ConsumeAudioCue(settings,won);
        if (cue!=BattleEndingTimeline::AudioCue::None) {
            assert(static_cast<int>(cue)==lastCue+1);
            lastCue=static_cast<int>(cue);
            const double expected=cue==BattleEndingTimeline::AudioCue::Reveal ? revealAt : chimeAt;
            assert(audio.Elapsed()+.000001>=expected && audio.Elapsed()<expected+1.0/fps+.000001);
        }
        assert(audio.ConsumeAudioCue(settings,won)==BattleEndingTimeline::AudioCue::None);
        assert(audio.AudioGain()>=0 && audio.AudioGain()<=previousGain);
        previousGain=audio.AudioGain();
    }
    assert(lastCue==2 && audio.AudioGain()==0);
    /** @details （詳細）暗転後に時間を延長しても音を再び大きくせず、再戦でのみ再生状態を戻す。 */
    auto extended=settings; extended.holdSeconds+=5;
    audio.Configure(extended,won);
    assert(audio.ConsumeAudioCue(extended,won)==BattleEndingTimeline::AudioCue::None && audio.AudioGain()==0);
    audio.Reset(); audio.Configure(settings,won);
    assert(audio.ConsumeAudioCue(settings,won)==BattleEndingTimeline::AudioCue::Decision && audio.AudioGain()==1);
}

/** @brief （概要）ゲームを起動せず、暗転の画面提示と死亡モーションの両方を待つ遷移条件を検証する。
 * @return （戻り値）すべての検証に通過すると0。 */
int main()
{
    for (int fps:{60,120,144}) {
        BattleEndingTimeline timeline;
        assert(timeline.Fade()==0 && !timeline.CanLeave(true));
        for (int frame=0;frame<fps*3;++frame) {
            timeline.Advance(1.0/fps);
            if (timeline.Fade()<1) {
                timeline.Presented(true);
                assert(!timeline.CanLeave(true));
            } else {
                assert(!timeline.CanLeave(true));
                timeline.Presented(false); assert(!timeline.CanLeave(true));
                timeline.Presented(true);
                assert(!timeline.CanLeave(false));
                assert(timeline.CanLeave(true));
                break;
            }
        }
        assert(timeline.CanLeave(true));
        assert(timeline.Elapsed()>=BattleEndingTimeline::Duration);
        assert(timeline.Elapsed()<BattleEndingTimeline::Duration+1.0/fps+.00001);
        timeline.Reset(); assert(!timeline.CanLeave(true) && timeline.Fade()==0);
    }
    /** @details （詳細）ロードやフレーム停止で経過時間が飛んでも、黒画面を実際に提示する前には遷移しない。 */
    BattleEndingTimeline stalled;
    stalled.Advance(10); assert(stalled.Fade()==1 && !stalled.CanLeave(true));
    stalled.Presented(true); assert(stalled.CanLeave(true));
    stalled.Reset();
    stalled.Advance(-1); stalled.Advance(std::numeric_limits<double>::quiet_NaN());
    stalled.Advance(std::numeric_limits<double>::infinity()); assert(stalled.Elapsed()==0);
    /** @details （詳細）保持時間ゼロや長い表示時間でも、各段階の境界と遷移の待ち条件をそろえる。 */
    for (bool won:{true,false}) for (const auto& configured:{BattleEndingSettings::Defaults(won),
        BattleEndingSettings{0,1,.15f,0,.15f},BattleEndingSettings{2,2.5f,3.f,1.75f,.9f}})
    {
        const auto settings=configured.Validated(won),base=BattleEndingSettings::Defaults(won);
        const double enter=settings.enterSeconds,hold=settings.holdSeconds,exit=settings.exitSeconds;
        assert(std::abs(settings.VisualTime(enter,won)-(hold>0 ? base.enterSeconds : 1.42f))<.00001);
        assert(std::abs(settings.VisualTime(enter+hold,won)-1.42f)<.00001);
        assert(std::abs(settings.VisualTime(enter+hold+exit,won)-1.85f)<.00001);
        for (int fps:{60,120,144}) {
            VerifyAudio(settings,won,fps);
            BattleEndingTimeline adjusted;
            adjusted.Configure(settings,won);
            assert(std::abs(adjusted.TotalSeconds()-(enter+hold+exit))<.00001);
            for (int frame=0;frame<fps*20;++frame) {
                adjusted.Advance(1.0/fps);
                if (adjusted.Fade()<1) {adjusted.Presented(true); assert(!adjusted.CanLeave(true));}
                else {
                    assert(!adjusted.CanLeave(true));
                    adjusted.Presented(true);
                    assert(!adjusted.CanLeave(false) && adjusted.CanLeave(true));
                    adjusted.Configure(settings,won); assert(adjusted.CanLeave(true));
                    auto changed=settings; changed.holdSeconds+=.5f;
                    adjusted.Configure(changed,won); assert(!adjusted.CanLeave(true));
                    break;
                }
            }
        }
    }
    /** @details （詳細）処理遅延では現在段階だけを通知し、過去の音をまとめて鳴らさない。 */
    const auto victory=BattleEndingSettings::Defaults(true);
    BattleEndingTimeline skipped;
    skipped.Configure(victory,true);
    assert(skipped.ConsumeAudioCue(victory,true)==BattleEndingTimeline::AudioCue::Decision);
    skipped.Advance(.7);
    assert(skipped.ConsumeAudioCue(victory,true)==BattleEndingTimeline::AudioCue::Chime);
    auto slowed=victory; slowed.enterSeconds=3;
    skipped.Configure(slowed,true);
    assert(skipped.ConsumeAudioCue(slowed,true)==BattleEndingTimeline::AudioCue::None);
    skipped.Advance(2);
    assert(skipped.ConsumeAudioCue(slowed,true)==BattleEndingTimeline::AudioCue::None);
    skipped.Reset(); skipped.Configure(victory,true); skipped.Advance(10);
    assert(skipped.ConsumeAudioCue(victory,true)==BattleEndingTimeline::AudioCue::None && skipped.AudioGain()==0);
    /** @details （詳細）音量0でも段階通知を消費するため、音量復帰で鳴り直さない。 */
    auto muted=victory; muted.volume=0;
    skipped.Reset(); skipped.Configure(muted,true);
    assert(skipped.ConsumeAudioCue(muted,true)==BattleEndingTimeline::AudioCue::Decision);
    assert(skipped.ConsumeAudioCue(victory,true)==BattleEndingTimeline::AudioCue::None);
    /** @details （詳細）保存値が不正でも終了不能な時間や不正な拡縮・音量を持ち込まない。 */
    auto invalid=BattleEndingSettings::Defaults(false);
    invalid.blurStrength=std::numeric_limits<float>::quiet_NaN();
    invalid.popScale=std::numeric_limits<float>::infinity();
    invalid.enterSeconds=0; invalid.holdSeconds=-1; invalid.exitSeconds=-100;
    invalid.volume=std::numeric_limits<float>::quiet_NaN();
    const auto valid=invalid.Validated(false);
    assert(valid.blurStrength==1 && valid.popScale==BattleEndingSettings::Defaults(false).popScale);
    assert(valid.enterSeconds==.15f && valid.holdSeconds==0 && valid.exitSeconds==.15f);
    assert(valid.volume==.85f);
    invalid.volume=-1; assert(invalid.Validated(false).volume==0);
    invalid.volume=2; assert(invalid.Validated(false).volume==1);
    std::cout<<"Battle ending presentation, configurable audio timing, fade, replay and volume tests passed at 60, 120 and 144 fps.\n";
}
