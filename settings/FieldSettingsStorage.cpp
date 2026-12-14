/** @file
 * @brief （概要）フィールド設定の既存形式の読込・保存。
 * @details （詳細）探索状態はFieldSceneが所有する。移動・表示・設定で同じ状態を参照する。
 */
/** @details （詳細）保存処理の数値：各キーのclamp範囲は読込時の補正範囲、既定値は欠落・不正値の復旧用。
 * setprecisionは出力小数桁数、0/1は保存用のフラグ。
 * 配列の人物・部品番号は既存JSONの対応であり、順番を変えると別の設定として復元される。
 */
#include "../scene/FieldScene.h"
#include "FieldSettingsDetail.h"
#include "../system/scene/SceneManager.h"
#include "../system/platform/RuntimePaths.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iterator>
#include <queue>
#include <chrono>
#include <functional>
#include <limits>
using FieldSettingsDetail::ReadSetting;

/** @brief （概要）1対1の保存済み攻撃時間と補間値をフィールドへ読み込む。 */
void FieldScene::LoadAttackTiming()
{
    /** @details （詳細）1対1で保存した攻撃周期・割合・補間を探索でも使う。未保存なら対戦の初期値を使う。 */
    std::ifstream file(RuntimePaths::Settings("spacing_match_settings.json"), std::ios::binary);
    if (!file) return;
    const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    ReadSetting(json,"attackCycle",m_attackTimings[0].cycle);
    ReadSetting(json,"enemyAttackCycle",m_attackTimings[1].cycle);
    ReadSetting(json,"playerAttackPrepareRatio",m_attackTimings[0].prepare);
    ReadSetting(json,"playerAttackCommitRatio",m_attackTimings[0].commit);
    ReadSetting(json,"playerAttackRecoveryRatio",m_attackTimings[0].recovery);
    ReadSetting(json,"enemyAttackPrepareRatio",m_attackTimings[1].prepare);
    ReadSetting(json,"enemyAttackCommitRatio",m_attackTimings[1].commit);
    ReadSetting(json,"enemyAttackRecoveryRatio",m_attackTimings[1].recovery);
    ReadSetting(json,"attackEntryTransitionSeconds",m_attackEntryBlend);
    ReadSetting(json,"attackTransitionSeconds",m_attackExitBlend);
    ReadSetting(json,"locomotionTransitionSeconds",m_locomotionBlend);
    for (auto& timing : m_attackTimings)
    {
        timing.cycle = (std::clamp)(timing.cycle,0.2f,3.0f);
        timing.prepare = (std::clamp)(timing.prepare,0.05f,0.90f);
        timing.commit = (std::clamp)(timing.commit,0.05f,0.90f);
        timing.recovery = (std::clamp)(timing.recovery,0.05f,0.90f);
        const float total = timing.prepare + timing.commit + timing.recovery;
        timing.prepare /= total; timing.commit /= total; timing.recovery /= total;
    }
    m_attackEntryBlend = (std::clamp)(m_attackEntryBlend,0.0f,1.0f);
    m_attackExitBlend = (std::clamp)(m_attackExitBlend,0.0f,1.0f);
    m_locomotionBlend = (std::clamp)(m_locomotionBlend,0.0f,1.0f);
}

/** @brief （概要）背景とミニマップの保存値を従来の範囲へ補正して読む。 */
void FieldScene::LoadFieldVisualSettings()
{
    /** @details （詳細）未保存の項目は従来の見た目を保ち、保存値だけを安全な範囲へ収めて復元する。 */
    std::ifstream backdropSettings(RuntimePaths::Settings("field_backdrop_settings.json"), std::ios::binary);
    if (backdropSettings)
    {
        const std::string json((std::istreambuf_iterator<char>(backdropSettings)), std::istreambuf_iterator<char>());
        float value = 0.0f;
        if (ReadSetting(json, "showForest", value)) m_backdropSettings.showForest = value >= 0.5f;
        if (ReadSetting(json, "showShadow", value)) m_backdropSettings.showShadow = value >= 0.5f;
        if (ReadSetting(json, "showMist", value)) m_backdropSettings.showMist = value >= 0.5f;
        ReadSetting(json, "brightness", m_backdropSettings.brightness);
        ReadSetting(json, "forestScale", m_backdropSettings.forestScale);
        ReadSetting(json, "shadowOpacity", m_backdropSettings.shadowOpacity);
        ReadSetting(json, "mistDensity", m_backdropSettings.mistDensity);
        m_backdropSettings.brightness = (std::clamp)(m_backdropSettings.brightness, 0.0f, 2.0f);
        m_backdropSettings.forestScale = (std::clamp)(m_backdropSettings.forestScale, 0.25f, 4.0f);
        m_backdropSettings.shadowOpacity = (std::clamp)(m_backdropSettings.shadowOpacity, 0.0f, 1.0f);
        m_backdropSettings.mistDensity = (std::clamp)(m_backdropSettings.mistDensity, 0.0f, 2.0f);
    }
    /** @details （詳細）ミニマップの表示設定だけを復元し、配置や対戦設定のファイルは変更しない。 */
    std::ifstream miniSettings(RuntimePaths::Settings("field_minimap.txt"));
    int visible = 1;
    float size = 240.0f, right = 16.0f, bottom = 16.0f;
    if (miniSettings >> visible >> size >> right >> bottom &&
        std::isfinite(size) && std::isfinite(right) && std::isfinite(bottom))
    {
        m_showMiniMap = visible != 0;
        m_miniMapSize = (std::clamp)(size, 120.0f, 500.0f);
        m_miniMapRight = (std::max)(0.0f, right);
        m_miniMapBottom = (std::max)(0.0f, bottom);
        /** @details （詳細）旧設定には倍率がないため1倍を維持し、追加値がある時だけ復元する。 */
        float widthScale = 1.0f, heightScale = 1.0f;
        if (miniSettings >> widthScale >> heightScale && std::isfinite(widthScale) && std::isfinite(heightScale))
        {
            m_miniMapCameraWidthScale = (std::clamp)(widthScale, 0.1f, 3.0f);
            m_miniMapCameraHeightScale = (std::clamp)(heightScale, 0.1f, 3.0f);
        }
    }
}

/** @brief （概要）射程・守備AI・HPゲージの保存値を従来の優先順で読む。 */
void FieldScene::LoadFieldCombatDisplaySettings()
{
    /** @details （詳細）未保存時は1対1の保存済み射程を両者の初期値とする。 */
    std::ifstream battleRange(RuntimePaths::Settings("spacing_match_settings.json"), std::ios::binary);
    if (battleRange)
    {
        const std::string json((std::istreambuf_iterator<char>(battleRange)), std::istreambuf_iterator<char>());
        float range = 185.0f;
        if (ReadSetting(json, "attackRange", range))
            m_playerAttackRange = m_enemyAttackRange = (std::clamp)(range, 50.0f, 500.0f);
    }
    /** @details （詳細）フィールド専用の保存値があれば初期値より優先する。 */
    std::ifstream fieldRange(RuntimePaths::Settings("field_attack_range.txt"));
    float playerRange = 0.0f, enemyRange = 0.0f;
    if (fieldRange >> playerRange >> enemyRange && std::isfinite(playerRange) && std::isfinite(enemyRange))
    {
        m_playerAttackRange = (std::clamp)(playerRange, 50.0f, 500.0f);
        m_enemyAttackRange = (std::clamp)(enemyRange, 50.0f, 500.0f);
    }
    LoadGuardianSettings();
    /** @details （詳細）ゲージ位置のみ独立して読み込む。旧保存データで未設定なら従来の値を保つ。
     * 全対象の値が正常な場合だけ反映し、不完全なファイルで一部だけ変わることを防ぐ。 */
    std::ifstream gaugeSettings(RuntimePaths::Settings("field_hp_gauge_offsets.txt"));
    auto loadedGaugeOffsets = m_gaugeOffsets;
    bool validGaugeOffsets = true;
    for (auto& offset : loadedGaugeOffsets)
    {
        if (!(gaugeSettings >> offset.x >> offset.y) || !std::isfinite(offset.x) || !std::isfinite(offset.y))
        {
            validGaugeOffsets = false;
            break;
        }
        offset.x = (std::clamp)(offset.x, -50.0f, 50.0f);
        offset.y = (std::clamp)(offset.y, -50.0f, 50.0f);
    }
    if (validGaugeOffsets) m_gaugeOffsets = loadedGaugeOffsets;
    /** @details （詳細）旧ファイルの位置データに続けてサイズを読む。サイズが未保存でも位置は維持する。 */
    auto loadedGaugeScales = m_gaugeScales;
    bool validGaugeScales = validGaugeOffsets;
    for (auto& scale : loadedGaugeScales)
    {
        if (!(gaugeSettings >> scale.x >> scale.y) || !std::isfinite(scale.x) || !std::isfinite(scale.y))
        {
            validGaugeScales = false;
            break;
        }
        scale.x = (std::clamp)(scale.x, 0.05f, 1.5f);
        scale.y = (std::clamp)(scale.y, 0.05f, 1.5f);
    }
    if (validGaugeScales) m_gaugeScales = loadedGaugeScales;
}

/** @brief （概要）配置・マップ倍率・HP表示寸法を旧形式との互換性を保って読む。 */
void FieldScene::LoadFieldPlacementSettings()
{
    /** @details （詳細）保存した配置を読み、未保存なら既定の位置を使う。 */
    std::ifstream placement(RuntimePaths::Settings("field_positions.txt"));
    if (placement)
    {
        Vector3 start = m_playerStart;
        auto guardians = m_guardians;
        auto structures = m_structures;
        if (placement >> start.x >> start.z >> guardians[0].x >> guardians[0].z >>
            guardians[1].x >> guardians[1].z >> structures[0].x >> structures[0].z >>
            structures[1].x >> structures[1].z)
        {
            m_playerStart = start; m_guardians = guardians; m_structures = structures;
            /** @details （詳細）旧形式の配置ファイルには倍率がないため、既定値1.0を使う。 */
            float savedScale = 1.0f;
            if (placement >> savedScale && std::isfinite(savedScale))
                m_mapScale = (std::clamp)(savedScale,0.25f,1.5f);
            /** @details （詳細）HPバー設定が未保存の旧形式では既定のサイズと高さを使う。 */
            float ch=0, sh=0, cw=0, cy=0, sw=0, sy=0;
            if (placement >> ch >> sh >> cw >> cy >> sw >> sy &&
                std::isfinite(ch) && std::isfinite(sh) && std::isfinite(cw) &&
                std::isfinite(cy) && std::isfinite(sw) && std::isfinite(sy))
            {
                m_characterBarHeight=(std::clamp)(ch,0.0f,100.0f);
                m_structureBarHeight=(std::clamp)(sh,0.0f,100.0f);
                m_characterBarWidth=(std::clamp)(cw,30.0f,200.0f);
                m_characterBarSizeY=(std::clamp)(cy,8.0f,50.0f);
                m_structureBarWidth=(std::clamp)(sw,30.0f,250.0f);
                m_structureBarSizeY=(std::clamp)(sy,8.0f,50.0f);
            }
        }
    }
}

/** @brief （概要）復帰時に身体サイズの変更を確認し、変化した場合だけ再構築する。 */
void FieldScene::RefreshFieldModelSettings()
{
    /** @details （詳細）対戦中にモデルサイズが変更された場合だけ、判定とグリッドを新しいサイズへ合わせる。 */
    float multiplier=m_loadedModelScaleMultiplier;
    std::ifstream modelSettings(RuntimePaths::Settings("player_model_settings.json"),std::ios::binary);
    if (modelSettings)
    {
        const std::string json((std::istreambuf_iterator<char>(modelSettings)),std::istreambuf_iterator<char>());
        if (ReadSetting(json,"characterScaleMultiplier",multiplier))
        {
            multiplier=(std::clamp)(multiplier,0.5f,3.0f);
            if (std::abs(multiplier-m_loadedModelScaleMultiplier)>0.0001f)
            {
                const float ratio=multiplier/m_loadedModelScaleMultiplier;
                m_archerScale*=ratio; m_archerGroundOffset*=ratio;
                m_bodyHeight*=ratio; m_bodyRadius*=ratio;
                m_loadedModelScaleMultiplier=multiplier;
                RebuildNavigationGrid();
            }
        }
    }
}

/** @brief （概要）ミニマップの表示と配置を保存する。 */
void FieldScene::SaveFieldMiniMapSettings()
{
        /** @details （詳細）表示・配置に加えてカメラ枠の縦横倍率を保存し、次回起動時に復元する。 */
        const auto path = RuntimePaths::Settings("field_minimap.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << (m_showMiniMap ? 1 : 0) << ' ' << m_miniMapSize << ' '
            << m_miniMapRight << ' ' << m_miniMapBottom << '\n'
            << m_miniMapCameraWidthScale << ' ' << m_miniMapCameraHeightScale << '\n';
        m_miniMapSaveFailed = !RuntimePaths::CommitSettings(out, path);
}

/** @brief （概要）背景の明るさ・影・霧を保存する。 */
void FieldScene::SaveFieldBackdropSettings()
{
        /** @details （詳細）背景専用の設定へ保存する。配置や対戦の設定値は書き換えない。 */
        const auto path = RuntimePaths::Settings("field_backdrop_settings.json");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << "{\n  \"showForest\": " << static_cast<int>(m_backdropSettings.showForest)
            << ",\n  \"showShadow\": " << static_cast<int>(m_backdropSettings.showShadow)
            << ",\n  \"showMist\": " << static_cast<int>(m_backdropSettings.showMist)
            << ",\n  \"brightness\": " << m_backdropSettings.brightness
            << ",\n  \"forestScale\": " << m_backdropSettings.forestScale
            << ",\n  \"shadowOpacity\": " << m_backdropSettings.shadowOpacity
            << ",\n  \"mistDensity\": " << m_backdropSettings.mistDensity << "\n}\n";
        m_backdropSaveFailed = !RuntimePaths::CommitSettings(out, path);
        m_backdropSaveAttempted = true;
}

/** @brief （概要）HPゲージの位置と大きさを保存する。 */
void FieldScene::SaveFieldGaugeSettings()
{
        /** @details （詳細）配置と分離して保存し、保存時にもキャラクターの位置や試合進行を保つ。 */
        const auto path = RuntimePaths::Settings("field_hp_gauge_offsets.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        for (const auto& offset : m_gaugeOffsets) out << offset.x << ' ' << offset.y << '\n';
        for (const auto& scale : m_gaugeScales) out << scale.x << ' ' << scale.y << '\n';
        m_gaugeSaveFailed = !RuntimePaths::CommitSettings(out, path);
}

/** @brief （概要）フィールド専用の射程を保存する。 */
void FieldScene::SaveFieldRangeSettings()
{
        /** @details （詳細）配置とは別に保存し、射程変更だけでマップを再構築しない。 */
        const auto path = RuntimePaths::Settings("field_attack_range.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << m_playerAttackRange << ' ' << m_enemyAttackRange << '\n';
        m_rangeSaveFailed = !RuntimePaths::CommitSettings(out, path);
}

/** @brief （概要）配置・倍率・HP表示を保存し、成功時だけ再読込を予約する。 */
void FieldScene::SaveFieldPlacementSettings()
{
        const auto path = RuntimePaths::Settings("field_positions.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out << m_editPlayerStart.x << ' ' << m_editPlayerStart.z << '\n';
        for (const auto& p : m_editGuardians) out << p.x << ' ' << p.z << '\n';
        for (const auto& p : m_editStructures) out << p.x << ' ' << p.z << '\n';
        out << m_editMapScale << '\n';
        out << m_characterBarHeight << ' ' << m_structureBarHeight << ' ' << m_characterBarWidth << ' '
            << m_characterBarSizeY << ' ' << m_structureBarWidth << ' ' << m_structureBarSizeY << '\n';
        m_fieldSaveFailed = !RuntimePaths::CommitSettings(out,path);
        if (!m_fieldSaveFailed) SceneManager::SetCurrentScene("FieldScene");
}


/** @brief （概要）守備AIと範囲表示のバージョン1・2を従来どおり読み込む。 */
void FieldScene::LoadGuardianSettings()
{
    std::ifstream input(RuntimePaths::Settings("field_guardian_ai.txt"));
    int version=0,enabled=0;
    auto settings=m_guardianSettings;
    if (!(input>>version>>enabled) || (version!=1 && version!=2) || (enabled!=0 && enabled!=1)) return;
    for (auto& s:settings)
    {
        if (!(input>>s.vision>>s.speed>>s.chaseSeconds>>s.leash>>s.arrival>>s.repathSeconds>>s.repathDistance)) return;
        FieldGuardianAi::Sanitize(s);
    }
    /** @details （詳細）2体分を読み切った場合だけ反映し、途中までのファイルで片方だけ変わることを防ぐ。 */
    m_guardianSettings=settings;
    m_enemyAttackEnabled=enabled!=0;
    /** @details （詳細）旧形式の行動設定はそのまま使い、新形式にだけ対象選択と範囲表示を追加する。
     * 表示設定が途中までしか読めない場合は、表示だけ初期値を維持する。 */
    if (version==2)
    {
        int selected=0;
        auto visibility=m_guardianRangeVisibility;
        if (!(input>>selected) || selected<0 || selected>=static_cast<int>(visibility.size())) return;
        for (auto& v:visibility)
        {
            int vision=0,attack=0,leash=0;
            if (!(input>>vision>>attack>>leash) || (vision!=0 && vision!=1) ||
                (attack!=0 && attack!=1) || (leash!=0 && leash!=1)) return;
            v.vision=vision!=0; v.attack=attack!=0; v.leash=leash!=0;
        }
        m_selectedGuardian=selected; m_guardianRangeVisibility=visibility;
    }
}

/** @brief （概要）守備AIと範囲表示の既存バージョン2形式を保存する。 */
void FieldScene::SaveFieldGuardianSettings()
{
        const auto path=RuntimePaths::Settings("field_guardian_ai.txt");
        std::ofstream out(RuntimePaths::TemporarySettings(path));
        out.precision(9); out<<2<<' '<<(m_enemyAttackEnabled ? 1 : 0)<<'\n';
        for (const auto& s:m_guardianSettings)
            out<<s.vision<<' '<<s.speed<<' '<<s.chaseSeconds<<' '<<s.leash<<' '<<s.arrival<<' '<<s.repathSeconds<<' '<<s.repathDistance<<'\n';
        out<<m_selectedGuardian<<'\n';
        for (const auto& v:m_guardianRangeVisibility) out<<v.vision<<' '<<v.attack<<' '<<v.leash<<'\n';
        m_guardianSaveFailed=!RuntimePaths::CommitSettings(out,path);
}
