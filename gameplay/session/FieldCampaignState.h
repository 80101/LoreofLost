/** @file
 * @brief （概要）探索進行・遭遇時HP・対戦後の復帰に必要な持ち越し状態。
 */
#pragma once

#include <algorithm>
#include <array>

/** @brief （概要）探索フィールドと一対一対戦の間で共有する進行状態。 */
struct FieldCampaignState
{
    static constexpr int kCharacterMaxHp = 500; ///< @brief （概要）探索と対戦で使用するキャラクターの基本最大HP。
    static constexpr int kAttackDamage = 100; ///< @brief （概要）通常攻撃と先制攻撃のダメージ。
    static constexpr int kTowerMaxHp = 400; ///< @brief （概要）タワーの最大HP。
    static constexpr int kNexusMaxHp = 600; ///< @brief （概要）ネクサスの最大HP。
    /** @brief （概要）先制した側。ほぼ同時ならプレイヤーを優先する。 */
    enum class FirstHit { None, Player, Enemy };
    /** @brief （概要）探索から最初の対戦までの案内の進行段階。 */
    enum class TutorialStep { Disabled, Move, Attack, BattleIntro, Done };
    /** @brief （概要）対戦へ持ち込む、命中時に確定した値。 */
    struct Encounter
    {
        int guardian = -1;                 ///< @brief （概要）塔前またはネクサス前の守護敵番号。
        int playerHp = kCharacterMaxHp; ///< @brief （概要）対戦開始時のプレイヤーHP。
        int enemyHp = kCharacterMaxHp; ///< @brief （概要）対戦開始時の敵HP。
        FirstHit firstHit = FirstHit::None; ///< @brief （概要）先に攻撃を当てた側。
    };

    int playerHp = kCharacterMaxHp;        ///< @brief （概要）探索中に維持するHP。
    std::array<bool, 2> guardianDefeated{}; ///< @brief （概要）各守護敵の撃破状態。
    std::array<int, 2> structureHp{kTowerMaxHp, kNexusMaxHp}; ///< @brief （概要）塔・ネクサスの残りHP。
    Encounter encounter{};                 ///< @brief （概要）次の一対一対戦に渡す値。
    bool encounterPending = false;         ///< @brief （概要）遭遇情報が未消費か。
    bool directBattle = false; ///< @brief （概要）タイトルから直接始めた対戦か。探索からの遭遇とは区別する。
    float returnX = -420.0f;              ///< @brief （概要）勝利後に戻るフィールドのX座標。
    float returnZ = 0.0f;                 ///< @brief （概要）勝利後に戻るフィールドのZ座標。
    bool returnToEncounter = false;       ///< @brief （概要）次のフィールド開始位置に遭遇地点を使うか。
    bool fadeInOnReturn = false;          ///< @brief （概要）対戦から戻った直後に暗転から画面を戻すか。
    TutorialStep tutorialStep = TutorialStep::Disabled; ///< @brief （概要）案内の現在位置。スキップ時は無効にする。
    float tutorialMoveDistance = 0.0f; ///< @brief （概要）移動案内中に実際に歩いた距離。
    bool tutorialArrowFired = false; ///< @brief （概要）守備敵に向けた矢を発射したか。

    /** @brief （概要）二発の着弾を一回の遭遇に確定する。 */
    void BeginEncounter(int guardian, int maxHp, bool playerHit, bool enemyHit, FirstHit first)
    {
        const int hp = (std::max)(1, maxHp);
        encounter.guardian = guardian;
        encounter.firstHit = first;
        encounter.playerHp = (std::max)(1, (std::min)(playerHp, hp) - (enemyHit && !playerHit ? kAttackDamage : 0));
        encounter.enemyHp = (std::max)(1, hp - (playerHit ? kAttackDamage : 0));
        encounterPending = true;
    }

    /** @brief （概要）勝利時は残りHPと撃破状態を保持する。 */
    void WinBattle(int remainingHp)
    {
        playerHp = (std::max)(1, remainingHp);
        if (encounter.guardian >= 0 && encounter.guardian < static_cast<int>(guardianDefeated.size()))
            guardianDefeated[encounter.guardian] = true;
        encounterPending = false;
        returnToEncounter = true;
    }

    /** @brief （概要）敗北時はプレイヤーだけ全快する。フィールド上の進行状況は保持する。 */
    void LoseBattle(int maxHp)
    {
        playerHp = (std::max)(1, maxHp);
        encounterPending = false;
        returnToEncounter = false;
    }

    /** @brief （概要）守護敵と前段の建造物を倒した場合だけ攻撃を許可する。 */
    bool CanAttackStructure(int index) const
    {
        return index >= 0 && index < static_cast<int>(structureHp.size()) &&
            guardianDefeated[index] && (index == 0 || structureHp[index - 1] == 0) && structureHp[index] > 0;
    }

    /** @brief （概要）守護敵撃破後の建造物にダメージを与える。 */
    void DamageStructure(int index, int damage)
    {
        if (CanAttackStructure(index))
            structureHp[index] = (std::max)(0, structureHp[index] - (std::max)(0, damage));
    }
};
