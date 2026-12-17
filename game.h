/** @file
 * @brief （概要）描画・入力・音声・シーンの初期化とフレーム更新を接続し、Presentとフレーム時間を管理する。
 */
#pragma once

/** @brief （概要）ゲームで共有する描画・入力・UIと開始シーンを初期化する。 */
void gameinit();
/** @brief （概要）入力を取得し、安全な境界でシーン変更を適用してからシーンを更新する。
 * @details （詳細）引数は前回からの経過時間（マイクロ秒）。シーン側で必要な秒へ換算する。 */
void gameupdate(uint64_t);
/** @brief （概要）シーン・UI・カーソルを描き、Present完了をシーンへ通知する。
 * @details （詳細）引数は今回の経過時間（マイクロ秒）。 */
void gamedraw(uint64_t);
/** @brief （概要）シーンと共有モデルを解放してから描画装置を終了する。 */
void gamedispose();
/** @brief （概要）実経過時間を測り、入力・更新・描画・Present・任意のソフト待機を1回進める。 */
void gameloop();