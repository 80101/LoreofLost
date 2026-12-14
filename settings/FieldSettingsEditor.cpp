/** @file
 * @brief （概要）フィールド調整画面と保存・再読込操作。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
/** @details （詳細）編集用数値の表記：Slider/Dragの最小・最大は右側ラベルに対応する設定の編集範囲、Dragの直後の小数はマウス移動への感度。
 * %.nfのnは表示小数桁数で保存精度ではない。
 * 色は0～1またはIM_COL32の0～255、単位は各項目の秒・倍率・px表示に従う。
 * 採用範囲の実測根拠は未記録のものを含む。
 */
#include "../scene/FieldScene.h"
#include "../gameplay/field/FieldMath.h"
#include "../gameplay/session/GameSession.h"
#include "../Application.h"
#include "../system/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>
using namespace FieldDetail;

/** @brief （概要）フィールド配置とデバッグ表示を調整し、配置を保存する。 */
void FieldScene::DrawFieldSettings()
{
    const auto label = [](const char8_t* s) { return reinterpret_cast<const char*>(s); };
    m_objectiveHud.DrawSettings();
    ImGui::TextUnformatted(label(u8"ミニマップ"));
    if (ImGui::Checkbox(label(u8"ミニマップを表示"), &m_showMiniMap)) m_miniMapDragging = false;
    ImGui::SliderFloat(label(u8"ミニマップの大きさ"), &m_miniMapSize, 120.0f, 500.0f, "%.0f px");
    ImGui::SliderFloat(label(u8"ミニマップの右端からの余白"), &m_miniMapRight, 0.0f,
        (std::max)(1.0f, static_cast<float>(Application::GetWidth())), "%.0f px");
    ImGui::SliderFloat(label(u8"ミニマップの下端からの余白"), &m_miniMapBottom, 0.0f,
        (std::max)(1.0f, static_cast<float>(Application::GetHeight())), "%.0f px");
    ImGui::TextWrapped(label(u8"左クリック・ドラッグ：カメラ移動／右クリック：地点へ移動。大きさと位置は画面内に収めて即時反映します。"));
    ImGui::SliderFloat(label(u8"カメラ枠の横幅倍率"), &m_miniMapCameraWidthScale, 0.1f, 3.0f, "%.2f");
    ImGui::SliderFloat(label(u8"カメラ枠の縦幅倍率"), &m_miniMapCameraHeightScale, 0.1f, 3.0f, "%.2f");
    ImGui::TextWrapped(label(u8"フィールドの固定基準高さに投影した範囲を長方形で表示します。台形には変形しません。横幅・縦幅の倍率はこれまで通り個別に調整・保存できます。"));
    if (ImGui::Button(label(u8"カメラ枠の倍率を1.0に戻す")))
        m_miniMapCameraWidthScale = m_miniMapCameraHeightScale = 1.0f;
    if (ImGui::Button(label(u8"ミニマップ設定を保存")))
    {
        SaveFieldMiniMapSettings();

    }
    if (m_miniMapSaveFailed) ImGui::TextUnformatted(label(u8"ミニマップ設定を保存できませんでした。"));
    ImGui::Separator();
    ImGui::TextUnformatted(label(u8"森の背景・外周の影・霧"));
    ImGui::Checkbox(label(u8"森の背景を表示"), &m_backdropSettings.showForest);
    ImGui::SliderFloat(label(u8"森の明るさ倍率"), &m_backdropSettings.brightness, 0.0f, 2.0f, "%.2f");
    ImGui::SliderFloat(label(u8"森の模様の大きさ倍率"), &m_backdropSettings.forestScale, 0.25f, 4.0f, "%.2f");
    ImGui::TextWrapped(label(u8"森は画面全体を覆います。大きさ倍率は木々の模様のサイズを変えます。"));
    ImGui::Checkbox(label(u8"外周の影を表示"), &m_backdropSettings.showShadow);
    ImGui::SliderFloat(label(u8"外周の影の濃さ"), &m_backdropSettings.shadowOpacity, 0.0f, 1.0f, "%.2f");
    ImGui::Checkbox(label(u8"外周・遠方の霧を表示"), &m_backdropSettings.showMist);
    ImGui::SliderFloat(label(u8"霧の濃さ倍率"), &m_backdropSettings.mistDensity, 0.0f, 2.0f, "%.2f");
    if (ImGui::Button(label(u8"森・影・霧の設定を保存")))
    {
        SaveFieldBackdropSettings();

    }
    if (ImGui::Button(label(u8"森・影・霧を初期値に戻す")))
    {
        /** @details （詳細）調整項目追加前と同じ既定値へ戻す。復元した値の永続化は保存ボタンで行う。 */
        m_backdropSettings = FieldBackdrop::Settings{};
        m_backdropSaveAttempted = false;
    }
    ImGui::TextWrapped(label(u8"初期値：森・影・霧ON／明るさ1.0／模様サイズ1.0／影0.55／霧1.0。変更と初期化は即時反映し、保存すると次回起動時に復元します。"));
    if (m_backdropSaveAttempted)
        ImGui::TextUnformatted(m_backdropSaveFailed ? label(u8"背景設定を保存できませんでした。") : label(u8"背景設定を保存しました。"));
    ImGui::Separator();
    ImGui::Checkbox(label(u8"コリジョンマップ（床：水色・壁：紫）"), &m_showCollision);
    ImGui::Checkbox(label(u8"プレイヤー・敵の当たり判定"), &m_showCharacterCollision);
    ImGui::SliderFloat(label(u8"キャラクター頭上HPバーの高さ"),&m_characterBarHeight,0.0f,100.0f,"%.0f");
    ImGui::SliderFloat(label(u8"建造物頭上HPバーの高さ"),&m_structureBarHeight,0.0f,100.0f,"%.0f");
    ImGui::SliderFloat(label(u8"キャラクターHPバーの幅"),&m_characterBarWidth,30.0f,200.0f,"%.0f");
    ImGui::SliderFloat(label(u8"キャラクターHPバーの縦幅"),&m_characterBarSizeY,8.0f,50.0f,"%.0f");
    ImGui::SliderFloat(label(u8"建造物HPバーの幅"),&m_structureBarWidth,30.0f,250.0f,"%.0f");
    ImGui::SliderFloat(label(u8"建造物HPバーの縦幅"),&m_structureBarSizeY,8.0f,50.0f,"%.0f");
    ImGui::TextUnformatted(label(u8"HPバー設定は「配置と倍率を保存して反映」で保存します。"));
    ImGui::TextUnformatted(label(u8"外枠に対する内側ゲージの位置"));
    const char* gaugeNames[] = {label(u8"プレイヤー"), label(u8"タワー前の敵"),
        label(u8"ネクサス前の敵"), label(u8"タワー"), label(u8"ネクサス")};
    for (std::size_t i = 0; i < m_gaugeOffsets.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));
        ImGui::TextUnformatted(gaugeNames[i]);
        ImGui::DragFloat(label(u8"ゲージ横位置"), &m_gaugeOffsets[i].x, 0.05f, -50.0f, 50.0f, "%.2f");
        ImGui::DragFloat(label(u8"ゲージ縦位置"), &m_gaugeOffsets[i].y, 0.05f, -50.0f, 50.0f, "%.2f");
        ImGui::SliderFloat(label(u8"ゲージ横幅倍率"), &m_gaugeScales[i].x, 0.05f, 1.5f, "%.2f");
        ImGui::SliderFloat(label(u8"ゲージ縦幅倍率"), &m_gaugeScales[i].y, 0.05f, 1.5f, "%.2f");
        ImGui::PopID();
    }
    ImGui::TextWrapped(label(u8"即時反映。横＋は右、縦＋は上。外枠は動かず、ゲージ・減少部分・黒線が一緒に動きます。"));
    ImGui::TextWrapped(label(u8"幅の倍率は外枠基準です。横幅0.90・縦幅0.38が従来のサイズです。"));
    if (ImGui::Button(label(u8"フィールドのゲージ位置・サイズを保存")))
    {
        SaveFieldGaugeSettings();

    }
    if (m_gaugeSaveFailed) ImGui::TextUnformatted(label(u8"ゲージ位置を保存できませんでした。"));
    if (m_showCharacterCollision)
        ImGui::TextUnformatted(label(u8"水色：プレイヤー　黄色：敵への矢　橙：敵のクリック判定"));
    ImGui::Checkbox(label(u8"通行可能グリッド（緑）"), &m_showGrid);
    ImGui::Checkbox(label(u8"通行不可グリッド（赤）"), &m_showBlockedGrid);
    ImGui::SliderFloat(label(u8"グリッド表示距離"), &m_gridDisplayRadius, 20.0f, 500.0f, "%.0f");
    ImGui::TextUnformatted(label(u8"コリジョンはプレイヤー周辺500の範囲を表示"));
    ImGui::Checkbox(label(u8"探索経路（黄色）"), &m_showSearchPath);
    ImGui::Checkbox(label(u8"移動経路（青緑）"), &m_showPath);
    if (ImGui::TreeNode(label(u8"経路探索の処理時間")))
    {
        const auto& stats=m_navigationMetrics;
        ImGui::TextWrapped(label(u8"通行データ保存：%s"),m_navigationCacheStatus.c_str());
        ImGui::Text(label(u8"条件計算・ファイル入出力 %.3f ms"),m_navigationCacheIoMs);
        ImGui::TextWrapped(label(u8"保存先：ユーザーデータのLoreofLost/navigation。固定地形だけを保存し、マップ・身体・形式変更や破損時は再生成します。"));
        const char* connection=m_connectionStatus==ConnectionStatus::Auxiliary ? label(u8"通常接続失敗・補助探索中") :
            m_connectionStatus==ConnectionStatus::Connected ? label(u8"補助接続成功（目的地への到達可否は別途探索）") :
            m_connectionStatus==ConnectionStatus::Exhausted ? label(u8"補助範囲内に安全な接続なし") :
            m_connectionStatus==ConnectionStatus::Cancelled ? label(u8"補助探索を中断") :
            (m_connectionSuccesses ? label(u8"通常接続成功") : label(u8"通常接続を確認中・未実行"));
        ImGui::TextWrapped(label(u8"開始位置の接続：%s"),connection);
        ImGui::Text(label(u8"通常接続 検査%llu / 成功%llu / 補助 展開%llu / 区間検査%llu"),
            static_cast<unsigned long long>(m_connectionAttempts),static_cast<unsigned long long>(m_connectionSuccesses),
            static_cast<unsigned long long>(m_auxExpanded),static_cast<unsigned long long>(m_auxChecks));
        ImGui::Text(label(u8"補助処理 %.3f ms（探索時間の内訳） / 補助中断 累計%llu"),m_auxSearchMs,static_cast<unsigned long long>(m_auxCancellations));
        ImGui::TextWrapped(label(u8"通常3×3接続が全失敗した場合だけ、4単位刻み・各軸±40の範囲で安全な折れ線を探します。壁・床・身体とグリッドの接続を全区間で確認します。範囲内に接続がなければ既存の停止位置決定へ戻ります。"));
        ImGui::Text(label(u8"クリックから実移動：直近 %.2f ms / 最大 %.2f ms / %s"),m_clickReactionLastMs,m_clickReactionPeakMs,
            m_clickReactionPending ? label(u8"最新指示の移動待ち（到達不能・攻撃中を含む）") : label(u8"計測完了"));
        ImGui::Text(label(u8"安全領域の利用 %llu / 任意位置キャッシュ %llu / 単発安全確認の最大 %.3f ms"),
            static_cast<unsigned long long>(stats.clearanceHits),static_cast<unsigned long long>(stats.pointHits),stats.peakGroundMs);
        ImGui::Text(label(u8"同一指示の再利用 %llu / 計算待ち %.1f ms / 最長 %.1f ms"),
            static_cast<unsigned long long>(m_reusedNavigationRequests),m_navigationWaitMs,m_navigationLongestWaitMs);
        ImGui::Text(label(u8"固定地形の事前計算：%s / ロード中 %.3f ms"),
            m_staticNavigationReady ? label(u8"完了") : label(u8"未完了"),m_staticNavigationBuildMs);
        if (m_navigationJob.leading)
            ImGui::Text(label(u8"先行区間の残り %.1f / 継続確認：%s"),FlatDistance(m_player,m_moveGoal),
                m_navigationJob.leadBlocked ? label(u8"障害物または目的地で終了") : label(u8"延長中"));
        const char* state=label(u8"完了・待機");
        using Phase=NavigationJob::Phase;
        switch (m_navigationJob.phase)
        {
        case Phase::Lead: state=label(u8"短い安全区間を先に確認"); break;
        case Phase::Goal: state=label(u8"候補の選択"); break;
        case Phase::Seeds: state=label(u8"探索開始位置の接続"); break;
        case Phase::AuxSearch: state=label(u8"壁際から通常グリッドへの補助探索"); break;
        case Phase::AuxTrace: state=label(u8"補助接続経路の復元"); break;
        case Phase::Search: case Phase::Edge: state=label(u8"経路探索"); break;
        case Phase::Trace: case Phase::Reverse: state=label(u8"経路の復元"); break;
        case Phase::Smooth: state=label(u8"移動しながら次の区間を短縮"); break;
        case Phase::Fallback: case Phase::Refine: state=label(u8"障害物手前の停止位置を確認"); break;
        case Phase::JoinScan: case Phase::Connect: case Phase::Commit: state=label(u8"現在位置と完成経路を接続"); break;
        case Phase::Idle: break;
        }
        ImGui::Text(label(u8"状態：%s / 処理フレーム数 %llu"),state,static_cast<unsigned long long>(m_navigationFrames));
        ImGui::Text(label(u8"予算 通常1ms・経路不足時2ms / 直近 %.3f ms / 最大 %.3f ms"),m_navigationLastSliceMs,m_navigationPeakSliceMs);
        ImGui::Text(label(u8"直近の累積処理 %.3f ms / 最大累積 %.3f ms"),stats.totalMs,m_navigationPeakMs);
        ImGui::Text(label(u8"探索・接続・復元 %.3f ms / 短縮 %.3f ms"),stats.searchMs,stats.smoothingMs);
        ImGui::Text(label(u8"位置の安全確認（内訳） %.3f ms"),stats.groundMs);
        ImGui::Text(label(u8"探索回数 %llu / 展開ノード %llu"),
            static_cast<unsigned long long>(stats.searches),static_cast<unsigned long long>(stats.expandedNodes));
        ImGui::Text(label(u8"位置確認 %llu / 中心キャッシュ利用 %llu / 床検索 %llu"),
            static_cast<unsigned long long>(stats.nodeChecks),static_cast<unsigned long long>(stats.nodeCacheHits),
            static_cast<unsigned long long>(stats.floorQueries));
        ImGui::Text(label(u8"区間確認 %llu / 区間キャッシュ利用 %llu"),
            static_cast<unsigned long long>(stats.segmentChecks),static_cast<unsigned long long>(stats.edgeCacheHits));
        ImGui::TextWrapped(label(u8"探索は複数フレームで進めます。累積処理時間は計算に使った時間で、フレーム間の待ち時間は含みません。位置確認は各処理時間の内訳です。単一の点判定中は中断できないため約1msを少し超える場合があります。通常歩行は集計しません。"));
        if (ImGui::Button(label(u8"処理時間の最大値をリセット")))
        { m_navigationPeakMs=0; m_navigationPeakSliceMs=0; m_navigationMetrics.peakGroundMs=0; m_navigationLongestWaitMs=0; m_clickReactionPeakMs=0; }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode(label(u8"移動の安全確認")))
    {
        ImGui::TextUnformatted(label(u8"壁の押し戻し：廃止（危険な移動は拒否して安全位置へ復帰）"));
        const char* state=m_safeRecoveryFailed ? label(u8"有効な復帰先なし・移動停止") :
            m_restoredSafePosition ? label(u8"移動を拒否・安全位置へ復帰") :
            m_usedCertifiedPath ? label(u8"確認済み区間・停止点を利用") : label(u8"位置を再確認");
        ImGui::Text(label(u8"状態：%s"),state);
        ImGui::Text(label(u8"保証の再利用 %llu フレーム / 安全位置への復帰 %llu 回 / 位置の再確認 %llu 回"),
            static_cast<unsigned long long>(m_certifiedMovementFrames),
            static_cast<unsigned long long>(m_safePositionRestores),static_cast<unsigned long long>(m_positionRechecks));
        if (m_hasSafePlayerPosition)
            ImGui::Text(label(u8"最後の安全位置 X %.2f / Y %.2f / Z %.2f"),
                m_standingPoint.end.x,m_standingPoint.end.y,m_standingPoint.end.z);
        ImGui::TextWrapped(label(u8"床の高さ取得と確認済み経路の利用は維持します。経路外や床なしへの移動は拒否します。地形・身体が変わった場合は復帰先も再検査し、失効していれば開始地点を確認します。どちらも無効なら移動を停止します。"));
        if (ImGui::Button(label(u8"安全確認の回数をリセット")))
        { m_certifiedMovementFrames=0; m_safePositionRestores=0; m_positionRechecks=0; }
        ImGui::TreePop();
    }
    ImGui::SliderFloat(label(u8"プレイヤーの通常攻撃射程"), &m_playerAttackRange, 50.0f, 500.0f, "%.0f");
    ImGui::SliderFloat(label(u8"守護敵の通常攻撃射程"), &m_enemyAttackRange, 50.0f, 500.0f, "%.0f");
    ImGui::TextUnformatted(label(u8"射程は即時反映。未保存時は1対1の保存済み射程を使用します。"));
    if (ImGui::Button(label(u8"フィールドの射程を保存")))
    {
        SaveFieldRangeSettings();

    }
    if (m_rangeSaveFailed) ImGui::TextUnformatted(label(u8"射程設定を保存できませんでした。"));
    ImGui::Checkbox(label(u8"敵の移動経路（赤）"), &m_showEnemyPath);
    DrawGuardianSettings();
    const auto position = [&](const char* name, Vector3& p)
    {
        ImGui::PushID(name); ImGui::TextUnformatted(name);
        ImGui::DragFloat("X", &p.x, 1.0f); ImGui::DragFloat("Z", &p.z, 1.0f);
        ImGui::PopID();
    };
    ImGui::Separator();
    ImGui::SliderFloat(label(u8"マップ拡大率"),&m_editMapScale,0.25f,1.5f,"%.2f");
    ImGui::TextUnformatted(label(u8"地形・床・壁に同じ倍率を適用します。位置はワールド座標です。"));
    ImGui::Checkbox(label(u8"配置予定位置を表示"),&m_showPlacementPreview);
    ImGui::TextUnformatted(label(u8"正常：プレイヤー緑、敵は水色・青、タワー金、ネクサス紫／配置不可：赤"));
    if (std::abs(m_editMapScale-m_mapScale)>0.0001f)
        ImGui::TextUnformatted(label(u8"判定は反映済みの倍率で行います。倍率を保存して反映後、再確認してください。"));
    position(label(u8"プレイヤー開始位置"),m_editPlayerStart);
    position(label(u8"タワー前の敵"),m_editGuardians[0]);
    position(label(u8"ネクサス前の敵"),m_editGuardians[1]);
    position(label(u8"タワー"),m_editStructures[0]);
    position(label(u8"ネクサス"),m_editStructures[1]);
    const char* names[] = {label(u8"プレイヤー"),label(u8"タワー前の敵"),label(u8"ネクサス前の敵"),
        label(u8"タワー"),label(u8"ネクサス")};
    for (std::size_t i=0; i<5; ++i)
    {
        Vector3 marker{};
        const PlacementStatus status=CheckPlacement(i,marker);
        const char* reason=status==PlacementStatus::Valid ? label(u8"配置可能（床・歩行グリッド）") :
            status==PlacementStatus::NoFloor ? label(u8"床コリジョンがありません") :
            status==PlacementStatus::OutsideGrid ? label(u8"歩行グリッドの範囲外です") :
            status==PlacementStatus::StructureOverlap ? label(u8"別の建造物と重なっています") :
            label(u8"歩行不可のセル、または壁との重なりがあります");
        ImGui::Text("%s: %s",names[i],reason);
        if (status==PlacementStatus::NoFloor)
            ImGui::TextUnformatted(label(u8"床がないため、マーカーの高さは現在の位置を使用しています。"));
    }
    ImGui::TextUnformatted(label(u8"保存して反映するとフィールドを再読み込みし、開始位置に戻ります。"));
    if (ImGui::Button(label(u8"配置と倍率を保存して反映")))
    {
        SaveFieldPlacementSettings();

    }
    if (m_fieldSaveFailed) ImGui::TextUnformatted(label(u8"保存できませんでした。設定フォルダの書き込み権限を確認してください。"));
}



namespace
{
    /** @brief （概要）高さの違いに影響されず、守備範囲や射程を比較する。 */
    float DistanceXZ(const Vector3& a,const Vector3& b)
    { const float x=a.x-b.x,z=a.z-b.z; return std::sqrt(x*x+z*z); }
}




/** @brief （概要）守る建造物を選んで守備AIと範囲の表示設定を調整する。 */
void FieldScene::DrawGuardianSettings()
{
    const auto label=[](const char8_t* text) { return reinterpret_cast<const char*>(text); };
    using State=FieldGuardianAi::State;
    ImGui::Separator();
    ImGui::TextUnformatted(label(u8"フィールド守備AI（待機・追跡・攻撃・帰還）"));
    /** @details （詳細）既存の攻撃OFF設定を守備AI全体の停止スイッチとして引き継ぐ。再開しても帰還ロックは解除しない。 */
    if (ImGui::Checkbox(label(u8"守備AIの追跡・攻撃・帰還を有効にする"),&m_enemyAttackEnabled) && !m_enemyAttackEnabled)
    {
        for (size_t i=0;i<m_guardianAi.size();++i)
        {
            if (m_attacks[i+1].phase==AttackPhase::Prepare) m_attacks[i+1]={};
            m_guardianAi[i].moving=false;
        }
    }
    ImGui::TextWrapped(label(u8"初期状態はOFFです。有効にして保存すると次回も有効になります。攻撃射程は上の守護敵の通常攻撃射程で調整・保存します。"));
    /** @brief （概要）守る建造物の名前で調整・描画対象を選ぶ。実際の攻略順や敵AIは切り替えない。 */
    const char* guardianNames[]={label(u8"タワーを守る敵"),label(u8"ネクサスを守る敵")};
    ImGui::Combo(label(u8"調整・可視化する守備敵"),&m_selectedGuardian,guardianNames,2);
    m_selectedGuardian=(std::clamp)(m_selectedGuardian,0,1);
    const size_t i=static_cast<size_t>(m_selectedGuardian);
    {
        ImGui::PushID(static_cast<int>(i));
        auto& s=m_guardianSettings[i]; const auto& r=m_guardianAi[i];
        auto& visibility=m_guardianRangeVisibility[i];
        ImGui::TextUnformatted(i==0 ? label(u8"タワーの守備敵") : label(u8"ネクサスの守備敵"));
        ImGui::Checkbox(label(u8"索敵距離を表示（水色・敵が中心）"),&visibility.vision);
        ImGui::Checkbox(label(u8"攻撃射程を表示（橙・敵が中心）"),&visibility.attack);
        ImGui::Checkbox(label(u8"建造物からの守備範囲を表示（赤・建造物が中心）"),&visibility.leash);
        ImGui::TextWrapped(label(u8"選んだ敵の範囲だけ表示します。表示ON/OFFは敵ごとに保持し、下の保存ボタンで次回にも引き継げます。攻略順待ち・撃破済みでも配置確認用に表示できます。"));
        const char* state=r.machine.state==State::Idle ? label(u8"待機") : r.machine.state==State::Chase ? label(u8"追跡") :
            r.machine.state==State::Attack ? label(u8"攻撃") : label(u8"帰還（到着まで再追跡・再攻撃なし）");
        const auto reason=r.machine.reason;
        const char* why=reason==FieldGuardianAi::ReturnReason::Timeout ? label(u8"追跡時間超過") :
            reason==FieldGuardianAi::ReturnReason::Leash ? label(u8"守備範囲超過") :
            reason==FieldGuardianAi::ReturnReason::NoPath ? label(u8"追跡経路なし") : label(u8"なし");
        const bool defeated=GameSession::Campaign().guardianDefeated[i];
        ImGui::Text(label(u8"状態：%s / %s"),state,defeated ? label(u8"撃破済み") :
            !m_enemyAttackEnabled ? label(u8"AI停止中") : AvailableTarget()!=static_cast<int>(i) ? label(u8"攻略順待ち") : label(u8"行動中"));
        ImGui::Text(label(u8"帰還理由：%s / 追跡通算 %.2f 秒"),why,r.machine.elapsed);
        ImGui::Text(label(u8"建造物から %.1f / 待機場所まで %.1f"),DistanceXZ(m_guardians[i],m_structures[i]),DistanceXZ(m_guardians[i],m_guardianHomes[i]));
        ImGui::SliderFloat(label(u8"索敵距離"),&s.vision,50,1500,"%.0f");
        ImGui::SliderFloat(label(u8"移動速度（追跡・帰還）"),&s.speed,10,500,"%.0f");
        ImGui::SliderFloat(label(u8"最大追跡時間（攻撃を含む）"),&s.chaseSeconds,0.5f,60,"%.1f 秒");
        ImGui::SliderFloat(label(u8"建造物からの守備範囲"),&s.leash,50,2000,"%.0f");
        ImGui::SliderFloat(label(u8"帰還完了距離"),&s.arrival,0.5f,20,"%.1f");
        ImGui::SliderFloat(label(u8"経路の最短更新間隔"),&s.repathSeconds,0.1f,3,"%.2f 秒");
        ImGui::SliderFloat(label(u8"経路を更新する対象移動量"),&s.repathDistance,1,200,"%.0f");
        FieldGuardianAi::Sanitize(s);
        if (DistanceXZ(m_guardianHomes[i],m_structures[i])>=s.leash)
            ImGui::TextWrapped(label(u8"待機場所が守備範囲の外です。守備範囲を広げるか、敵と建造物の配置を調整してください。"));
        const char* route=r.phase==GuardianRuntime::Phase::Failed ? label(u8"接続・到達失敗") :
            r.phase==GuardianRuntime::Phase::Idle ? label(u8"完了・待機") : label(u8"分割探索中");
        ImGui::Text(label(u8"経路：%s / 更新まで %.2f 秒 / 探索 %llu 回 / 失敗 %llu 回"),route,r.retryRemaining,
            static_cast<unsigned long long>(r.requests),static_cast<unsigned long long>(r.failures));
        ImGui::Text(label(u8"展開 %llu ノード / 探索処理 %.3f ms / 最大 %.3f ms"),static_cast<unsigned long long>(r.expanded),r.sliceMs,r.peakSliceMs);
        ImGui::PopID();
    }
    if (ImGui::Button(label(u8"守備AIのパラメータ・有効状態・範囲表示を保存")))
    {
        SaveFieldGuardianSettings();

    }
    ImGui::SameLine();
    if (ImGui::Button(label(u8"守備AIパラメータを初期値に戻す"))) m_guardianSettings={};
    if (m_guardianSaveFailed) ImGui::TextUnformatted(label(u8"守備AI設定を保存できませんでした。"));
    ImGui::TextWrapped(label(u8"追跡中の攻撃でも制限時間は進みます。帰還時は攻撃確定・後スキを終えてから移動します。帰還中に被弾した場合の1対1移行は通常どおりです。帰還経路がない場合は瞬間移動せず間隔を空けて再試行します。"));
}
