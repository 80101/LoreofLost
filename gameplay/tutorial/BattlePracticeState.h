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
    enum class Step { Inactive, Move, Territory, AutoAttack, Q, Spacing, Resource, Complete };
    Step step=Step::Inactive;
    float successRemaining=0, counterRemaining=0;
    bool enteredEnemyTerritory=false; ///< @brief （概要）陣地課題で敵陣へ入った記録。戻るだけでは成功させない。
    /** @brief （概要）移動から練習を開始・再開始する。 */
    void Start(){step=Step::Move;successRemaining=counterRemaining=0;enteredEnemyTerritory=false;}
    /** @brief （概要）練習を終了し、本番へ状態を持ち越さない。 */
    void Stop(){step=Step::Inactive;successRemaining=counterRemaining=0;enteredEnemyTerritory=false;}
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
    /** @brief （概要）成功表示と反撃猶予を秒単位で進める。
     * @param seconds （引数）一時停止を除く経過秒数。 */
    void Advance(float seconds){
        const float dt=std::isfinite(seconds) ? (std::max)(0.f,seconds) : 0.f;
        counterRemaining=(std::max)(0.f,counterRemaining-dt);
        if(successRemaining>0){successRemaining=(std::max)(0.f,successRemaining-dt);if(successRemaining==0){step=static_cast<Step>(static_cast<int>(step)+1);counterRemaining=0;}}
    }
    /** @brief （概要）指定地点へ実際に到達した時だけ移動を成功にする。 */
    void ReachedGoal(){if(step==Step::Move)Succeed();}
    /** @brief （概要）実際のキャラクター命中を採点する。
     * @param q （引数）Q命中ならtrue、通常攻撃ならfalse。 */
    void PlayerHit(bool q){if((step==Step::AutoAttack&&!q)||(step==Step::Q&&q)||(step==Step::Spacing&&!q&&counterRemaining>0))Succeed();}
    /** @brief （概要）敵Qを動いて回避した時に反撃の猶予を作る。
     * @param moved （引数）発射時の狙い位置から実際に離れたか。 */
    void DodgedQ(bool moved){if(step==Step::Spacing&&moved&&successRemaining==0)counterRemaining=7.f;}
    /** @brief （概要）被弾時は回避成功を取り消す。敗北にはしない。 */
    void EnemyHit(){if(step==Step::Spacing)counterRemaining=0;}
    /** @brief （概要）実際の資源取得で最後の課題を成功にする。 */
    void CollectedResource(){if(step==Step::Resource)Succeed();}
private:
    /** @brief （概要）次の段階へ直行せず、1秒の成功表示を一度だけ開始する。 */
    void Succeed(){if(successRemaining==0)successRemaining=1.f;}
};
