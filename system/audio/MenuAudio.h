/** @file
 * @brief （概要）ホバー・選択・決定・戻るの入力音を整理して、シーンをまたいで再生する。
 */
#pragma once
#include "MenuAudioState.h"

/** @brief （概要）シーンをまたいでメニュー音と調整値を保持する共通管理。 */
namespace MenuAudio {
using Cue=MenuAudioState::Cue;
/** @brief （概要）ゲーム全体で1度だけ素材と設定を読み込む。 */
void Initialize();
/** @brief （概要）すべてのシーンを終了した後に音声資源を解放する。 */
void Shutdown();
/** @brief （概要）シーン切替時にホバー履歴だけを捨て、再生中の余韻は維持する。 */
void ResetInput();
/** @brief （概要）メニューHUDの入力判定を始める。
 * @param page （引数）画面・ページ固有の識別番号。
 * @param active （引数）現在その画面を操作できるか。 */
void BeginFrame(int page,bool active);
/** @brief （概要）直前のImGui項目が有効なホバー対象なら記録する。 */
void HoverItem();
/** @brief （概要）弓矢の楕円内にカーソルがある時だけ登録する。共通の初回除外・連打抑制を使う。 */
void HoverBowIcon();
/** @brief （概要）現在フレームの操作音を予約する。
 * @param cue （引数）キー移動・カード選択・決定・戻るの合図。 */
void Request(Cue cue);
/** @brief （概要）予約を1音へ整理して再生する。シーンが変わっても声を破棄しない。 */
void EndFrame();
/** @brief （概要）2系統の音量をImGuiで調整・保存する。 */
void DrawControls();
}
