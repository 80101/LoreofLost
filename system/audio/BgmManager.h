/** @file
 * @brief （概要）シーンをまたぐBGM素材・再生・フェードと場面別音量の管理。
 */
#pragma once
#include "BgmState.h"

/** @brief （概要）タイトル・抽選・戦闘・勝敗リザルトの四曲をアプリ終了まで保持するBGM管理。 */
namespace BgmManager {
    /** @brief （概要）保存音量と四曲を一度だけ読み込む。 */
    void Initialize();
    /** @brief （概要）再生を停止し、音声装置とPCMを解放する。 */
    void Shutdown();
    /** @brief （概要）再生場面を要求する。同じ場面の要求では再生位置を戻さない。
     * @param phase （引数）メニュー・抽選・秒読み・開戦・決着の状態。 */
    void SetPhase(BgmState::Phase phase);
    /** @brief （概要）各シーンの更新後に一度、フェードと再生を反映する。
     * @param seconds （引数）フレームの経過秒数。 */
    void Update(double seconds);
    /** @brief （概要）指定した場面のBGM音量だけをImGuiに表示し、他方の初期化や編集を防ぐ。
     * @param battle （引数）trueなら1対1、falseならタイトル・敵選択。保存時は他方の値も維持する。 */
    void DrawControls(bool battle=false);
    /** @brief （概要）勝利・敗北だけの音量・保存・初期値をリザルトの調整画面に表示する。 */
    void DrawResultControls();
    /** @brief （概要）画面遷移前にリザルト曲の減衰完了を確認する。
     * @return （戻り値）勝利・敗北の両曲が無音ならtrue。 */
    bool ResultSilent();
}
