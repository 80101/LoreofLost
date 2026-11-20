#pragma once
#include "CTexture.h"
#include "imgui/imgui.h"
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
    /** @brief （概要）右上のメニューボタンと、開いている右側パネルを描く。
     * @param menu （引数）一時停止の状態。
     * @param available （引数）決着・ロード中以外でメニューを使えるか。
     * @return （戻り値）タイトルへ戻る操作が確認されたか。 */
    bool DrawBattle(GameMenuState& menu,bool available);
    /** @brief （概要）更新時にもメニューボタンの位置を調べ、素早いクリックを地面への攻撃へ渡さない。
     * @return （戻り値）OSカーソルが右上ボタンの内側ならtrue。 */
    bool PointerOverMenuButton() const;
private:
    CTexture wide,side,buttons,sliders,icons,keycap,mouse,resource;
    /** @brief （概要）操作モード・勝利条件・補足説明を区切る文字なしの細金枠。 */
    CTexture modeFrame,victoryFrame,notesFrame;
    /** @brief （概要）通常・発光状態を収めた、独立した閉じるボタンの画像。 */
    CTexture closeButton;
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
