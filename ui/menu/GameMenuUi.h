/** @file
 * @brief （概要）画像を使う操作説明・設定・試合中メニューの入力と表示。
 */
#pragma once
#include "../../system/rendering/CTexture.h"
#include "../../system/imgui/imgui.h"
#include "GameMenuState.h"

/** @brief （概要）文字なしの金枠画像へ文字と操作を重ねる、タイトル・試合中共通のメニュー部品。 */
class GameMenuUi {
public:
    /** @brief （概要）パネル・ボタン・スライダー・既存入力アイコンを一度読み込む。 */
    void Load();
    /** @brief （概要）操作説明または設定の内容を表示する。
     * @param help （引数）操作説明ならtrue。
     * @param origin （引数）パネル左上。
     * @param scale （引数）表示倍率。
     * @return （戻り値）戻るボタンが押されたか。 */
    bool DrawTitle(bool help,ImVec2 origin,float scale);
    /** @brief （概要）操作説明から練習を開始する予約を一度だけ取り出す。
     * @return （戻り値）練習ボタンが押されたか。 */
    bool TakePracticeRequest(){const bool value=m_practiceRequested;m_practiceRequested=false;return value;}
    /** @brief （概要）開始時に練習の有無を選ぶ画像画面を表示する。
     * @param origin （引数）左上。
     * @param scale （引数）倍率。
     * @return （戻り値）0は待機、1は練習、2は練習せず敵選択、3はタイトルへ戻る。 */
    int DrawPracticeChoice(ImVec2 origin,float scale);
    /** @brief （概要）実践練習の課題・成功表示・スキップ・再練習ボタンを描く。
     * @param title （引数）段階名。
     * @param line1 （引数）操作説明。
     * @param line2 （引数）補足。
     * @param success （引数）成功演出中か。
     * @param complete （引数）全課題が完了したか。
     * @param origin （引数）配置処理が選んだ画面上の左上。背景・文字・ボタン判定で共用する。
     * @param successTitle （引数）成功時の専用見出し。nullptrなら1回課題用の従来見出しを使う。
     * @return （戻り値）0は待機、1はスキップまたは敵選択、2は再練習。 */
    int DrawPractice(const char* title,const char* line1,const char* line2,bool success,bool complete,ImVec2 origin,const char* successTitle=nullptr);
    /** @brief （概要）右上のメニューボタンと、開いている右側パネルを描く。
     * @details （詳細）操作音のBeginFrame・EndFrameは、練習案内とまとめてBattleSceneのHUD呼び出し元で管理する。
     * @param menu （引数）一時停止の状態。
     * @param available （引数）決着・ロード中以外でメニューを使えるか。
     * @return （戻り値）タイトルへ戻る操作が確認されたか。 */
    bool DrawBattle(GameMenuState& menu,bool available);
    /** @brief （概要）更新時にもメニューボタンの位置を調べ、素早いクリックを地面への攻撃へ渡さない。
     * @return （戻り値）OSカーソルが右上ボタンの内側ならtrue。 */
    bool PointerOverMenuButton() const;
private:
    bool m_practiceRequested=false; ///< @brief （概要）操作説明から次の更新へ渡す練習予約。
    CTexture wide,side,buttons,sliders,icons,keycap,mouse,resource;
    /** @brief （概要）操作モード・勝利条件・補足説明を区切る文字なしの細金枠。 */
    CTexture modeFrame,victoryFrame,notesFrame;
    /** @brief （概要）通常・発光状態を収めた、独立した閉じるボタンの画像。 */
    CTexture closeButton;
    ImDrawList* m_drawList=nullptr; ///< @brief （概要）各画面の描画開始時に選び直す描画先。試合中は最前面を使う。
    /** @brief （概要）選択中の描画先を取得する。
     * @return （戻り値）メニューの画像・文字・クリップで共用する描画リスト。 */
    ImDrawList* DrawList() const;
    /** @brief （概要）メニューの描画先に画像を描く。
     * @param texture （引数）画像。
     * @param low （引数）左上。
     * @param high （引数）右下。
     * @param uvLow （引数）切り出し左上。
     * @param uvHigh （引数）切り出し右下。 */
    void Image(const CTexture& texture,ImVec2 low,ImVec2 high,ImVec2 uvLow={0,0},ImVec2 uvHigh={1,1});
    /** @brief （概要）画像と同じ描画先に中央寄せの文字を描く。
     * @param text （引数）文章。
     * @param center （引数）表示中央。
     * @param size （引数）文字サイズ。
     * @param color （引数）文字色。
     * @param maxWidth （引数）最大横幅。 */
    void Text(const char* text,ImVec2 center,float size,ImU32 color,float maxWidth=FLT_MAX);
    /** @brief （概要）アトラスのピクセル矩形を選び、メニューと同じ描画先に描く。
     * @param tex （引数）アトラス。
     * @param low （引数）表示左上。
     * @param high （引数）表示右下。
     * @param x （引数）切り出し左端。
     * @param y （引数）切り出し上端。
     * @param w （引数）切り出し幅。
     * @param h （引数）切り出し高さ。
     * @param tw （引数）画像全幅。
     * @param th （引数）画像全高。 */
    void Sprite(const CTexture& tex,ImVec2 low,ImVec2 high,float x,float y,float w,float h,float tw,float th);
    /** @brief （概要）画像ボタンを表示する。
     * @param label （引数）表示文字・識別子。
     * @param low （引数）左上。
     * @param size （引数）幅・高さ。
     * @param selected （引数）確定した選択か。
     * @return （戻り値）押されたか。 */
    bool Button(const char* label,ImVec2 low,ImVec2 size,bool selected=false);
    /** @brief （概要）操作モードの画像ボタンを表示し、変更を保存する。
     * @param low （引数）左上。
     * @param width （引数）横幅。
     * @param scale （引数）表示倍率。 */
    void Modes(ImVec2 low,float width,float scale);
    /** @brief （概要）全画面共通のSE・BGM音量を表示する。
     * @param low （引数）左上。
     * @param width （引数）横幅。
     * @param scale （引数）表示倍率。 */
    void Audio(ImVec2 low,float width,float scale);
    /** @brief （概要）画像スライダーをドラッグと左右キーで調整する。
     * @param label （引数）音量の名前。
     * @param value （引数）0～1の共有音量。
     * @param low （引数）左上。
     * @param width （引数）横幅。
     * @param scale （引数）表示倍率。 */
    void Slider(const char* label,float& value,ImVec2 low,float width,float scale);
};
