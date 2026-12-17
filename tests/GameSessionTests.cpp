/** @file
 * @brief （概要）シーン間で受け渡す敵選択・練習・結果などの状態を検証するテスト。
 */
#include "../gameplay/session/GameSession.h"
#include "../system/platform/RuntimePaths.h"
#include <cassert>
#include <iostream>

/** @brief （概要）シーンを作らず、状態の共有と練習履歴の保存互換性を検証する。
 * @param argc （引数）引数数。
 * @param argv （引数）missing・existing・invalidの読込条件。
 * @return （戻り値）成功時は0。実ユーザーの設定や描画装置には触れない。 */
int main(int argc, char** argv)
{
    assert(argc == 2);
    const std::string mode = argv[1];
    const auto fixture = std::filesystem::absolute("bld/foundation") /
        ("session-fixture-" + std::to_string(GetCurrentProcessId()));
    std::filesystem::create_directory(fixture);
    RuntimePaths::userData = fixture;
    const auto settings = RuntimePaths::Settings("battle_practice_settings.txt");
    if (mode == "existing") { std::ofstream out(settings); out << "1 1\n"; }
    else if (mode == "invalid") { std::ofstream out(settings); out << "9 1\n"; }
    else assert(mode == "missing");

    auto& result = GameSession::Result();
    auto& opponent = GameSession::Opponent();
    auto& campaign = GameSession::Campaign();
    auto& practice = GameSession::Practice();
    assert(opponent.type == -1 && !opponent.openSelection);
    assert(!practice.requested && practice.offered == (mode == "existing"));
    result.enemyType = 2;
    result.playerWon = true;
    result.playerHp = 300;
    opponent.type = 2;
    practice.requested = true;
    /// @details （詳細）探索の初期化が、同じ敵との再戦情報や確定結果を消さないことを確認する。
    campaign = FieldCampaignState{};
    assert(&GameSession::Result() == &result && result.playerHp == 300 && result.playerWon);
    assert(&GameSession::Opponent() == &opponent && opponent.type == 2);
    assert(&GameSession::Campaign() == &campaign);
    assert(&GameSession::Practice() == &practice && practice.requested);

    /// @details （詳細）ディスクを後で変更しても履歴を再読込せず、予約状態も保持する。
    { std::ofstream out(settings); out << "1 " << (practice.offered ? 0 : 1) << '\n'; }
    assert(GameSession::Practice().offered == (mode == "existing"));
    GameSession::MarkPracticeOffered();
    assert(practice.offered && practice.requested && opponent.type == 2);
    std::ifstream in(settings);
    const std::string saved((std::istreambuf_iterator<char>(in)), {});
    in.close();
    assert(saved == "1 1\n");
    assert(!std::filesystem::exists(RuntimePaths::TemporarySettings(settings)));
    /// @details （詳細）このプロセスが作った既知のファイルと空ディレクトリだけを削除する。
    std::filesystem::remove(settings);
    std::filesystem::remove(fixture);
    std::cout << "PASS: session ownership, rematch state, lazy practice load and version-1 save (" << mode << ")\n";
}
