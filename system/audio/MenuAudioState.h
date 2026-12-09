/** @file
 * @brief （概要）操作音の予約・優先順位・ホバー履歴と音量設定。
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

/** @brief （概要）メニューの選択・決定の操作音を1フレームにつき1つへ整理する。音声装置には依存しない。 */
class MenuAudioState {
public:
    /** @brief （概要）共通の4音と弓矢専用ホバー音。Noneは再生なし。 */
    enum class Cue {None,Hover,CardSelect,Confirm,Back,BowHover};
    /** @brief （概要）画面共通の音量設定。 */
    struct Volumes {
        float selection=.8f; ///< @brief （概要）ホバーとカード選択の音量。0で無音、1で素材の最大音量。
        float action=.9f; ///< @brief （概要）決定と戻るの音量。
        /** @brief （概要）不正値を初期値へ戻し、音量を0〜1へ制限する。
         * @return （戻り値）検証済みの音量。 */
        Volumes Validated() const {
            return {std::isfinite(selection) ? (std::clamp)(selection,0.f,1.f) : .8f,
                std::isfinite(action) ? (std::clamp)(action,0.f,1.f) : .9f};
        }
    };
private:
    int m_page=-1; ///< @brief （概要）前回描いたページの識別子。
    bool m_wasActive=false,m_active=false,m_mouseEligible=false;
    std::uint32_t m_previousHover=0,m_hover=0; ///< @brief （概要）前回・今回の有効項目。0は項目なし。
    double m_now=0,m_lastHover=-1e30; ///< @brief （概要）実時刻と最後のホバー通知時刻。ロードをまたいでも秒単位で比較する。
    Cue m_pending=Cue::None,m_hoverCue=Cue::Hover;
    /** @brief （概要）クリック系の操作をホバーより優先する。
     * @param cue （引数）優先度を調べる操作音。
     * @return （戻り値）0〜3の優先度。 */
    static int Priority(Cue cue) {return cue==Cue::None ? 0 : (cue==Cue::Hover || cue==Cue::BowHover) ? 1 : cue==Cue::CardSelect ? 2 : 3;}
public:
    /** @brief （概要）シーン切替時に入力履歴だけを捨てる。音声の再生状態には触れない。 */
    void ResetInput() {m_page=-1; m_wasActive=false; m_active=false; m_mouseEligible=false; m_previousHover=m_hover=0; m_pending=Cue::None;}
    /** @brief （概要）ページの入力判定を開始し、初回表示・再フォーカス時の偽のマウス移動を除外する。
     * @param page （引数）ページの識別子。
     * @param active （引数）この画面を操作できるか。
     * @param mouseMoved （引数）今回マウスが動いたか。
     * @param clicking （引数）クリック中または離した瞬間か。ホバーとの二重再生を抑える。
     * @param now （引数）単調増加する実時刻。単位は秒。 */
    void Begin(int page,bool active,bool mouseMoved,bool clicking,double now) {
        m_mouseEligible=active && m_wasActive && page==m_page && mouseMoved && !clicking;
        if (page!=m_page) m_previousHover=0;
        m_page=page; m_active=active; m_wasActive=active; m_hover=0; m_pending=Cue::None;
        if (std::isfinite(now)) m_now=now;
    }
    /** @brief （概要）今回カーソルが乗っている有効な項目を記録する。
     * @param id （引数）ImGuiの項目識別子。無効項目は登録しない。
     * @param cue （引数）通常または弓矢のホバー音。再生条件・間隔・優先順位は共通。 */
    void Hover(std::uint32_t id,Cue cue=Cue::Hover) {
        if (m_active) {m_hover=id;m_hoverCue=cue==Cue::BowHover ? Cue::BowHover : Cue::Hover;}
    }
    /** @brief （概要）キー移動・選択・決定・戻るを予約し、同時操作では強い合図を優先する。
     * @param cue （引数）予約する操作音。 */
    void Request(Cue cue) {if (m_active && Priority(cue)>=Priority(m_pending)) m_pending=cue;}
    /** @brief （概要）現在フレームの最終的な音を1つだけ取り出す。
     * @details （詳細）0.075秒以内のホバーを抑え、待ってからの遅延再生はしない。無音でもこの段階を消費する。
     * @return （戻り値）再生する操作音。 */
    Cue End() {
        if (m_mouseEligible && m_hover && m_hover!=m_previousHover) Request(m_hoverCue);
        m_previousHover=m_hover;
        const Cue cue=m_pending; m_pending=Cue::None; m_mouseEligible=false;
        if (cue==Cue::Hover || cue==Cue::BowHover) {
            if (m_now-m_lastHover<.075) return Cue::None;
            m_lastHover=m_now;
        }
        return cue;
    }
};
