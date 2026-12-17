/** @file
 * @brief （概要）チュートリアルの段階・成功条件・再練習の状態。
 */
#pragma once
#include <algorithm>
#include <cmath>

/** @brief （概要）1対1の実際の操作結果だけで進む練習の状態機械。描画・保存・本番AIから独立する。 */
class BattlePracticeState {
public:
    static constexpr float MoveGoalRadius=18.f; ///< @brief （概要）移動練習の到達半径。単位はXZ平面のワールド単位。判定と案内リングで共用する。
    /** @brief （概要）課題の実行順。Spacingは敵Qの回避後に反撃、NormalSpacingは通常攻撃の準備を射程離脱で中止させて反撃する課題。 */
    enum class Step { Inactive, Move, Wall, Territory, AutoAttack, Q, Spacing, NormalSpacing, Flower, Resource, Complete };
    Step step=Step::Inactive;
    float successRemaining=0, counterRemaining=0; ///< @brief （概要）成功表示と反撃猶予の残り実秒数。課題進行はスロー適用前の時間を受け取り、メニュー停止中は更新しない。
    int successes=0; ///< @brief （概要）現在の課題で完了した独立した成功の回数。配置のリセットでは保持し、課題変更・再練習・終了で0に戻す。
    bool enteredEnemyTerritory=false; ///< @brief （概要）陣地課題で敵陣へ入った記録。戻るだけでは成功させない。
    /** @brief （概要）移動から練習を開始・再開始する。 */
    void Start(){step=Step::Move;successRemaining=counterRemaining=0;successes=0;enteredEnemyTerritory=false;}
    /** @brief （概要）練習を終了し、本番へ状態を持ち越さない。 */
    void Stop(){step=Step::Inactive;successRemaining=counterRemaining=0;successes=0;enteredEnemyTerritory=false;}
    /** @brief （概要）敵陣への侵入後、陣地の外へ戻った実際の位置から課題を採点する。
     * @param inside （引数）本番と同じ境界判定で敵陣内ならtrue。ダメージを待つ必要はない。 */
    void ObserveTerritory(bool inside){
        if(step!=Step::Territory || successRemaining>0)return;
        if(inside)enteredEnemyTerritory=true;
        else if(enteredEnemyTerritory)Succeed();
    }
    /** @brief （概要）練習中は陣地課題の未完了時だけダメージと警告を有効にする。
     * @param configured （引数）本番の設定値。練習用の上書きを保存値へ書き込まない。 */
    bool TerritoryDamageEnabled(bool configured) const{return Active() ? step==Step::Territory&&successRemaining==0 : configured;}
    /** @brief （概要）練習中か確認する。
     * @return （戻り値）完了画面を含む練習中ならtrue。 */
    bool Active() const{return step!=Step::Inactive;}
    /** @brief （概要）回避・離脱から反撃までを身につける二つの課題だけ2回、他は1回で完了する。
     * @return （戻り値）現在の課題に必要な成功回数。保存設定には含めない。 */
    int RequiredSuccesses() const{return step==Step::Spacing||step==Step::NormalSpacing ? 2 : 1;}
    /** @brief （概要）成功表示と反撃猶予を秒単位で進める。
     * @param seconds （引数）スロー適用前の実秒数。メニュー停止中は呼び出さず、戦闘時計とは区別する。 */
    void Advance(float seconds){
        const float dt=std::isfinite(seconds) ? (std::max)(0.f,seconds) : 0.f;
        counterRemaining=(std::max)(0.f,counterRemaining-dt);
        if(successRemaining>0){
            successRemaining=(std::max)(0.f,successRemaining-dt);
            if(successRemaining==0){
                /** @details （詳細）1回目は同じ課題を維持し、シーン側で安全な開始配置へ戻す。成功表示中の追撃は追加の成功に数えない。 */
                if(successes>=RequiredSuccesses()){step=static_cast<Step>(static_cast<int>(step)+1);successes=0;}
                counterRemaining=0;
            }
        }
    }
    /** @brief （概要）指定地点へ実際に到達した時だけ移動を成功にする。 */
    void ReachedGoal(){if(step==Step::Move||step==Step::Wall)Succeed();}
    /** @brief （概要）実際のキャラクター命中を採点する。
     * @param q （引数）Q命中ならtrue、通常攻撃ならfalse。 */
    void PlayerHit(bool q){if((step==Step::AutoAttack&&!q)||(step==Step::Q&&q)||((step==Step::Spacing||step==Step::NormalSpacing)&&!q&&counterRemaining>0))Succeed();}
    /** @brief （概要）敵Qを動いて回避した時に反撃の猶予を作る。
     * @param moved （引数）発射時の狙い位置から実際に離れたか。 */
    /** @details （詳細）7は回避から通常矢の命中まで許す実秒数。Qや移動の速度ではなく、練習の採点猶予。 */
    void DodgedQ(bool moved){if(step==Step::Spacing&&moved&&successRemaining==0)counterRemaining=7.f;}
    /** @brief （概要）被弾時は今回の反撃猶予を取り消す。完了済みの成功回数は保持し、練習の敗北判定には使わない。 */
    void EnemyHit(){if(step==Step::Spacing||step==Step::NormalSpacing)counterRemaining=0;}
    /** @brief （概要）実際の資源取得で最後の課題を成功にする。 */
    void CollectedResource(){if(step==Step::Resource)Succeed();}
    /** @brief （概要）射程外への離脱による通常攻撃の実キャンセルから、7秒の反撃猶予を開始する。 */
    void EscapedNormalAttack(){if(step==Step::NormalSpacing&&successRemaining==0)counterRemaining=7.f;}
    /** @brief （概要）通常矢による花の取得でHPが実際に回復した時だけ成功する。 */
    void CollectedFlower(){if(step==Step::Flower)Succeed();}
    /** @brief （概要）通常対戦と、練習の通常攻撃スペーシング課題で成功演出・特典を許可する。他の課題は除外し、保存値は変更しない。 */
    bool SpacingEffectsAllowed() const{return !Active()||step==Step::NormalSpacing;}
    /** @brief （概要）練習時の最大HP。回復課題ではHP設定が低くても50回復を体験できる余地を確保する。
     * @param configured （引数）本番の最大HP。単位はHP。 */
    int PlayerMaxHP(int configured) const{return step==Step::Flower ? (std::max)(100,configured) : configured;}
    static constexpr float FlowerGrowSeconds=3.f; ///< @brief （概要）花課題だけの初回・再開花秒数。開花前の2秒の光を省略しない。
private:
    /** @brief （概要）1回の実成功を記録し、1秒の表示を挟む。反撃猶予を消費して同じ回避からの連続命中を二重計上しない。 */
    /** @details （詳細）successRemainingの1は成功を読めるようにする実秒数。成功数は即時記録し、移動・攻撃の再配置はシーン更新側で表示後に行う。 */
    void Succeed(){if(successRemaining==0){++successes;successRemaining=1.f;counterRemaining=0;}}
};
