/** @file
 * @brief （概要）タイトル・対戦・リザルトに共通のBGM・SE音量倍率と保存。
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

/** @brief （概要）全画面に共通するSE・BGMの最終音量。個別の演出音量は維持する。 */
struct GlobalAudioValues {
    float se=1,bgm=1;
    /** @brief （概要）非数・範囲外の保存値を補正する。
     * @return （戻り値）0～1へ制限した値。非数は初期値。 */
    GlobalAudioValues Validated() const {
        return {std::isfinite(se) ? std::clamp(se,0.f,1.f) : 1.f,std::isfinite(bgm) ? std::clamp(bgm,0.f,1.f) : 1.f};
    }
    /** @brief （概要）共通設定を読み込む。
     * @param in （引数）入力ストリーム。
     * @return （戻り値）検証済みの設定。旧・欠損ファイルは初期値。 */
    static GlobalAudioValues Read(std::istream& in) {int version=0;GlobalAudioValues v;if(!(in>>version>>v.se>>v.bgm)||version!=1)return {};return v.Validated();}
    /** @brief （概要）共通設定を書き出す。
     * @param out （引数）出力ストリーム。 */
    void Write(std::ostream& out) const {const auto v=Validated();out<<1<<' '<<v.se<<' '<<v.bgm<<'\n';}
};
namespace GlobalAudio {
/** @brief （概要）初回のみ保存済みの全体音量を読み込む。 */
void Initialize();
/** @brief （概要）全画面が参照する音量設定を取得する。
 * @return （戻り値）共有設定。 */
GlobalAudioValues& Get();
/** @brief （概要）全体音量を他の調整値とは独立して保存する。
 * @return （戻り値）保存に成功したか。 */
bool Save();
/** @brief （概要）最後の保存結果を取得する。
 * @return （戻り値）保存失敗ならtrue。 */
bool SaveFailed();
/** @brief （概要）開発用ImGuiにも共通音量を表示する。 */
void DrawDebugControls();
}
