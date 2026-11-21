/** @file
 * @brief （概要）守備敵の待機・追跡・攻撃・帰還の状態遷移とパラメータ。
 */
#pragma once

/** @brief （概要）探索フィールド専用の守備AI。1対1のAIとは独立して状態を管理する。 */
namespace FieldGuardianAi
{
    enum class State { Idle, Chase, Attack, Return }; ///< @brief （概要）待機・追跡・攻撃・帰還。
    enum class ReturnReason { None, Timeout, Leash, NoPath }; ///< @brief （概要）帰還を始めた理由。
    /** @brief （概要）敵ごとに調整・保存する行動条件。距離はワールド単位、時間は秒。 */
    struct Settings
    {
        float vision=300; ///< @brief （概要）待機中にプレイヤーを発見する水平距離。
        float speed=110; ///< @brief （概要）追跡と帰還の移動速度。
        float chaseSeconds=8; ///< @brief （概要）追跡と攻撃を通算した最大時間。
        float leash=400; ///< @brief （概要）守る建造物から離れてよい距離。
        float arrival=3; ///< @brief （概要）待機場所に戻ったとみなす距離。
        float repathSeconds=0.5f; ///< @brief （概要）追跡経路の更新・失敗時の再試行の最短間隔。
        float repathDistance=25; ///< @brief （概要）経路更新を必要とする対象の移動量。
    };
    /** @brief （概要）描画や経路探索を知らなくても遷移を判断できる観測値。 */
    struct Context
    {
        bool active=false; ///< @brief （概要）攻略順と設定上、現在この敵が行動してよいか。
        bool attackLocked=false; ///< @brief （概要）確定済み攻撃を終えるまで待つ必要があるか。
        bool pathFailed=false; ///< @brief （概要）追跡先への経路を探し切ったが到達不能だったか。
        float playerDistance=0,structureDistance=0,homeDistance=0,attackRange=0; ///< @brief （概要）遷移に使う水平距離と射程。
    };
    /** @brief （概要）現在状態と追跡時間を保持し、全遷移をUpdate一か所で決める。 */
    struct Machine
    {
        State state=State::Idle; ///< @brief （概要）現在の行動状態。
        ReturnReason reason=ReturnReason::None; ///< @brief （概要）最新の帰還理由。到着までは保持する。
        float elapsed=0; ///< @brief （概要）追跡と攻撃を切り替えてもリセットしない追跡時間。
        /** @brief （概要）優先条件、帰還ロック、通常遷移の順に次の状態を決める。
         * @param dt （引数）今回の経過秒数。
         * @param settings （引数）この敵の設定。
         * @param context （引数）今回の観測値。
         * @details （詳細）帰還から出られるのは到着時だけ。行動無効中も帰還状態そのものは消さない。 */
        void Update(float dt,const Settings& settings,const Context& context);
    };
    /** @brief （概要）読み込み値や編集値を有効範囲へ収め、不正な数値では初期値を使う。 */
    void Sanitize(Settings& settings);
}
