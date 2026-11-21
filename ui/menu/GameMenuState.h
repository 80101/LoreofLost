/** @file
 * @brief （概要）試合中メニューのページと一時停止・戻る操作の状態。
 */
#pragma once
/** @brief （概要）試合の一時停止と、閉じた直後のクリック持ち越しを管理する。 */
class GameMenuState {
public:
    enum class Page { Closed, Main, Audio, Controls, ConfirmTitle };
    Page page=Page::Closed;
    /** @brief （概要）メニューを開き、対戦更新を停止する。 */
    void Open(){page=Page::Main;}
    /** @brief （概要）閉じた操作が対戦へ届かないよう、入力解放待ちにする。 */
    void Close(){page=Page::Closed;releasePending=true;}
    /** @brief （概要）Escapeで子画面から戻り、メインなら閉じる。 */
    void Escape(){if(page==Page::Closed)Open();else if(page==Page::Main)Close();else page=Page::Main;}
    /** @brief （概要）対戦を一時停止する状態か確認する。
     * @return （戻り値）メニュー表示中ならtrue。 */
    bool Paused()const{return page!=Page::Closed;}
    /** @brief （概要）メニューを閉じた時に押されていた操作が離されるまで、新規ゲーム入力を遮断する。
     * @param held （引数）マウスまたはQ等の操作が押されたままか。
     * @return （戻り値）入力を遮断する必要があるか。 */
    bool BlockInput(bool held){if(releasePending&&!held)releasePending=false;return releasePending||Paused();}
private:
    bool releasePending=false;
};
