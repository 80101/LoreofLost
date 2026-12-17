/** @file
 * @brief （概要）命中・空振り・スペーシング成功の演出・特典の時間と状態を検証するテスト。
 */
#include "../gameplay/battle/CombatFeedback.h"
#include "../gameplay/battle/SpacingSuccessFeedback.h"
#include "../gameplay/battle/SpacingSuccessBonus.h"
#include <cmath>
#include <cassert>
#include <iostream>
#include <limits>

/** @brief （概要）描画やゲーム起動なしで、Qの成否通知が戦闘結果と食い違わないことを確認する。
 * @return （戻り値）全検証を通過した場合は0。 */
int main()
{
    /** @details （詳細）旧設定の初期表示を保ち、通常矢・Qと膜・火花の寸法・濃さ・寿命を独立して扱う。 */
    SpacingSuccessBonusSettings appearanceSettings;
    assert(appearanceSettings.invulnerabilityRingEnabled);
    assert(appearanceSettings.guardAppearance[0].membrane.seconds==.20f && appearanceSettings.guardAppearance[1].sparks.seconds==.26f);
    auto& arrowAppearance=appearanceSettings.guardAppearance[0];
    arrowAppearance.membrane={2.f,.3f,.1f};arrowAppearance.sparks={.5f,.8f,1.2f};
    assert(arrowAppearance.Lifetime(true,true)==1.2f && arrowAppearance.Lifetime(true,false)==.1f);
    assert(arrowAppearance.Lifetime(false,true)==1.2f && arrowAppearance.Lifetime(false,false)==0);
    auto validAppearance=appearanceSettings.Validated();
    assert(validAppearance.guardAppearance[0].membrane.scale==2.f && validAppearance.guardAppearance[0].sparks.opacity==.8f);
    assert(validAppearance.guardAppearance[1].membrane.scale==1.f && validAppearance.guardAppearance[1].membrane.seconds==.26f);
    appearanceSettings.guardAppearance[1].membrane={-1,2,std::numeric_limits<float>::quiet_NaN()};
    validAppearance=appearanceSettings.Validated();
    assert(validAppearance.guardAppearance[1].membrane.scale==.1f && validAppearance.guardAppearance[1].membrane.opacity==1 && validAppearance.guardAppearance[1].membrane.seconds==.26f);
    /** @details （詳細）同時防御・連続防御の音を抑え、実時間で復帰する。無効な経過値と再戦も検査する。 */
    CombatFeedback::GuardSoundGate guard;
    assert(guard.TryPlay());assert(!guard.TryPlay());
    guard.Advance(.099f);assert(!guard.TryPlay());guard.Advance(.002f);assert(guard.TryPlay());
    guard.Advance(std::numeric_limits<float>::quiet_NaN());assert(!guard.TryPlay());
    guard.Reset();assert(guard.TryPlay());
    for(int fps:{60,120,144}) {
        guard.Reset();assert(guard.TryPlay());
        for(int i=0;i<fps;++i)guard.Advance(1.f/fps);
        assert(guard.TryPlay());assert(!guard.TryPlay());
    }
    /** @details （詳細）無敵の表示だけが開始・終了でフェードし、膜と火花の設定が効果を変えない。 */
    SpacingSuccessBonus glow;SpacingSuccessBonusSettings glowSettings;glowSettings.invulnerabilityEnabled=true;
    glowSettings.guardMembraneEnabled=glowSettings.guardSparksEnabled=false;
    glowSettings.invulnerabilityRingEnabled=false;
    glow.Configure(glowSettings);glow.Grant();assert(glow.Invulnerable() && glow.InvulnerabilityGlow()==0);
    glow.Advance(.05);assert(glow.InvulnerabilityGlow()>.99f);
    glow.Advance(.14);assert(glow.Invulnerable() && glow.InvulnerabilityGlow()<.15f);
    glow.Advance(.02);assert(!glow.Invulnerable() && glow.InvulnerabilityGlow()==0);
    /** @details （詳細）推奨初期値・期限・更新・発射時消費と再付与の分離をGPUなしで検証する。 */
    SpacingSuccessBonus bonus;SpacingSuccessBonusSettings bonusSettings;
    bonus.Configure(bonusSettings);bonus.Grant();assert(!bonus.Invulnerable() && bonus.Multiplier()==1.25f);
    const auto first=bonus.Generation();bonus.Advance(.3);bonus.Grant();bonus.Consume(first);
    assert(bonus.AttackReady() && bonus.Multiplier()==1.25f);
    const auto second=bonus.Generation();bonus.Consume(second);assert(!bonus.AttackReady());
    bonus.Grant();const auto beforeReset=bonus.Generation();bonus.Reset();bonus.Configure(bonusSettings);bonus.Grant();
    bonus.Consume(beforeReset);assert(bonus.AttackReady());
    bonusSettings.invulnerabilityEnabled=true;bonus.Configure(bonusSettings);bonus.Grant();
    assert(bonus.Invulnerable() && !bonus.Invulnerable(.01)); // 成功前の接触を遡って防がない。
    bonus.Advance(.1);assert(bonus.Invulnerable());bonus.Grant();bonus.Advance(.15);assert(bonus.Invulnerable());
    bonus.Advance(.1);assert(!bonus.Invulnerable());bonus.Grant();assert(bonus.Invulnerable(.1));
    assert(!bonus.Invulnerable(.02)); // 期限切れと再付与の間の隙間は無敵ではない。
    bonus.Configure(bonusSettings,false);assert(!bonus.Invulnerable() && !bonus.AttackReady());
    for(int fps:{60,120,144}) {
        bonus.Reset();bonus.Configure(bonusSettings);bonus.Grant();
        for(int i=0;i<fps+1;++i)bonus.Advance(1./fps);
        assert(!bonus.Invulnerable() && !bonus.AttackReady());
    }
    /** @details （詳細）練習除外・連打制限・強調の独立待ち時間・再戦リセットを検査する。 */
    SpacingSuccessFeedback spacing;
    assert(!spacing.Trigger(false)); assert(spacing.Desaturation()==0);
    assert(spacing.Trigger(true)); assert(!spacing.Trigger(true));
    spacing.Advance(1.01f); assert(spacing.Trigger(true));
    assert(spacing.Desaturation()==0); // 基本反応の復帰後も8秒間はスローを重ねない。
    spacing.Advance(7.01f); assert(spacing.Trigger(true)); assert(spacing.Desaturation()>0);
    spacing.Reset(); assert(spacing.Visible()==0 && spacing.Desaturation()==0);
    /** @details （詳細）60・120・144fpsと長い1更新でスローの総時間が一致し、演出が自分のスローで長引かない。 */
    for (int fps:{60,120,144}) {
        spacing.Reset(); spacing.Trigger(true);
        float elapsed=0;
        for(int frame=0;frame<fps;++frame)elapsed+=spacing.Advance(1.f/fps);
        assert(std::abs(elapsed-(1.f-.55f*(.10f+.14f*.5f)))<.00001f);
        assert(spacing.Visible()==0 && spacing.Desaturation()==0);
    }
    spacing.Reset(); spacing.Trigger(true);
    assert(std::abs(spacing.Advance(1.f)-(1.f-.55f*.17f))<.00001f);
    /** @details （詳細）スローと減彩度の個別OFF、全体OFF、0秒復帰でも停止・ゼロ除算を起こさない。 */
    SpacingSuccessSettings settings;
    settings.slowEnabled=false;spacing.Reset();spacing.Configure(settings);spacing.Trigger(true);
    assert(std::abs(spacing.Advance(.05f)-.05f)<.000001f && spacing.Desaturation()>0);
    settings.enabled=false;spacing.Configure(settings);
    assert(spacing.Visible()==0 && spacing.Desaturation()==0 && !spacing.Trigger(true));
    settings={};settings.desaturationEnabled=false;settings.holdSeconds=.2f;settings.recoverySeconds=0;settings.slowScale=.5f;
    spacing.Reset();spacing.Configure(settings);spacing.Trigger(true);
    assert(spacing.Desaturation()==0 && std::abs(spacing.Advance(1)-.9f)<.000001f);
    /** @details （詳細）リングと文字の別寿命、個別待ち時間、非有限な保存値の補正を確認する。 */
    settings={};settings.ringSeconds=.1f;settings.textSeconds=1.2f;settings.basicInterval=.2f;
    spacing.Reset();spacing.Configure(settings);spacing.Trigger(true);assert(spacing.Visible()==1.2f);
    spacing.Advance(.25f);assert(spacing.Trigger(true));assert(spacing.Desaturation()==0);
    settings.ringScale=-10;settings.volume=10;settings.slowScale=std::numeric_limits<float>::quiet_NaN();
    const auto validated=settings.Validated();
    assert(validated.ringScale==.1f && validated.volume==1 && validated.slowScale==.45f);
    CombatFeedback::QOutcomes outcomes;
    /** @details （詳細）発射直後のフレームで最終区間に命中しても、空振りにしない。 */
    outcomes.Begin(10); outcomes.Succeed(10); assert(!outcomes.Finish(10));
    /** @details （詳細）途中フレームの命中を、飛翔終了まで保持する。 */
    outcomes.Begin(11); outcomes.Succeed(11);
    outcomes.Begin(12); assert(outcomes.Finish(12)); assert(!outcomes.Finish(11));
    /** @details （詳細）接触しても相手が先に取得した資源は成功を登録しない。 */
    outcomes.Begin(13); assert(outcomes.Finish(13));
    /** @details （詳細）資源取得のみ・キャラクター命中のみ・両方成功のいずれも空振りではない。 */
    for (int hits:{1,2}) {
        outcomes.Begin(20);
        for (int i=0;i<hits;++i) outcomes.Succeed(20);
        assert(!outcomes.Finish(20));
    }
    /** @details （詳細）相手と自分のQが同時に飛んでも結果を混同せず、通常矢や未登録の結果は無視する。 */
    outcomes.Begin(30); outcomes.Begin(31); outcomes.Succeed(31); outcomes.Succeed(999);
    assert(outcomes.Finish(30)); assert(!outcomes.Finish(31)); assert(!outcomes.Finish(999));
    /** @details （詳細）二重終了・再登録・試合終了や再戦の破棄で誤通知しない。 */
    assert(!outcomes.Finish(30));
    outcomes.Begin(40); outcomes.Succeed(40); outcomes.Begin(40); assert(!outcomes.Finish(40));
    outcomes.Begin(50); outcomes.Clear(); assert(!outcomes.Finish(50));
    outcomes.Begin(50); assert(outcomes.Finish(50));
    /** @details （詳細）60・120・144fps相当で、命中が早い場合も最終フレームの場合も同じ結果になる。 */
    for (int fps:{60,120,144}) for (int hitFrame:{-1,0,fps-1}) {
        outcomes.Begin(60);
        for (int frame=0;frame<fps;++frame) if (frame==hitFrame) outcomes.Succeed(60);
        assert(outcomes.Finish(60)==(hitFrame<0));
    }
    std::cout<<"Combat feedback outcome tests passed.\n";
}
