/** @file
 * @brief （概要）練習案内の既存保存形式を読み書きする。
 * @details （詳細）初回参照時の読込、バージョン1、一時ファイル経由の保存を維持する。 */
#include "GameSession.h"
#include "../../system/platform/RuntimePaths.h"
#include <fstream>
GameSession::PracticeSession& GameSession::Practice(){
    static PracticeSession value=[](){PracticeSession loaded;int version=0,offered=0;
        std::ifstream in(RuntimePaths::Settings("battle_practice_settings.txt"));
        if(in>>version>>offered && version==1)loaded.offered=offered==1;
        return loaded;}();
    return value;
}
void GameSession::MarkPracticeOffered(){
    Practice().offered=true;
    const auto path=RuntimePaths::Settings("battle_practice_settings.txt");
    std::ofstream out(RuntimePaths::TemporarySettings(path));out<<"1 1\n";
    RuntimePaths::CommitSettings(out,path);
}

