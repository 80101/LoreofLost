#include "../gameplay/battle/CombatFeedback.h"
#include <cassert>
#include <iostream>

/** @brief （概要）描画やゲーム起動なしで、Qの成否通知が戦闘結果と食い違わないことを確認する。
 * @return （戻り値）全検証を通過した場合は0。 */
int main()
{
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
