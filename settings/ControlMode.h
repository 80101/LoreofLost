/** @file
 * @brief （概要）簡単操作・通常操作の選択と設定の保持。
 */
#pragma once

#include "../system/platform/RuntimePaths.h"
#include <fstream>

/** @brief （概要）タイトルと1対1で共有し、次回起動にも引き継ぐ操作方式。 */
namespace ControlMode
{
    /** @brief （概要）簡単操作では左クリック攻撃とカメラ追従、通常操作ではAキーを使う。 */
    enum class Mode { Easy=0, Standard=1 };
    inline Mode current=Mode::Easy; ///< @brief （概要）読み込み済みの現在の操作方式。初期値は簡単操作。
    inline bool loaded=false; ///< @brief （概要）同一プロセス内で設定を読み込んだか。
    inline bool saveFailed=false; ///< @brief （概要）直前の設定保存が失敗したか。

    /** @brief （概要）初回だけ保存済みの設定を読み、不正または未保存なら簡単操作を使う。
     * @return （戻り値）現在使用する操作方式。 */
    inline Mode Get()
    {
        if (!loaded)
        {
            loaded=true;
            int version=0, value=0;
            std::ifstream in(RuntimePaths::Settings("control_mode.txt"));
            if (in>>version>>value && version==1 && (value==0 || value==1))
                current=static_cast<Mode>(value);
        }
        return current;
    }

    /** @brief （概要）操作方式を即時反映し、一時ファイル経由で次回起動用に保存する。
     * @param mode （引数）ユーザーが選んだ操作方式。
     * @return （戻り値）保存に成功した場合はtrue。失敗しても今回の選択は維持する。 */
    inline bool Set(Mode mode)
    {
        Get();
        current=mode;
        const auto path=RuntimePaths::Settings("control_mode.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out<<1<<' '<<static_cast<int>(current)<<'\n';
        saveFailed=!RuntimePaths::CommitSettings(out,path);
        return !saveFailed;
    }
}
