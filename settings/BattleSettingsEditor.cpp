/** @file
 * @brief （概要）対戦設定のImGui編集画面。
 * @details （詳細）設定値の所有者はBattleSceneのまま、処理の担当ファイルを分離する。 */
/** @details （詳細）編集用数値の表記：Slider/Dragの最小・最大は右側ラベルに対応する設定の編集範囲、Dragの直後の小数はマウス移動への感度。
 * %.nfのnは表示小数桁数で保存精度ではない。
 * 色は0～1またはIM_COL32の0～255、単位は各項目の秒・倍率・px表示に従う。
 * 採用範囲の実測根拠は未記録のものを含む。
 */
#include "../gameplay/session/GameSession.h"
#include "../system/core/FrameRate.h"
#include "../system/platform/RuntimePaths.h"
#include "../system/audio/BgmManager.h"
#include "GlobalAudioSettings.h"
#include "../system/audio/MenuAudio.h"
#include "ControlMode.h"
#include "../gameplay/ai/AiTacticalEvaluator.h"
#include    <memory>
#include	<string>
#include	<array>
#include	<cstdint>
#include	<cfloat>
#include	<filesystem>
#include	<string_view>
#include	<utility>
#include	<vector>
#include	<cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iterator>
#include	"../scene/BattleScene.h"
#include	"../system/rendering/CShader.h"
#include	"../system/resources/MeshManager.h"
#include	"../system/rendering/CStaticMesh.h"
#include	"../system/rendering/CStaticMeshRenderer.h"
#include	"../system/rendering/Renderer.h"
#include	"../system/math/Transform.h"
#include	"../system/rendering/C3DShape.h"
#include	"../system/rendering/LineDrawer.h"
#include	"../system/core/CommonTypes.h"
#include	"../system/rendering/PlaneDrawer.h"
#include	"../system/imgui/imgui.h"
#include	"../system/rendering/CPlane.h"
#include	"../system/collision/Collision.h"
#include	"../gameplay/characters/Player.h"
#include	"../gameplay/world/Field.h"
#include	"../gameplay/world/Wall.h"
#include	"../system/core/RandomEngine.h"
#include	"../system/rendering/SphereDrawer.h"
#include    "../system/rendering/CylinderDrawer.h"
#include    "../system/rendering/ConeDrawer.h"
#include    "../system/rendering/BoxDrawer.h"
#include    "../system/rendering/CapsuleDrawer.h"
#include	"../system/input/InputManager.h"
#include	"../system/scene/SceneManager.h"
#include    "../system/math/Utility.h"
#include <algorithm>
#include "../gameplay/battle/MatchCombatRules.h"
#include "../gameplay/ai/AiStateMachine.h"
#include "../ui/common/ForestUi.h"

#include "BattleSettingsDetail.h"

/** @brief （概要）成功ボーナスの独立ON/OFF・秒数・倍率と保存を提供する。 */
void BattleScene::DebugSpacingBonus()
{
    if(!ImGui::CollapsingHeader(UiUtf8(u8"スペーシング成功ボーナス")))return;
    ImGui::PushID("SpacingBonus");auto& s=m_spacingSettings.spacingBonus;
    ImGui::TextWrapped(UiUtf8(u8"演出のON/OFFと再生間隔には影響されません。連続成功は残り時間を更新し、倍率は累積しません。チュートリアルは対象外です。"));
    ImGui::TextUnformatted(UiUtf8(u8"1. 一定時間の無敵"));
    ImGui::Checkbox(UiUtf8(u8"成功時に無敵を付与"),&s.invulnerabilityEnabled);
    ImGui::BeginDisabled(!s.invulnerabilityEnabled);
    ImGui::DragFloat(UiUtf8(u8"無敵時間"),&s.invulnerabilitySeconds,.01f,0,3,"%.2f 秒");
    ImGui::EndDisabled();
    ImGui::TextWrapped(UiUtf8(u8"敵の通常攻撃とQのダメージだけを無効化します。敵陣ダメージは受けます。無敵中は青白い輪を表示します。"));
    ImGui::Checkbox(UiUtf8(u8"足元の青白い輪を表示"),&s.invulnerabilityRingEnabled);
    ImGui::TextWrapped(UiUtf8(u8"輪を消しても、無敵・人物の輪郭光・防御SEは有効です。"));
    ImGui::TextUnformatted(UiUtf8(u8"防いだ瞬間の表示"));
    ImGui::Checkbox(UiUtf8(u8"防御時の光の膜を表示"),&s.guardMembraneEnabled);
    ImGui::Checkbox(UiUtf8(u8"防御時の火花を表示"),&s.guardSparksEnabled);
    /** @details （詳細）通常矢・Qの順に分類し、膜と火花の設定を互いに連動させない。 */
    for(int side=0;side<2;++side) {
        ImGui::PushID(side);
        if(ImGui::TreeNodeEx(UiUtf8(side==0 ? u8"通常矢を防いだ時" : u8"Qを防いだ時"),ImGuiTreeNodeFlags_DefaultOpen)) {
            auto& appearance=s.guardAppearance[side];
            const auto edit=[&](const char* heading,GuardPartAppearance& part,bool enabled) {
                ImGui::PushID(heading);ImGui::TextUnformatted(heading);ImGui::BeginDisabled(!enabled);
                ImGui::DragFloat(UiUtf8(u8"大きさ"),&part.scale,.01f,.1f,5,"%.2f 倍");
                ImGui::SliderFloat(UiUtf8(u8"濃さ"),&part.opacity,0,1,"%.2f");
                ImGui::DragFloat(UiUtf8(u8"表示時間"),&part.seconds,.01f,.05f,2,"%.2f 秒");
                ImGui::EndDisabled();ImGui::PopID();
            };
            edit(UiUtf8(u8"光の膜"),appearance.membrane,s.guardMembraneEnabled);
            ImGui::Spacing();
            edit(UiUtf8(u8"火花"),appearance.sparks,s.guardSparksEnabled);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    ImGui::TextWrapped(UiUtf8(u8"大きさは元の表示への倍率、濃さは0で透明・1で従来の濃さ。表示時間はスローに影響されない実秒数で、膜と火花は別々にフェードします。"));
    ImGui::TextWrapped(UiUtf8(u8"膜・火花を消しても無敵と防御SEは有効です。通常矢とQは別の音で、連続防御音は実時間0.1秒間隔に制限します。"));
    ImGui::Separator();ImGui::TextUnformatted(UiUtf8(u8"2. 次の通常攻撃を高速化"));
    ImGui::Checkbox(UiUtf8(u8"次の通常攻撃を高速化"),&s.fastAttackEnabled);
    ImGui::BeginDisabled(!s.fastAttackEnabled);
    ImGui::DragFloat(UiUtf8(u8"準備・確定の速度倍率"),&s.attackMultiplier,.01f,1,3,"%.2f 倍");
    ImGui::DragFloat(UiUtf8(u8"高速反撃の有効時間"),&s.attackSeconds,.05f,0,10,"%.2f 秒");
    ImGui::EndDisabled();
    ImGui::TextWrapped(UiUtf8(u8"次に開始する通常攻撃だけが対象（資源への攻撃を含む）。後隙と次の攻撃開始までの周期は維持します。発射で消費し、準備キャンセルでは期限まで保持します。通常攻撃アイコンの金色が有効状態です。"));
    ImGui::TextWrapped(UiUtf8(u8"時間はスローと一時停止を反映した戦闘時間です。設定OFFで未消費の権利を解除し、開始済み攻撃の時間は変更しません。"));
    s=s.Validated();
    if(ImGui::Button(UiUtf8(u8"成功ボーナスを保存")))m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"成功ボーナスを保存しました") : UiUtf8(u8"保存に失敗しました");
    ImGui::SameLine();
    if(ImGui::Button(UiUtf8(u8"成功ボーナスを初期値に戻す"))){s={};if(m_player)m_player->SuccessBonus().Reset();}
    ImGui::PopID();
}

/** @brief （概要）成功演出の場所を分類見出しと単位で示し、保存・初期値復帰を提供する。
 * @details （詳細）成功判定と課題ごとの適用範囲は編集項目にせず、見た目・音・時間だけを変更する。 */
void BattleScene::DebugSpacingSuccess()
{
    if (!ImGui::CollapsingHeader(UiUtf8(u8"スペーシング成功演出"))) return;
    ImGui::PushID("SpacingSuccessSettings");
    auto& s=m_spacingSettings.spacingSuccess;
    ImGui::TextWrapped(UiUtf8(u8"敵の通常攻撃が確定する前に、自分が射程から離れた時の演出です。チュートリアルでは通常攻撃のスペーシング課題だけに適用します。"));
    const auto section=[](const char* title){return ImGui::TreeNodeEx(title,ImGuiTreeNodeFlags_DefaultOpen);};
    if (section(UiUtf8(u8"1. 全体"))) {
        ImGui::Checkbox(UiUtf8(u8"成功演出を有効にする"),&s.enabled);
        ImGui::TreePop();
    }
    ImGui::BeginDisabled(!s.enabled);
    if (section(UiUtf8(u8"2. 基本反応：リング・文字・SEの再生間隔"))) {
        ImGui::DragFloat(UiUtf8(u8"基本反応の最短間隔"),&s.basicInterval,.05f,0,30,"%.2f 秒");
        ImGui::TextWrapped(UiUtf8(u8"待ち時間中の成功は省略し、後からまとめて再生しません。"));ImGui::TreePop();
    }
    if (section(UiUtf8(u8"3. 金色リング：足元の表示"))) {
        ImGui::Checkbox(UiUtf8(u8"リングを表示"),&s.ringEnabled);
        ImGui::BeginDisabled(!s.ringEnabled);
        ImGui::DragFloat(UiUtf8(u8"リングの大きさ"),&s.ringScale,.01f,.1f,5,"%.2f 倍");
        ImGui::DragFloat(UiUtf8(u8"リングの光の強さ"),&s.ringStrength,.01f,0,3,"%.2f 倍");
        ImGui::DragFloat(UiUtf8(u8"リングの表示時間"),&s.ringSeconds,.01f,.05f,3,"%.2f 秒");
        ImGui::EndDisabled();ImGui::TreePop();
    }
    if (section(UiUtf8(u8"4. 成功文字：頭上の『間合い成功』"))) {
        ImGui::Checkbox(UiUtf8(u8"成功文字を表示"),&s.textEnabled);
        ImGui::BeginDisabled(!s.textEnabled);
        ImGui::DragFloat(UiUtf8(u8"文字の横位置"),&s.textX,.1f,-1000,1000,"%.1f px");
        ImGui::DragFloat(UiUtf8(u8"文字の縦位置"),&s.textY,.1f,-1000,1000,"%.1f px");
        ImGui::TextWrapped(UiUtf8(u8"既定の頭上位置から、横＋で右、縦＋で下。位置と文字サイズは720p基準です。"));
        ImGui::DragFloat(UiUtf8(u8"文字サイズ"),&s.textSize,.1f,8,80,"%.1f px");
        ImGui::DragFloat(UiUtf8(u8"文字の表示時間"),&s.textSeconds,.01f,.05f,3,"%.2f 秒");
        ImGui::EndDisabled();ImGui::TreePop();
    }
    if (section(UiUtf8(u8"5. SE：弓の引き絞り音"))) {
        ImGui::Checkbox(UiUtf8(u8"成功SEを再生"),&s.soundEnabled);
        ImGui::BeginDisabled(!s.soundEnabled);
        ImGui::SliderFloat(UiUtf8(u8"成功SEの個別音量"),&s.volume,0,1,"%.2f");
        ImGui::TextWrapped(UiUtf8(u8"全体SE音量 × 対戦SE音量 × この個別音量で再生します。"));
        ImGui::EndDisabled();ImGui::TreePop();
    }
    if (section(UiUtf8(u8"6. 強調演出：スロー・減彩度"))) {
        ImGui::DragFloat(UiUtf8(u8"強調演出の最短間隔"),&s.emphasisInterval,.1f,0,60,"%.2f 秒");
        ImGui::TextWrapped(UiUtf8(u8"強調の待ち時間中でも、基本反応は上の間隔に従って再生します。"));
        ImGui::Checkbox(UiUtf8(u8"スローを有効にする"),&s.slowEnabled);
        ImGui::BeginDisabled(!s.slowEnabled);
        ImGui::SliderFloat(UiUtf8(u8"スロー時の速度倍率"),&s.slowScale,.1f,1,"%.2f 倍");
        ImGui::EndDisabled();
        ImGui::DragFloat(UiUtf8(u8"強調の継続時間"),&s.holdSeconds,.01f,0,1,"%.2f 秒");
        ImGui::DragFloat(UiUtf8(u8"元に戻るまでの時間"),&s.recoverySeconds,.01f,0,1,"%.2f 秒");
        ImGui::TextWrapped(UiUtf8(u8"継続・復帰時間はスローと減彩度で共通です。実時間で進みます。"));
        ImGui::Checkbox(UiUtf8(u8"画面の彩度を落とす"),&s.desaturationEnabled);
        ImGui::BeginDisabled(!s.desaturationEnabled);
        ImGui::SliderFloat(UiUtf8(u8"減彩度の強さ"),&s.desaturation,0,1,"%.2f");
        ImGui::EndDisabled();ImGui::TreePop();
    }
    ImGui::EndDisabled();
    s=s.Validated();
    ImGui::Separator();
    if (ImGui::Button(UiUtf8(u8"スペーシング成功演出を保存")))
        m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"スペーシング成功演出を保存しました") : UiUtf8(u8"保存に失敗しました");
    ImGui::SameLine();
    if (ImGui::Button(UiUtf8(u8"成功演出を初期値に戻す"))) {
        s=SpacingSuccessSettings{};m_spacingSuccess.Reset();m_sound.Stop(SOUND_LABEL_SPACING_SUCCESS);
    }
    ImGui::TextWrapped(UiUtf8(u8"変更はその場で反映します。次回にも使う場合は保存してください。初期値へ戻す操作は成功演出の項目だけが対象です。"));
    ImGui::PopID();
}

/** @brief （概要）現在選んでいる操作方式のガイドを個別に配置する。
 * @details （詳細）位置は1280×720基準のピクセルで、横＋が右、縦＋が下。両方式の設定をまとめて保存する。 */
void BattleScene::DebugControlGuide()
{
	if (!ImGui::CollapsingHeader(UiUtf8(u8"画面下の操作ガイド"))) return;
	const int mode=(ControlMode::Get()==ControlMode::Mode::Easy) ? 0 : 1;
	auto& layout=m_spacingSettings.controlGuides[mode];
	ImGui::TextUnformatted(UiUtf8(mode==0 ? u8"編集中：簡単操作" : u8"編集中：通常操作"));
	ImGui::Checkbox(UiUtf8(u8"操作ガイドを表示"),&layout.visible);
	ImGui::DragFloat2(UiUtf8(u8"ガイド全体の位置"),&layout.offset.x,0.1f,-2000,2000,"%.2f");
	ImGui::DragFloat(UiUtf8(u8"ガイド全体の大きさ"),&layout.scale,0.01f,0.25f,2.5f,"%.2f");
	ImGui::Checkbox(UiUtf8(u8"ガイドの背景を表示"),&layout.backgroundVisible);
	ImGui::DragFloat2(UiUtf8(u8"背景だけの位置"),&layout.backgroundOffset.x,0.1f,-2000,2000,"%.2f");
	ImGui::DragFloat2(UiUtf8(u8"背景の横幅・縦幅倍率"),&layout.backgroundSize.x,0.01f,0.1f,4,"%.2f");
	const char* names[]={UiUtf8(u8"移動・対象を攻撃"),UiUtf8(u8"攻撃移動"),UiUtf8(u8"Qスキル"),UiUtf8(u8"停止")};
	for (int i=0;i<4;++i)
	{
		ImGui::PushID(i);
		if (ImGui::TreeNode(names[i]))
		{
			auto& part=layout.parts[i];
			ImGui::Checkbox(UiUtf8(u8"表示"),&part.visible);
			ImGui::DragFloat2(UiUtf8(u8"項目全体の位置補正"),&part.offset.x,0.1f,-2000,2000,"%.2f");
			ImGui::DragFloat(UiUtf8(u8"項目全体の大きさ"),&part.scale,0.01f,0.25f,3,"%.2f");
			ImGui::DragFloat2(UiUtf8(u8"アイコンだけの位置"),&part.iconOffset.x,0.1f,-2000,2000,"%.2f");
			ImGui::DragFloat(UiUtf8(u8"アイコンだけの大きさ"),&part.iconScale,0.01f,0.25f,3,"%.2f");
			if (mode==1 && i==1)
			{
				ImGui::DragFloat2(UiUtf8(u8"Aキーアイコンだけの位置"),&part.aKeyOffset.x,0.1f,-2000,2000,"%.2f");
				ImGui::DragFloat2(UiUtf8(u8"＋記号だけの位置"),&part.plusOffset.x,0.1f,-2000,2000,"%.2f");
				ImGui::DragFloat(UiUtf8(u8"＋記号だけの大きさ"),&part.plusScale,0.01f,0.25f,4,"%.2f");
				ImGui::DragFloat2(UiUtf8(u8"左クリックアイコンだけの位置"),&part.leftMouseOffset.x,0.1f,-2000,2000,"%.2f");
				ImGui::TextWrapped(UiUtf8(u8"Aキー・＋・左クリックはそれぞれ独立して移動します。共通のアイコン位置補正は3つすべてに適用されます。"));
			}
			ImGui::DragFloat2(UiUtf8(u8"文字だけの位置"),&part.textOffset.x,0.1f,-2000,2000,"%.2f");
			ImGui::DragFloat(UiUtf8(u8"文字だけの大きさ"),&part.textScale,0.01f,0.25f,3,"%.2f");
			ImGui::TextWrapped(UiUtf8(u8"アイコンと説明文は独立しています。A・Q・Sのキー名と＋はアイコン側の調整に含みます。"));
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	ImGui::TextWrapped(UiUtf8(u8"画面下中央が基準。横＋は右、縦＋は下。各項目の変更は背景や他の項目に影響しません。操作方式ごとに保存します。"));
	if (ImGui::Button(UiUtf8(u8"操作ガイドの配置を保存")))
		m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"操作ガイドの配置を保存しました") : UiUtf8(u8"保存に失敗しました");
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"この操作方式のガイドを初期値に戻す"))) layout=SpacingMatchSettings::ControlGuideLayout{};
}

/** @brief （概要）秒読みと開戦の位置・大きさ・光を調整し、同じ対戦設定ファイルへ保存する。 */
void BattleScene::DebugBattleCountdown()
{
	if (!ImGui::CollapsingHeader(UiUtf8(u8"ゲーム開始のカウントダウン・開戦"))) return;
	auto& settings=m_spacingSettings.countdown;
	ImGui::TextUnformatted(UiUtf8(u8"カウントダウン（3・2・1）"));
	ImGui::DragFloat(UiUtf8(u8"秒読みの横位置"),&settings.countdownX,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"秒読みの縦位置"),&settings.countdownY,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"秒読みの大きさ"),&settings.countdownScale,.005f,.1f,4,UiUtf8(u8"%.3f倍"));
	ImGui::SliderFloat(UiUtf8(u8"数字の拡縮の強さ"),&settings.digitPopStrength,0,1,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"秒読みの光の強さ"),&settings.countdownLightStrength,0,3,UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"秒読みの音量（3音共通）"),&settings.countdownVolume,0,1,"%.2f");
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"開戦"));
	ImGui::DragFloat(UiUtf8(u8"開戦の横位置"),&settings.startX,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"開戦の縦位置"),&settings.startY,.1f,-2000,2000,UiUtf8(u8"%.2f px"));
	ImGui::DragFloat(UiUtf8(u8"開戦の大きさ"),&settings.startScale,.005f,.1f,4,UiUtf8(u8"%.3f倍"));
	ImGui::SliderFloat(UiUtf8(u8"開戦の光の強さ"),&settings.startLightStrength,0,3,UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"開戦の音量"),&settings.startVolume,0,1,"%.2f");
	settings=settings.Validated();
	ImGui::TextWrapped(UiUtf8(u8"位置は標準位置からの移動量です。横＋は右、縦＋は下。1280×720を基準に画面サイズへ追従します。大きさは枠・文字・光をまとめて変更します。"));
	ImGui::TextWrapped(UiUtf8(u8"数字の拡縮は0で無効、0.18で登場時1.18倍。光は追加の点灯・流れる光が対象で、0で無効、1が標準です。素材に描かれた金属の輝きは残ります。開始時刻は変更しません。"));
	ImGui::TextWrapped(UiUtf8(u8"音量は0で無音、1で素材の最大音量です。秒読みの初期値は0.80、開戦は0.90。変更は次に鳴る音から反映し、位置やカメラ距離では音量を変えません。"));
	if (ImGui::Button(UiUtf8(u8"カウントダウン・開戦の設定を保存")))
		m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"カウントダウン・開戦の設定を保存しました") : UiUtf8(u8"設定を保存できませんでした");
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"カウントダウン・開戦を初期値に戻す"))) settings=BattleCountdownAppearance{};
}

/** @brief （概要）勝利・敗北の演出設定を調整し、従来の保存操作へ接続する。 */
void BattleScene::DebugBattleEnding()
{
	if (!ImGui::CollapsingHeader(UiUtf8(u8"勝利・敗北演出"))) return;
	const char* names[]={UiUtf8(u8"勝利演出"),UiUtf8(u8"敗北演出")};
	for (int side=0;side<2;++side)
	{
		ImGui::PushID(side);
		if (ImGui::TreeNode(names[side]))
		{
			auto& settings=m_spacingSettings.battleEnding[side];
			ImGui::SliderFloat(UiUtf8(u8"ぼかしの強さ"),&settings.blurStrength,0,2,UiUtf8(u8"%.2f倍"));
			ImGui::SliderFloat(UiUtf8(u8"浮き出る時の拡大率"),&settings.popScale,1,2.5f,UiUtf8(u8"%.3f倍"));
			ImGui::DragFloat(UiUtf8(u8"登場時間"),&settings.enterSeconds,.01f,.15f,5,UiUtf8(u8"%.2f秒"));
			ImGui::DragFloat(UiUtf8(u8"表示を保持する時間"),&settings.holdSeconds,.01f,0,10,UiUtf8(u8"%.2f秒"));
			ImGui::DragFloat(UiUtf8(u8"退場時間（暗転を含む）"),&settings.exitSeconds,.01f,.15f,3,UiUtf8(u8"%.2f秒"));
			ImGui::SliderFloat(UiUtf8(u8"効果音の音量"),&settings.volume,0,1,"%.2f");
			settings=settings.Validated(side==0);
			ImGui::Text(UiUtf8(u8"演出の合計：%.2f秒"),settings.enterSeconds+settings.holdSeconds+settings.exitSeconds);
			ImGui::TextWrapped(UiUtf8(u8"ぼかし0で無効、1が従来の強さです。拡大率1で拡大なし、値を上げるほど小さい姿から浮き出ます。保持時間は登場完了後の時間です。"));
			ImGui::TextWrapped(UiUtf8(u8"音量はこの勝敗の3段階の音に共通です。0で無音、初期値0.85。登場時間を変えても装飾・文字に同期し、暗転で余韻が小さくなります。"));
			if (ImGui::Button(UiUtf8(u8"この演出を初期値に戻す"))) settings=BattleEndingSettings::Defaults(side==0);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	ImGui::TextWrapped(UiUtf8(u8"変更は次の更新から反映します。死亡モーションが長い場合は暗転のまま終了を待ちます。両カーソルの非表示とリザルト提示後の復帰は維持します。"));
	if (ImGui::Button(UiUtf8(u8"勝利・敗北演出の設定を保存")))
		m_spacingSettingsStatus=SaveSpacingSettings() ? UiUtf8(u8"勝利・敗北演出を保存しました") : UiUtf8(u8"設定を保存できませんでした");
}

void BattleScene::DebugSpacingMatch()
{
	/** @details （詳細）タイトルと同じ操作方式を即時変更・保存する。攻撃や移動の戦闘ルールは変更しない。 */
	ImGui::TextUnformatted(UiUtf8(u8"1対1の操作方式"));
	int controlMode=static_cast<int>(ControlMode::Get());
	const char* controlModes[]={UiUtf8(u8"簡単操作"),UiUtf8(u8"通常操作")};
	if (ImGui::Combo(UiUtf8(u8"操作方式"),&controlMode,controlModes,IM_ARRAYSIZE(controlModes)))
	{
		ControlMode::Set(static_cast<ControlMode::Mode>(controlMode));
		m_attackMoveArmed=false;
	}
	if (ControlMode::saveFailed) ImGui::TextUnformatted(UiUtf8(u8"操作方式を保存できませんでした。"));
	ImGui::TextWrapped(UiUtf8(u8"変更は即時反映・自動保存され、タイトルの設定と共通です。"));
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"1対1のカメラ"));
	ImGui::SliderFloat(UiUtf8(u8"最小ズーム倍率"), &m_spacingSettings.minimumCameraZoom, 0.1f, 1.0f, "%.2f");
	ImGui::TextWrapped(UiUtf8(u8"初期値0.50。大きいほど近づける距離を制限します。変更は即時反映し、下の「対戦設定を保存」で次回起動にも使えます。注視点とフィールドのカメラには影響しません。"));
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"デバッグ：敵の行動"));
	if (ImGui::Button(UiUtf8(m_debugEnemyStopped ? u8"敵の行動を再開" : u8"敵の行動を停止")))
		m_debugEnemyStopped = !m_debugEnemyStopped;
	ImGui::TextWrapped(UiUtf8(m_debugEnemyStopped
		? u8"敵は停止中。移動・通常攻撃・Q・生存中のモーションを一時停止します。発射済みの矢・被ダメージ・死亡演出は継続します。"
		: u8"敵は行動中。この停止状態は保存されません。"));
	ImGui::Separator();
	if (ImGui::CollapsingHeader(UiUtf8(u8"デバッグ：歩行グリッド")))
	{
		ImGui::Checkbox(UiUtf8(u8"歩行可能グリッドを表示（緑）"), &m_drawWalkableGrid);
		ImGui::Checkbox(UiUtf8(u8"歩行不可グリッドを表示（赤）"), &m_drawNavigationGrid);
		ImGui::Checkbox(UiUtf8(u8"プレイヤー周辺だけ表示"), &m_drawNearbyGridOnly);
		ImGui::TextWrapped(UiUtf8(u8"周辺表示は半径400ワールド単位。OFFで全グリッドを表示します。色は登録済みの歩行可否を示し、移動時の追加判定結果とは異なる場合があります。確認用の切替状態は保存しません。"));
	}
	ImGui::Separator();
	if(ImGui::CollapsingHeader(UiUtf8(u8"デバッグ：壁クリックの処理時間"))){
		ImGui::Checkbox(UiUtf8(u8"壁クリックの事前計算を利用（OFFで従来処理）"),&m_useWallClickCache);
		const auto& c=m_wallClickCache;
		ImGui::Text(UiUtf8(u8"固定データの取得元：%s"),c.source.c_str());
		ImGui::Text(UiUtf8(u8"取得全体 %.3f ms / 条件識別 %.3f ms / ファイル入出力 %.3f ms"),c.acquireMs,c.identityMs,c.ioMs);
		/** @details （詳細）提出用プロファイルで保存先が変わるため、実際のユーザー保存先も表示する。 */
		const auto cachePath=(RuntimePaths::userData/"navigation").u8string();
		ImGui::TextWrapped(UiUtf8(u8"ユーザー保存先：%s"),reinterpret_cast<const char*>(cachePath.c_str()));
		ImGui::TextUnformatted(UiUtf8(u8"同梱先：assets/SaveDate/navigation/battle_navigation.json / .bin"));
		ImGui::TextWrapped(UiUtf8(u8"時間は今回の取得分。生成済みデータはメモリ→ユーザー保存→同梱ファイルの順で検証して利用します。再戦時も条件が同じ場合だけ共有し、床・壁・身体サイズなどの変更時は再取得します。"));
		ImGui::Text(UiUtf8(u8"事前計算 %.3f ms / 領域 %zu / セル %zu"),c.buildMs,c.data->regions.size(),c.data->centers.size());
		ImGui::Text(UiUtf8(u8"移動先補正：直近 %.3f ms / 最大 %.3f ms"),c.lastResolveMs,c.peakResolveMs);
		ImGui::Text(UiUtf8(u8"経路探索・短縮：直近 %.3f ms / 最大 %.3f ms"),c.lastRouteMs,c.peakRouteMs);
		ImGui::Text(UiUtf8(u8"候補 %zu / 精密確認 %zu / 位置検査 %zu / 再利用 %zu"),c.available,c.refined,c.pointChecks,c.pointHits);
		if(ImGui::Button(UiUtf8(u8"壁クリック計測の最大値をリセット")))m_wallClickCache.peakResolveMs=m_wallClickCache.peakRouteMs=0;
		ImGui::TextWrapped(UiUtf8(u8"実処理時間のみ。移動先補正は追跡・初期配置などからの呼び出しも含みます。OFFは比較用で保存しません。入力の時間分割や待ち行列は追加せず、現在の更新内で移動先を反映します。"));
	}
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"アリーナの森・外周・斜面"));
	ImGui::Checkbox(UiUtf8(u8"森の背景を表示"), &m_spacingSettings.arenaBackdrop.showForest);
	ImGui::SliderFloat(UiUtf8(u8"森の明るさ倍率"), &m_spacingSettings.arenaBackdrop.brightness, 0.0f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"森の模様の大きさ倍率"), &m_spacingSettings.arenaBackdrop.forestScale, 0.25f, 4.0f, "%.2f");
	ImGui::Checkbox(UiUtf8(u8"外周の影を表示"), &m_spacingSettings.arenaBackdrop.showShadow);
	ImGui::SliderFloat(UiUtf8(u8"外周の影の濃さ"), &m_spacingSettings.arenaBackdrop.shadowOpacity, 0.0f, 1.0f, "%.2f");
	ImGui::Checkbox(UiUtf8(u8"外周・遠方の霧を表示"), &m_spacingSettings.arenaBackdrop.showMist);
	ImGui::SliderFloat(UiUtf8(u8"霧の濃さ倍率"), &m_spacingSettings.arenaBackdrop.mistDensity, 0.0f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"斜面の高低差"), &m_spacingSettings.arenaSlopeHeight, 1.0f, 150.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"斜面の広さ"), &m_spacingSettings.arenaSlopeWidth, 40.0f, 400.0f, "%.1f");
	ImGui::TextWrapped(UiUtf8(u8"即時反映。森の大きさは木々の模様の倍率です。斜面を変えると森の高さと岩・木の接地も追従します。戦闘範囲は変わりません。"));
	if (ImGui::Button(UiUtf8(u8"アリーナ背景設定を保存")))
		m_spacingSettingsStatus = SaveSpacingSettings() ? UiUtf8(u8"対戦設定に背景・斜面を保存しました") : UiUtf8(u8"設定を保存できませんでした");
	if (ImGui::Button(UiUtf8(u8"アリーナ背景・斜面を初期値に戻す")))
	{
		/** @details （詳細）背景だけを現在の既定値へ戻し、攻撃やAIなど他の対戦設定は維持する。 */
		const SpacingMatchSettings defaults;
		m_spacingSettings.arenaBackdrop = defaults.arenaBackdrop;
		m_spacingSettings.arenaSlopeHeight = defaults.arenaSlopeHeight;
		m_spacingSettings.arenaSlopeWidth = defaults.arenaSlopeWidth;
		m_spacingSettingsStatus = UiUtf8(u8"アリーナ背景を初期値へ戻しました。次回起動にも使う場合は保存してください。");
	}
	ImGui::TextWrapped(UiUtf8(u8"初期値：表示は全てON／明るさ1.10／模様0.55／影0.38／霧0.85／高低差40／広さ210。下の「対戦設定を保存」でも保存できます。"));
	ImGui::Separator();
	if (ImGui::CollapsingHeader(UiUtf8(u8"キャラクターの影・光")))
	{
		ImGui::TextWrapped(UiUtf8(u8"自分と敵に共通。変更はすぐに反映され、下の「対戦設定を保存」で次回起動時にも使えます。"));
		ImGui::Checkbox(UiUtf8(u8"デプスシャドウを表示"), &m_spacingSettings.showDepthShadow);
		ImGui::SliderFloat(UiUtf8(u8"デプスシャドウの濃さ"), &m_spacingSettings.depthShadowOpacity, 0.0f, 1.0f, "%.2f");
		ImGui::SliderFloat(UiUtf8(u8"デプスシャドウの大きさ"), &m_spacingSettings.depthShadowScale, 0.5f, 2.0f, UiUtf8(u8"%.2f倍"));
		ImGui::TextWrapped(UiUtf8(u8"大きさは足元を基準に影の形だけを拡大・縮小します。"));
		ImGui::Checkbox(UiUtf8(u8"足元の簡易影を表示"), &m_spacingSettings.showFootShadow);
		ImGui::SliderFloat(UiUtf8(u8"足元の簡易影の濃さ"), &m_spacingSettings.footShadowOpacity, 0.0f, 1.0f, "%.2f");
		ImGui::SliderFloat(UiUtf8(u8"足元の簡易影の半径"), &m_spacingSettings.footShadowRadius, 1.0f, 60.0f, "%.1f");
		ImGui::SliderFloat(UiUtf8(u8"光が進む水平方向"), &m_spacingSettings.shadowLightAzimuth, -180.0f, 180.0f, UiUtf8(u8"%.1f度"));
		ImGui::SliderFloat(UiUtf8(u8"地面から見た光の高さ"), &m_spacingSettings.shadowLightElevation, 20.0f, 90.0f, UiUtf8(u8"%.1f度"));
		ImGui::TextWrapped(UiUtf8(u8"光の向きはフィールドやキャラクターの明るさにも反映します。90度は真上からの光です。"));
	}
	ImGui::Separator();
    if(ImGui::CollapsingHeader(UiUtf8(u8"キャラクターの三点照明"))){
        auto& character=m_spacingSettings.characterLighting;
        ImGui::Checkbox(UiUtf8(u8"三点照明を有効にする（OFFで従来表示）"),&character.enabled);
        ImGui::ColorEdit3(UiUtf8(u8"キーライトの色"),character.keyColor.data());
        ImGui::SliderFloat(UiUtf8(u8"キーライトの強さ"),&character.keyIntensity,0,3,"%.2f");
        ImGui::ColorEdit3(UiUtf8(u8"フィルライトの色"),character.fillColor.data());
        ImGui::SliderFloat(UiUtf8(u8"フィルライトの強さ"),&character.fillIntensity,0,2,"%.2f");
        ImGui::ColorEdit3(UiUtf8(u8"バックライトの色"),character.backColor.data());
        ImGui::SliderFloat(UiUtf8(u8"バックライトの強さ"),&character.backIntensity,0,2,"%.2f");
        ImGui::ColorEdit3(UiUtf8(u8"環境光の色"),character.ambientColor.data());
        ImGui::SliderFloat(UiUtf8(u8"環境光の強さ"),&character.ambientIntensity,0,1,"%.2f");
        ImGui::SliderFloat(UiUtf8(u8"フィルライトの方位角（カメラ基準）"),&character.fillAzimuth,-180,180,UiUtf8(u8"%.1f度"));
        ImGui::SliderFloat(UiUtf8(u8"フィルライトの仰角"),&character.fillElevation,-80,89,UiUtf8(u8"%.1f度"));
        ImGui::SliderFloat(UiUtf8(u8"バックライトの方位角（カメラ基準）"),&character.backAzimuth,-180,180,UiUtf8(u8"%.1f度"));
        ImGui::SliderFloat(UiUtf8(u8"バックライトの仰角"),&character.backElevation,-80,89,UiUtf8(u8"%.1f度"));
        ImGui::TextWrapped(UiUtf8(u8"キーの方向は影設定の方位角・高さと共用します。フィルとバックはカメラ側を0度、右を90度として人物だけを照らします。追加の影は生成しません。"));
        if(ImGui::Button(UiUtf8(u8"三点照明を初期値に戻す")))character=CharacterLighting::Settings{};
        ImGui::SameLine();if(ImGui::Button(UiUtf8(u8"三点照明の設定を保存")))SaveSpacingSettings();
        character.Sanitize();
    }
    ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"対戦UI"));
	GlobalAudio::DrawDebugControls();
	ImGui::TextUnformatted(UiUtf8(u8"一対一専用の音量"));
	if(ImGui::SliderFloat(UiUtf8(u8"一対一のSE全体音量"),&m_spacingSettings.seVolume,0,1,"%.2f"))
		m_sound.SetMasterVolume(m_spacingSettings.seVolume);
	ImGui::TextWrapped(UiUtf8(u8"命中・資源取得・秒読み・開戦・勝敗のSEに共通で掛かります。各音の個別音量との掛け算です。タイトル・敵選択のSEやBGMは変わりません。"));
	if(ImGui::Button(UiUtf8(u8"一対一SE音量を保存"))) SaveSpacingSettings();
	ImGui::SameLine();
	if(ImGui::Button(UiUtf8(u8"一対一SE音量を初期値に戻す"))) {m_spacingSettings.seVolume=1; m_sound.SetMasterVolume(1);}
	BgmManager::DrawControls(true);
	ImGui::TextUnformatted(UiUtf8(u8"頭上HPバー：外枠に対する内側ゲージの位置"));
	ImGui::DragFloat(UiUtf8(u8"自分のゲージ横位置"), &m_spacingSettings.playerGaugeOffset.x, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::DragFloat(UiUtf8(u8"自分のゲージ縦位置"), &m_spacingSettings.playerGaugeOffset.y, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"自分のゲージ横幅倍率"), &m_spacingSettings.playerGaugeScale.x, 0.05f, 1.5f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"自分のゲージ縦幅倍率"), &m_spacingSettings.playerGaugeScale.y, 0.05f, 1.5f, "%.2f");
	ImGui::DragFloat(UiUtf8(u8"敵のゲージ横位置"), &m_spacingSettings.enemyGaugeOffset.x, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::DragFloat(UiUtf8(u8"敵のゲージ縦位置"), &m_spacingSettings.enemyGaugeOffset.y, 0.05f, -50.0f, 50.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"敵のゲージ横幅倍率"), &m_spacingSettings.enemyGaugeScale.x, 0.05f, 1.5f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"敵のゲージ縦幅倍率"), &m_spacingSettings.enemyGaugeScale.y, 0.05f, 1.5f, "%.2f");
	ImGui::TextWrapped(UiUtf8(u8"幅の倍率は外枠基準です。横幅0.90・縦幅0.38が従来のサイズです。"));
	ImGui::TextWrapped(UiUtf8(u8"即時反映。横＋は右、縦＋は上。ゲージ・減少部分・黒線に共通。「対戦設定を保存」で次回起動にも使えます。"));
	DebugSpacingSuccess();
	DebugSpacingBonus();
	DebugControlGuide();
	DebugBattleCountdown();
	DebugBattleEnding();
	ImGui::Separator();
	if (ImGui::CollapsingHeader(UiUtf8(u8"歓迎・結果画面の文字と色")))
	{
		const char* names[] = {
			UiUtf8(u8"歓迎: 見出し"), UiUtf8(u8"歓迎: 説明"),
			UiUtf8(u8"歓迎: 勝利条件"), UiUtf8(u8"歓迎: 操作説明"),
			UiUtf8(u8"歓迎: 開始ボタン"), UiUtf8(u8"結果: 見出し"),
			UiUtf8(u8"結果: 勝利"), UiUtf8(u8"結果: 敗北"),
			UiUtf8(u8"結果: スコア"), UiUtf8(u8"結果: スコア説明"),
			UiUtf8(u8"結果: HP"), UiUtf8(u8"結果: 資源"),
			UiUtf8(u8"結果: 再戦ボタン")
		};
		for (int i = 0; i < OverlayLineCount; ++i)
		{
			auto& line = m_spacingSettings.overlay[i];
			ImGui::PushID(i);
			char textBuffer[512]{};
			std::snprintf(textBuffer, sizeof(textBuffer), "%s", line.text.c_str());
			if (ImGui::InputText(names[i], textBuffer, sizeof(textBuffer))) line.text = textBuffer;
			ImGui::ColorEdit4(UiUtf8(u8"文字色"), line.color.data(),
				ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf);
			ImGui::Separator();
			ImGui::PopID();
		}
		ImGui::TextWrapped(UiUtf8(u8"数値表示には {you} {ai} {playerHP} {enemyHP} {maxHP} を使えます。変更は即時反映され、下の「対戦設定を保存」で保存します。"));
		if (ImGui::Button(UiUtf8(u8"歓迎・結果の文字と色を初期化")))
			m_spacingSettings.overlay = SpacingMatchSettings{}.overlay;
	}
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"1対1 / 初期HP %d"), m_spacingSettings.hp);
	ImGui::Text(UiUtf8(u8"自分のHP: %d / %d"), m_player ? m_player->GetHP() : 0, m_spacingSettings.hp);
	for (const auto& candidate : m_enemies)
	{
		const auto* boss = dynamic_cast<const BossEnemy*>(candidate.get());
		if (boss) ImGui::Text(UiUtf8(u8"AIのHP: %d / %d"), boss->GetHP(), m_spacingSettings.hp);
	}
	ImGui::Text(UiUtf8(u8"Q再使用 %.1f秒 / %s / 硬直 %.2f秒"),
		m_playerPoke.cooldownTimer,
		m_playerPoke.aiming ? UiUtf8(u8"移動しながら狙い中") :
		m_playerPoke.windingUp ? UiUtf8(u8"発射モーション中") : UiUtf8(u8"待機中"),
		m_playerPoke.recoveryTimer);
	ImGui::Text(UiUtf8(u8"敵陣の滞在: %.1f秒 / 猶予 %.1f秒"), m_playerTerritoryTimer, m_spacingSettings.territoryGraceSeconds);
	ImGui::Text(UiUtf8(u8"資源: 自分 %d / AI %d (5個で勝利)"), m_playerResources, m_enemyResources);
	ImGui::Text(UiUtf8(u8"資源: %s / 次の出現 %.1f秒 / 右クリック・アタックムーブで攻撃"),
		m_resource.IsDead() ? UiUtf8(u8"待機中") : UiUtf8(u8"出現中"), m_resourceTimer);
	if (!m_aiReason.empty())
		ImGui::TextWrapped(UiUtf8(u8"AIの狙い: %s / 次の判断 %.2f秒"),
			m_aiReason.c_str(), m_aiIntentRemaining);
	if (m_matchResultReady)
	{
		const bool won = m_matchWinner == 1;
		ImGui::TextColored(won ? ImVec4(0.3f, 1.0f, 0.45f, 1.0f) : ImVec4(1.0f, 0.3f, 0.25f, 1.0f),
			won ? UiUtf8(u8"勝利") : UiUtf8(u8"敗北"));
	}
	else if (m_spacingMatchEnded)
		ImGui::TextUnformatted(UiUtf8(u8"死亡モーション再生中。終了後に試合結果を表示します。"));
	ImGui::TextUnformatted(ControlMode::Get()==ControlMode::Mode::Easy ?
		UiUtf8(u8"右クリック: 移動・直接攻撃   左クリック: アタックムーブ   R: 再戦") :
		UiUtf8(u8"右クリック: 移動・直接攻撃   A → 左クリック: アタックムーブ   R: 再戦"));
	if (m_attackMoveArmed)
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.25f, 1.0f), UiUtf8(u8"アタックムーブ: 攻撃地点を左クリック"));
	ImGui::BeginDisabled(m_spacingMatchEnded && !m_matchResultReady);
	if (ImGui::Button(UiUtf8(u8"再戦 (R)"))) RequestRematch();
	ImGui::EndDisabled();
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"移動・AI"));
	/** @details （詳細）普段の調整は六項目へ集約する。個性の選択は保存済みの値を復元し、適用ボタンだけがプリセットで上書きする。 */
	const char* behaviorNames[]={UiUtf8(u8"追撃型"),UiUtf8(u8"資源型"),UiUtf8(u8"迎撃型")};
	/** @details （詳細）直接対戦のタイプ切替は対戦相手の記録だけを変え、保存用のタイプを上書きしない。 */
	const bool selectedOpponent=GameSession::Campaign().directBattle && GameSession::Opponent().type>=0 && GameSession::Opponent().type<3;
	int& behaviorType=selectedOpponent ? GameSession::Opponent().type : m_spacingSettings.aiBehaviorType;
	bool behaviorChanged=ImGui::Combo(UiUtf8(u8"敵の個性"),&behaviorType,behaviorNames,3);
	auto& behavior=m_spacingSettings.aiBehaviors[behaviorType];
	static int behaviorPresetSelection=0;
	ImGui::Combo(UiUtf8(u8"個性プリセット"),&behaviorPresetSelection,behaviorNames,3);
	if(ImGui::Button(UiUtf8(u8"個性プリセットを適用"))) { behavior=AiUtility::BehaviorPreset(behaviorPresetSelection); behaviorChanged=true; }
	const char* behaviorLabels[]={UiUtf8(u8"攻め込み"),UiUtf8(u8"追撃"),UiUtf8(u8"資源優先"),UiUtf8(u8"迎撃"),UiUtf8(u8"安全優先"),UiUtf8(u8"Q使用積極性")};
	const char* behaviorHelp[]={UiUtf8(u8"自分から距離を詰めて攻撃機会を作ります。射程内の通常攻撃の価値は下げません。"),
		UiUtf8(u8"下がる相手に対して接近を続ける価値を変えます。相手の移動は遅延観測から判断します。"),
		UiUtf8(u8"通常攻撃・Q・両取りと、資源を待つ位置取りを共通して重視します。"),
		UiUtf8(u8"遠い相手を追わず、射程境界で接近を待つ位置取りを重視します。"),
		UiUtf8(u8"攻撃待ちの撤退とQ中の反撃リスクを重視します。陣地からの緊急帰還は倍率と独立です。"),
		UiUtf8(u8"高いほどQの消費を惜しみません。射程・待ち時間・攻撃確定中の制限は守ります。")};
	for(int field=0;field<6;++field) {
		behaviorChanged|=ImGui::SliderFloat(behaviorLabels[field],&(behavior.*kBehaviorMembers[field]),0.5f,2.0f,UiUtf8(u8"%.2f倍"));
		if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",behaviorHelp[field]);
	}
	int matchedBehavior=-1;
	for(int preset=0;preset<3;++preset) {
		const auto values=AiUtility::BehaviorPreset(preset); bool matches=true;
		for(int field=0;field<6;++field) if(std::abs(behavior.*kBehaviorMembers[field]-values.*kBehaviorMembers[field])>0.00001f) matches=false;
		if(matches) matchedBehavior=preset;
	}
	ImGui::Text(UiUtf8(u8"現在の設定：%s"),matchedBehavior<0 ? UiUtf8(u8"カスタム") : behaviorNames[matchedBehavior]);
	if(ImGui::Button(UiUtf8(u8"この個性を初期値に戻す"))) { behavior=AiUtility::BehaviorPreset(behaviorType); behaviorChanged=true; }
	if(behaviorChanged) { m_aiIntentRemaining=0; m_aiUtilityHasResult=false; }
	ImGui::TextWrapped(UiUtf8(u8"1.00倍が基準です。個性ごとに保存されます。下の「対戦設定を保存」で次回起動へ引き継ぎます。"));
	if(!selectedOpponent && !m_spacingSettings.aiBehaviorEnabled) ImGui::TextUnformatted(UiUtf8(u8"現在は旧AIで比較中です。六項目を使うには下の比較設定を切り替えてください。"));
	if(ImGui::TreeNode(UiUtf8(u8"比較・検証用：旧AI")))
	{
		ImGui::BeginDisabled(selectedOpponent);
		bool legacy=!m_spacingSettings.aiBehaviorEnabled;
		if(ImGui::Checkbox(UiUtf8(u8"旧AIで動かす"),&legacy)) { m_spacingSettings.aiBehaviorEnabled=!legacy; m_aiIntentRemaining=0; m_aiUtilityHasResult=false; }
		ImGui::EndDisabled();
		if(selectedOpponent) ImGui::TextUnformatted(UiUtf8(u8"開始前に選んだ3タイプのAIで対戦中です。"));
		ImGui::TextWrapped(UiUtf8(u8"以下の旧倍率は六項目の個性には影響しません。旧AIで動かす時だけ使用します。"));
	/** @details （詳細）旧AIの4タイプと各倍率を復元する。変更は攻撃動作を保護したうえで次の判断へ反映する。 */
	static const char* aiStyleNames[] = {
		UiUtf8(u8"標準（現在のAI）"), UiUtf8(u8"キル優先"), UiUtf8(u8"資源優先・戦闘回避"),
		UiUtf8(u8"改良型（駆け引き重視）")
	};
	if (ImGui::Combo(UiUtf8(u8"敵AIのタイプ"), &m_spacingSettings.aiStyle, aiStyleNames, IM_ARRAYSIZE(aiStyleNames)))
		{ m_aiUtilityHasResult = false; m_aiIntentRemaining = 0.0f; }
	if (m_spacingSettings.aiStyle == 0)
		ImGui::TextWrapped(UiUtf8(u8"攻撃・資源・防衛・撤退・Qの点数をバランスよく比較します。"));
	else if (m_spacingSettings.aiStyle == 1)
		ImGui::TextWrapped(UiUtf8(u8"攻撃とQの点数を高めます。相手が大きく下がれば資源も狙います。"));
	else if (m_spacingSettings.aiStyle == 2)
		ImGui::TextWrapped(UiUtf8(u8"資源と安全な位置取りの点数を高めます。自陣に入った相手には攻撃も選びます。"));
	else
		ImGui::TextWrapped(UiUtf8(u8"攻撃の戻り時間、資源の取り合い、HP差を見て、攻撃・資源取得・資源付近での待ち伏せを選びます。反応遅延と判断維持は共通設定です。"));
	if (ImGui::TreeNode(UiUtf8(u8"Utility AIの行動倍率")))
	{
		ImGui::TextWrapped(UiUtf8(u8"選択中のAIタイプだけを調整します。1.00倍が基準で、大きいほどその行動を選びやすくなります。次の判断から反映されます。"));
		AiUtility::Weights& weights = m_spacingSettings.aiUtilityWeights[std::clamp(m_spacingSettings.aiStyle, 0, 3)];
		bool changed = false;
		changed |= ImGui::SliderFloat(UiUtf8(u8"通常攻撃の重み"), &weights.attack, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"資源取得の重み"), &weights.resource, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"防衛の重み"), &weights.defend, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"撤退の重み"), &weights.retreat, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"Q牽制の重み"), &weights.poke, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		changed |= ImGui::SliderFloat(UiUtf8(u8"資源付近で妨害する重み"), &weights.contestResource, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
		if (ImGui::Button(UiUtf8(u8"選択中AIの重みを初期化")))
		{
			weights = SpacingMatchSettings{}.aiUtilityWeights[std::clamp(m_spacingSettings.aiStyle, 0, 3)];
			m_spacingSettings.aiResourcePresets[std::clamp(m_spacingSettings.aiStyle, 0, 3)] = 0;
			changed = true;
		}
		if (changed) { m_aiUtilityHasResult = false; m_aiIntentRemaining = 0.0f; }
		ImGui::TextWrapped(UiUtf8(u8"再起動後も使うには、画面下の「対戦設定を保存」を押してください。"));
		ImGui::TreePop();
	}
	if (ImGui::TreeNode(UiUtf8(u8"資源取得の判断係数")))
	{
		/** @details （詳細）現在選択しているAIの係数だけを編集し、次の通常判断から反映する。 */
		const int style = std::clamp(m_spacingSettings.aiStyle, 0, 3);
		auto& resource = m_spacingSettings.aiUtilityWeights[style].resourceDecision;
		int& appliedPreset = m_spacingSettings.aiResourcePresets[style];
		int& selection = m_resourcePresetSelections[style];
		if (selection < 0 || selection >= static_cast<int>(std::size(kResourceDecisionPresets)))
			selection = MatchesResourcePreset(resource, appliedPreset) ? appliedPreset : 0;
		ImGui::TextWrapped(UiUtf8(u8"選択中のAI専用です。取得倍率と両取り倍率は1.00が基準。既存の行動倍率も掛けます。変更は次の判断から反映します。"));
		bool changed = false;
		/** @details （詳細）選択だけでは数値を変更せず、適用ボタンで七項目をまとめて反映する。 */
		if (ImGui::BeginCombo(UiUtf8(u8"資源判断プリセット"), kResourceDecisionPresets[selection].name))
		{
			for (int preset = 0; preset < static_cast<int>(std::size(kResourceDecisionPresets)); ++preset)
			{
				if (ImGui::Selectable(kResourceDecisionPresets[preset].name, selection == preset)) selection = preset;
				if (selection == preset) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (ImGui::Button(UiUtf8(u8"選択したプリセットを適用")))
		{
			resource = kResourceDecisionPresets[selection].values;
			appliedPreset = selection;
			changed = true;
		}
		ImGui::TextWrapped(UiUtf8(u8"調整開始用の数値セットです。適用するのは選択中AIの七係数だけです。"));
		for (const auto& field : kResourceDecisionFields)
			if (ImGui::SliderFloat(field.label, &(resource.*field.member), 0.0f, field.maximum, "%.2f"))
			{
				/** @details （詳細）一項目でも手動調整したら、プリセット名ではなくカスタムとして保存する。 */
				appliedPreset = -1;
				changed = true;
			}
		if (!MatchesResourcePreset(resource, appliedPreset)) appliedPreset = -1;
		ImGui::Text(UiUtf8(u8"現在の設定: %s"), appliedPreset >= 0 ? kResourceDecisionPresets[appliedPreset].name : UiUtf8(u8"カスタム"));
		ImGui::TextWrapped(UiUtf8(u8"反撃リスクとQ温存を大きくするとQを控えます。反撃リスクは相手だけを狙うQにも適用します。両取りはQ取得点に追加評価を加える方式です。"));
		if (ImGui::Button(UiUtf8(u8"選択中AIの資源判断係数を初期化")))
		{
			resource = AiUtility::ResourceDecision{};
			appliedPreset = 0;
			selection = 0;
			changed = true;
		}
		if (changed) { m_aiUtilityHasResult = false; m_aiIntentRemaining = 0.0f; }
		ImGui::TextWrapped(UiUtf8(u8"再起動後も使うには、下の「対戦設定を保存」を押してください。"));
		ImGui::TreePop();
	}
		ImGui::TreePop();
	}
	if (ImGui::TreeNode(UiUtf8(u8"Utility AIの評価点")))
	{
		ImGui::TextWrapped(UiUtf8(u8"緊急のQ回避・陣地帰還は点数より優先します。以下は前回の通常行動判断時の点数です。"));
		if (m_aiUtilityHasResult)
		{
			const char* qNames[] = { UiUtf8(u8"Q・相手"), UiUtf8(u8"Q・資源"), UiUtf8(u8"Q・両取り") };
			for (int aim = 0; aim < 3; ++aim)
				if (m_aiUtilityResult.pokeScores[aim] >= 0.0f)
					ImGui::Text("%s: %.2f", qNames[aim], m_aiUtilityResult.pokeScores[aim]);
				else ImGui::Text(UiUtf8(u8"%s: 候補外"), qNames[aim]);
			for (const AiUtility::Score& score : m_aiUtilityResult.scores)
			{
				const char* name = UiUtf8(u8"防衛");
				switch (score.state)
				{
				case MatchIntent::Attack: name = UiUtf8(u8"攻撃"); break;
				case MatchIntent::Resource: name = UiUtf8(u8"資源"); break;
				case MatchIntent::Retreat: name = UiUtf8(u8"撤退"); break;
				case MatchIntent::Poke: name = UiUtf8(u8"Q牽制"); break;
				case MatchIntent::ContestResource: name = UiUtf8(u8"資源妨害"); break;
				default: break;
				}
				if (score.available)
					ImGui::Text(UiUtf8(u8"%s: %.2f (戦術 %+0.2f)%s"), name, score.value, score.tacticalAdjustment,
						score.state == m_aiUtilityResult.choice ? UiUtf8(u8"  選択") : "");
				else
					ImGui::Text(UiUtf8(u8"%s: 候補外"), name);
			}
		}
		else ImGui::TextUnformatted(UiUtf8(u8"初回判断前"));
		ImGui::TreePop();
	}
	DrawAiDiagnostics();
	ImGui::SliderFloat(UiUtf8(u8"AIの移動速度"), &m_spacingSettings.enemyMoveSpeed, 50.0f, 500.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"AIの観測遅延"), &m_spacingSettings.aiReaction, 0.0f, 0.6f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"AIの判断維持"), &m_spacingSettings.aiCommitment, 0.1f, 1.5f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"AIが引く距離"), &m_spacingSettings.aiRetreatDistance, 20.0f, 300.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"自分の移動速度"), &m_spacingSettings.playerMoveSpeed, 50.0f, 500.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の弾速"), &m_spacingSettings.autoProjectileSpeed, 100.0f, 1800.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"自分の通常攻撃が狙う高さ"), &m_spacingSettings.playerAutoAimHeight, 0.0f, 120.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"AIの通常攻撃が狙う高さ"), &m_spacingSettings.enemyAutoAimHeight, 0.0f, 120.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"AIのQ回避距離"), &m_spacingSettings.aiDodgeDistance, 20.0f, 250.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"資源の再出現間隔"), &m_spacingSettings.resourceInterval, 0.5f, 30.0f, UiUtf8(u8"%.1f秒"));
    if(ImGui::CollapsingHeader(UiUtf8(u8"回復花：開花・光の演出")))
    {
        auto& light=m_spacingSettings.flowerBloom;
        if(ImGui::TreeNode(UiUtf8(u8"開花間隔")))
        {
        /** @details （詳細）0.1～120は秒単位の調整範囲。攻撃や回復量ではなく、満開までの待ち時間だけを変更する。 */
        ImGui::SliderFloat(UiUtf8(u8"初回の開花待ち時間"),&m_spacingSettings.flowerInitialSeconds,.1f,120.f,UiUtf8(u8"%.1f秒"));
        ImGui::SliderFloat(UiUtf8(u8"取得後の再開花間隔"),&m_spacingSettings.flowerRegrowSeconds,.1f,120.f,UiUtf8(u8"%.1f秒"));
        ImGui::TextWrapped(UiUtf8(u8"両方の花に共通。変更は次の戦闘更新で反映し、経過済み時間を維持します。満開の花はそのままです。"));
            ImGui::TreePop();
        }
        ImGui::Checkbox(UiUtf8(u8"開花の光を表示"),&light.enabled);
        ImGui::SliderFloat(UiUtf8(u8"光全体の大きさ"),&light.scale,.1f,3,UiUtf8(u8"%.2f倍"));
        ImGui::SliderFloat(UiUtf8(u8"光全体の強さ"),&light.strength,0,2,UiUtf8(u8"%.2f倍"));
        if(ImGui::TreeNode(UiUtf8(u8"つぼみ・開花予告")))
        {
            ImGui::SliderFloat(UiUtf8(u8"待機中の光の濃さ"),&light.bud,0,1,"%.2f");
            ImGui::SliderFloat(UiUtf8(u8"下降光の濃さ"),&light.preview,0,1,"%.2f");
            ImGui::SliderFloat(UiUtf8(u8"下降光の開始高さ"),&light.height,5,120,UiUtf8(u8"%.1f（ワールド単位）"));
            ImGui::TreePop();
        }
        if(ImGui::TreeNode(UiUtf8(u8"開花した瞬間")))
        {
            ImGui::SliderFloat(UiUtf8(u8"開花光の濃さ"),&light.bloom,0,1,"%.2f");
            ImGui::SliderFloat(UiUtf8(u8"開花光の表示時間"),&light.burstSeconds,.1f,2,UiUtf8(u8"%.2f秒"));
            ImGui::TreePop();
        }
        if(ImGui::TreeNode(UiUtf8(u8"満開・花粉")))
        {
            ImGui::SliderFloat(UiUtf8(u8"満開中の光の濃さ"),&light.ready,0,1,"%.2f");
            ImGui::SliderFloat(UiUtf8(u8"明滅と花粉の周期"),&light.pulseSeconds,.3f,8,UiUtf8(u8"%.2f秒"));
            ImGui::SliderFloat(UiUtf8(u8"花粉の濃さ"),&light.pollen,0,1,"%.2f");
            ImGui::TreePop();
        }
        if(ImGui::Button(UiUtf8(u8"回復花の設定を保存")))SaveSpacingSettings();
        ImGui::SameLine();
        if(ImGui::Button(UiUtf8(u8"回復花の設定を初期値に戻す")))
        {light={};m_spacingSettings.flowerInitialSeconds=HealingFlowerRules::kInitialGrowSeconds;m_spacingSettings.flowerRegrowSeconds=HealingFlowerRules::kRegrowSeconds;}
    }
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"資源モデルの出現演出"));
	ImGui::SliderFloat(UiUtf8(u8"資源モデルの大きさ"), &m_spacingSettings.resourceModelScale, 0.1f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"資源モデルの上下位置"), &m_spacingSettings.resourceModelOffsetY, -100.0f, 100.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"資源のせり上がる距離"), &m_spacingSettings.resourceRiseDistance, 0.0f, 150.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"取得前に見せる時間"), &m_spacingSettings.resourcePreviewSeconds, 0.0f, 10.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"取得前の大きさ（通常比）"), &m_spacingSettings.resourcePreviewScale, 0.05f, 1.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"取得可能後の拡大時間"), &m_spacingSettings.resourceAppearSeconds, 0.0f, 3.0f, UiUtf8(u8"%.2f秒"));
	ImGui::TextWrapped(UiUtf8(u8"取得前は小さいモデルがせり上がり、取得可能になってから通常サイズへ拡大します。攻撃判定は取得可能になるまで無効です。"));
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"通常攻撃"));
	ImGui::Checkbox(UiUtf8(u8"通常攻撃の調整用モデルを表示"), &m_spacingSettings.showAutoArrowPreview);
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢モデルの大きさ"), &m_spacingSettings.autoArrowModelScale, 0.25f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢の当たり判定半径"), &m_spacingSettings.autoProjectileHitRadius, 0.5f, 50.0f, UiUtf8(u8"%.1f"));
	ImGui::Checkbox(UiUtf8(u8"通常攻撃の矢の当たり判定を表示"), &m_spacingSettings.showAutoProjectileHitbox);
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢の光の大きさ"), &m_spacingSettings.autoArrowGlowScale, 0.0f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"通常攻撃の矢の光の強さ"), &m_spacingSettings.autoArrowGlowIntensity, 0.0f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::TextWrapped(UiUtf8(u8"自分・敵の矢に共通で即時反映します。光の大きさ・強さを0にすると光を消せます。矢モデルや当たり判定の大きさは変わりません。下の「対戦設定を保存」で次回起動後も使えます。"));
	if (ImGui::CollapsingHeader(UiUtf8(u8"矢の生成位置（通常攻撃・Q）")))
	{
		ImGui::TextWrapped(UiUtf8(u8"Xは左右、Yは高さ、Zは前後。各キャラクターが向く方向を基準にした位置です。Qは狙い方向が基準です。変更は次の発射から反映し、下の「対戦設定を保存」で次回起動後も使えます。"));
		/** @brief （概要）四種類の矢を同じ操作で調整し、入力値を安全な範囲に収める。
		 *  @param label （引数）画面に表示する矢の種類。
		 *  @param offset （引数）設定に保存する三軸のずれ。
		 */
		const auto drawSpawnOffset = [](const char* label, Vector3& offset)
		{
			if (ImGui::DragFloat3(label, &offset.x, 0.5f, -200.0f, 200.0f, "%.1f"))
			{
				offset.x = std::clamp(offset.x, -200.0f, 200.0f);
				offset.y = std::clamp(offset.y, -200.0f, 200.0f);
				offset.z = std::clamp(offset.z, -200.0f, 200.0f);
			}
		};
		drawSpawnOffset(UiUtf8(u8"自分の通常攻撃 X/Y/Z"), m_spacingSettings.playerAutoSpawnOffset);
		drawSpawnOffset(UiUtf8(u8"敵の通常攻撃 X/Y/Z"), m_spacingSettings.enemyAutoSpawnOffset);
		drawSpawnOffset(UiUtf8(u8"自分のQ X/Y/Z"), m_spacingSettings.playerQSpawnOffset);
		drawSpawnOffset(UiUtf8(u8"敵のQ X/Y/Z"), m_spacingSettings.enemyQSpawnOffset);
	}
    ImGui::TextWrapped(UiUtf8(u8"動作時間は攻撃開始時、矢の弾速・判定・威力は発射時に固定します。設定変更は次の動作・発射から反映します。双方の通常攻撃は同じ移動区間判定を使います。"));
    ImGui::TextWrapped(UiUtf8(u8"先に命中して勝利条件を満たした側が勝利。完全同時は先に発射した攻撃、発射も同時なら登録順で決定します。与ダメージには自陣のダメージも加算します。"));
	ImGui::Checkbox(UiUtf8(u8"通常攻撃の狙い線を表示"), &m_spacingSettings.showAutoAttackTelegraph);
	ImGui::Checkbox(UiUtf8(u8"資源への攻撃予告線を表示"), &m_spacingSettings.showResourceAttackTelegraph);
	ImGui::Checkbox(UiUtf8(u8"自分の攻撃対象マーカーを表示"), &m_spacingSettings.showAttackTargetMarker);
	ImGui::Checkbox(UiUtf8(u8"敵AIの攻撃対象マーカーを表示"), &m_spacingSettings.showEnemyAttackTargetMarker);
	ImGui::TextWrapped(UiUtf8(u8"金色は自分、赤色は敵AIが通常攻撃で狙う対象です。両者が同じ資源を狙う時は赤い枠を外側に表示します。それぞれの表示・非表示は「対戦設定を保存」で保存できます。"));
	const auto blendSlider = [](const char* label, float& seconds)
	{
		if (ImGui::SliderFloat(label, &seconds, 0.0f, 1.0f, UiUtf8(u8"%.2f秒")))
			seconds = std::clamp(seconds, 0.0f, 1.0f);
	};
	blendSlider(UiUtf8(u8"待機・移動から通常攻撃への補間時間"), m_spacingSettings.attackEntryTransitionSeconds);
	blendSlider(UiUtf8(u8"待機・移動間の補間時間"), m_spacingSettings.locomotionTransitionSeconds);
	if (ImGui::SliderFloat(UiUtf8(u8"通常攻撃から待機・移動への補間時間"), &m_spacingSettings.attackTransitionSeconds, 0.0f, 1.0f, UiUtf8(u8"%.2f秒")))
		m_spacingSettings.attackTransitionSeconds = std::clamp(m_spacingSettings.attackTransitionSeconds, 0.0f, 1.0f);
	ImGui::TextWrapped(UiUtf8(u8"両者共通。0秒で即切り替え。攻撃周期や移動開始は変わりません。「対戦設定を保存」で保存します。"));
	ImGui::SliderInt(UiUtf8(u8"初期HP"), &m_spacingSettings.hp, 100, 2000);
	ImGui::SliderFloat(UiUtf8(u8"射程"), &m_spacingSettings.attackRange, 50.0f, 500.0f, "%.0f");
	ImGui::Separator();
	ImGui::TextUnformatted(UiUtf8(u8"プレイヤー・敵の当たり判定（カプセル）"));
	ImGui::Checkbox(UiUtf8(u8"自分のカプセルを表示"), &m_drawPlayerBS);
	ImGui::Checkbox(UiUtf8(u8"AIのカプセルを表示"), &m_drawEnemyBS);
	ImGui::SliderFloat(UiUtf8(u8"自分の半径倍率"), &m_spacingSettings.playerHitRadiusScale, 0.25f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"自分の軸の長さ"), &m_spacingSettings.playerHitAxisLength, 0.0f, 120.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"自分の上下位置"), &m_spacingSettings.playerHitOffsetY, -60.0f, 60.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"AIの半径倍率"), &m_spacingSettings.enemyHitRadiusScale, 0.25f, 2.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"AIの軸の長さ"), &m_spacingSettings.enemyHitAxisLength, 0.0f, 120.0f, "%.1f");
	ImGui::SliderFloat(UiUtf8(u8"AIの上下位置"), &m_spacingSettings.enemyHitOffsetY, -60.0f, 60.0f, "%.1f");
	ImGui::TextWrapped(UiUtf8(u8"半径倍率1.0は従来の横幅。軸の長さで縦方向を調整。クリック・通常攻撃・Qに共通で反映します。"));
	ImGui::SliderFloat(UiUtf8(u8"自分の攻撃周期（小さいほど速い）"), &m_spacingSettings.attackCycle, 0.2f, 3.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"AIの攻撃周期"), &m_spacingSettings.enemyAttackCycle, 0.2f, 3.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"敵陣での攻撃周期"), &m_spacingSettings.enemyTerritoryAttackCycle, 0.2f, 5.0f, UiUtf8(u8"%.2f秒"));
	const auto drawAttackRatios = [&](const char* title, AttackPhaseRatio& ratio, float cycle)
	{
		ImGui::PushID(title);
		ImGui::TextUnformatted(title);
		float prepare = ratio.prepare * 100.0f;
		float commit = ratio.commit * 100.0f;
		float recovery = ratio.recovery * 100.0f;
		if (ImGui::SliderFloat(UiUtf8(u8"攻撃前の比率"), &prepare, 0.0f, 100.0f, "%.1f%%"))
			SetAttackPhaseRatio(ratio, 0, prepare);
		if (ImGui::SliderFloat(UiUtf8(u8"攻撃確定の比率"), &commit, 0.0f, 100.0f, "%.1f%%"))
			SetAttackPhaseRatio(ratio, 1, commit);
		if (ImGui::SliderFloat(UiUtf8(u8"後スキの比率"), &recovery, 0.0f, 100.0f, "%.1f%%"))
			SetAttackPhaseRatio(ratio, 2, recovery);
		ImGui::Text(UiUtf8(u8"通常時の実時間: 攻撃前 %.2f秒 / 確定 %.2f秒 / 後スキ %.2f秒"),
			cycle * ratio.prepare, cycle * ratio.commit, cycle * ratio.recovery);
		ImGui::Text(UiUtf8(u8"敵陣での実時間: 攻撃前 %.2f秒 / 確定 %.2f秒 / 後スキ %.2f秒"),
			m_spacingSettings.enemyTerritoryAttackCycle * ratio.prepare,
			m_spacingSettings.enemyTerritoryAttackCycle * ratio.commit,
			m_spacingSettings.enemyTerritoryAttackCycle * ratio.recovery);
		ImGui::PopID();
	};
	drawAttackRatios(UiUtf8(u8"自分の攻撃内訳（合計100%）"), m_spacingSettings.playerAttackPhases, m_spacingSettings.attackCycle);
	drawAttackRatios(UiUtf8(u8"AIの攻撃内訳（合計100%）"), m_spacingSettings.enemyAttackPhases, m_spacingSettings.enemyAttackCycle);
	ImGui::TextWrapped(UiUtf8(u8"攻撃開始時の周期から各時間を確定します。攻撃前は射程外で不発、確定後は射程外でも発射。後スキ中は移動できます。"));
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"Qスキル（押し続けて移動・狙い、離して発射動作）"));
	ImGui::Checkbox(UiUtf8(u8"Qの調整用モデルを表示"), &m_spacingSettings.showQArrowPreview);
	blendSlider(UiUtf8(u8"待機・移動からQへの補間時間"), m_spacingSettings.qEntryTransitionSeconds);
	ImGui::TextWrapped(UiUtf8(u8"プレイヤーはQを押している間、移動しながら狙い画像の方向を更新できます。離すと方向が確定し、ためモーション後に矢を発射します。"));
	ImGui::Checkbox(UiUtf8(u8"プレイヤーのQ狙い画像を表示"), &m_spacingSettings.showQTelegraph);
	/** @details （詳細）表示設定は照準中にも即時反映する。速度の変更では現在の位相を保持し、光を飛ばさない。 */
	ImGui::SliderFloat(UiUtf8(u8"Q方向画像の濃さ"),&m_spacingSettings.qAimOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"Q照準の光の速さ"),&m_spacingSettings.qAimFlowSpeed,0.0f,4.0f,UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"Q照準の光の濃さ"),&m_spacingSettings.qAimFlowOpacity,0.0f,1.0f,"%.2f");
	ImGui::TextWrapped(UiUtf8(u8"光の速さ1.00倍で約1.8秒周期、0で停止します。本体と光の濃さは独立です。下の「対戦設定を保存」で次回にも反映します。"));
	if(ImGui::Button(UiUtf8(u8"Q照準の見た目を初期値に戻す")))
	{
		m_spacingSettings.qAimOpacity=0.78f;
		m_spacingSettings.qAimFlowSpeed=1.0f;
		m_spacingSettings.qAimFlowOpacity=0.22f;
	}
	ImGui::Checkbox(UiUtf8(u8"Qの弾を表示"), &m_spacingSettings.showQProjectile);
	ImGui::Checkbox(UiUtf8(u8"Qの当たり判定を白いカプセルで表示"), &m_spacingSettings.showQHitbox);
	ImGui::SliderFloat(UiUtf8(u8"プレイヤーのQ基準ため時間（モーション全体）"), &m_spacingSettings.qWindup, 0.0f, 2.5f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"敵のQ基準ため時間（モーション全体）"), &m_spacingSettings.enemyQWindup, 0.0f, 2.5f, UiUtf8(u8"%.2f秒"));
	if (ImGui::SliderFloat(UiUtf8(u8"Qのためアニメーション再生速度"), &m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f, UiUtf8(u8"%.2f倍")))
		m_spacingSettings.qAnimationSpeed = std::clamp(m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f);
	float qReleasePercent = m_spacingSettings.qReleaseTiming * 100.0f;
	if (ImGui::SliderFloat(UiUtf8(u8"Qの矢の発射タイミング"), &qReleasePercent, 0.0f, 100.0f, "%.0f%%"))
		m_spacingSettings.qReleaseTiming = std::clamp(qReleasePercent / 100.0f, 0.0f, 1.0f);
	ImGui::Text(UiUtf8(u8"プレイヤー：Qを離してから発射まで %.2f秒"), GetQWindupDuration(false));
	ImGui::Text(UiUtf8(u8"敵：発動開始から発射まで %.2f秒"), GetQWindupDuration(true));
	ImGui::TextWrapped(UiUtf8(u8"実時間＝各陣営の基準ため時間 × 発射%% ÷ 再生速度。変更は次のQ発動から反映します。再生速度・発射割合は共通です。「対戦設定を保存」で両者の値を保存します。"));
	ImGui::TextWrapped(UiUtf8(u8"発射タイミングはプレイヤー・AIの両方に適用。プレイヤーはQを離した時にためモーションを開始し、指定位置で矢を発射します。"));
	ImGui::SliderFloat(UiUtf8(u8"Qの基準硬直時間（反動全体）"), &m_spacingSettings.qRecovery, 0.0f, 3.0f, UiUtf8(u8"%.2f秒"));
	if (ImGui::SliderFloat(UiUtf8(u8"Qの反動アニメーション再生速度"), &m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f, UiUtf8(u8"%.2f倍")))
		m_spacingSettings.qRecoilAnimationSpeed = std::clamp(m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f);
	ImGui::Text(UiUtf8(u8"実際の硬直・反動の再生時間 %.2f秒（基準硬直時間 ÷ 反動再生速度）"), GetQRecoveryDuration());
	if (ImGui::SliderFloat(UiUtf8(u8"Q反動から待機・移動への補間時間"), &m_spacingSettings.qTransitionSeconds, 0.0f, 1.0f, UiUtf8(u8"%.2f秒")))
		m_spacingSettings.qTransitionSeconds = std::clamp(m_spacingSettings.qTransitionSeconds, 0.0f, 1.0f);
	ImGui::TextWrapped(UiUtf8(u8"0秒で即切り替え。両者共通・次の切り替えから反映。硬直時間や移動開始は変わりません。対戦設定の保存対象です。"));
	ImGui::TextWrapped(UiUtf8(u8"両者共通。反動の終了と硬直解除を同期します。次の発射から反映し、「対戦設定を保存」で再起動後も復元します。"));
	ImGui::SliderFloat(UiUtf8(u8"Qの再使用待ち"), &m_spacingSettings.qCooldown, 0.0f, 10.0f, UiUtf8(u8"%.2f秒"));
	ImGui::SliderFloat(UiUtf8(u8"Qの射程"), &m_spacingSettings.qRange, 50.0f, 600.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"Qの弾速"), &m_spacingSettings.qProjectileSpeed, 100.0f, 1800.0f, "%.0f");
	ImGui::SliderFloat(UiUtf8(u8"Qの矢モデルの大きさ"), &m_spacingSettings.qArrowModelScale, 0.25f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::TextWrapped(UiUtf8(u8"プレイヤーと敵のQに共通で即時反映します。Qの光も一緒に大きさが変わり、当たり判定の幅は変わりません。対戦設定を保存すると次回起動後も使えます。"));
	ImGui::SliderFloat(UiUtf8(u8"Qの判定半径（狙い画像は直径）"), &m_spacingSettings.qWidth, 1.0f, 100.0f, "%.1f");
	ImGui::TextUnformatted(UiUtf8(u8"白いカプセルの表示調整（当たり判定の形は変わりません）"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の球部分の大きさ"), &m_spacingSettings.qHitboxDisplayRadiusScale, 0.1f, 3.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の軸の長さ"), &m_spacingSettings.qHitboxDisplayLengthScale, 0.1f, 5.0f, UiUtf8(u8"%.2f倍"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の左右向き補正"), &m_spacingSettings.qHitboxDisplayYawDegrees, -180.0f, 180.0f, UiUtf8(u8"%.0f度"));
	ImGui::SliderFloat(UiUtf8(u8"カプセル表示の上下向き補正"), &m_spacingSettings.qHitboxDisplayPitchDegrees, -180.0f, 180.0f, UiUtf8(u8"%.0f度"));
	ImGui::SliderInt(UiUtf8(u8"Qのダメージ"), &m_spacingSettings.qDamage, 1, 500);
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"陣地"));
	ImGui::Checkbox(UiUtf8(u8"敵陣の残り時間リングを表示"), &m_spacingSettings.showTerritoryRing);
	ImGui::Checkbox(UiUtf8(u8"画面端の敵陣警告を表示"), &m_spacingSettings.showTerritoryEdgeWarning);
	ImGui::ColorEdit3(UiUtf8(u8"残り時間リングの色"), m_spacingSettings.territoryWarningColor.data());
	ImGui::ColorEdit3(UiUtf8(u8"画面端警告の色"), m_spacingSettings.territoryEdgeColor.data());
	ImGui::SliderFloat(UiUtf8(u8"残り時間リングの濃さ"), &m_spacingSettings.territoryRingOpacity, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat(UiUtf8(u8"画面端警告の濃さ"), &m_spacingSettings.territoryEdgeOpacity, 0.0f, 1.0f, "%.2f");
	ImGui::Checkbox(UiUtf8(u8"敵陣の滞在ペナルティ"), &m_spacingSettings.territoryPenaltyEnabled);
	ImGui::SliderFloat(UiUtf8(u8"ダメージまでの猶予"), &m_spacingSettings.territoryGraceSeconds, 0.0f, 20.0f, UiUtf8(u8"%.1f秒"));
    ImGui::SliderFloat(UiUtf8(u8"AIの帰還安全余裕"), &m_spacingSettings.aiTerritorySafetySeconds, 0.0f, 3.0f, UiUtf8(u8"%.2f秒"));
    ImGui::SliderFloat(UiUtf8(u8"回避先の敵陣ペナルティ"), &m_spacingSettings.aiDodgeTerritoryPenalty, 0.0f, 1000.0f, "%.0f");
    ImGui::SliderFloat(UiUtf8(u8"回避先の通常攻撃射程ペナルティ"), &m_spacingSettings.aiDodgeAttackPenalty, 0.0f, 1000.0f, "%.0f");
    ImGui::TextWrapped(UiUtf8(u8"初回ダメージは猶予時間ちょうど。帰還安全余裕はダメージ時刻を変えません。陣地の時間・ダメージ設定は次の侵入から反映します。"));
	ImGui::SliderFloat(UiUtf8(u8"ダメージ間隔"), &m_spacingSettings.territoryDamageInterval, 0.1f, 10.0f, UiUtf8(u8"%.1f秒"));
	ImGui::SliderInt(UiUtf8(u8"滞在ダメージ"), &m_spacingSettings.territoryDamage, 1, 500);
	/** @brief （概要）選択したマップと境界は次の再戦から適用する。 */
	const char* mapNames[] = { UiUtf8(u8"従来マップ"), UiUtf8(u8"中立地帯マップ") };
	ImGui::Combo(UiUtf8(u8"マップ"), &m_spacingSettings.arenaMap.map, mapNames, 2);
	if (m_spacingSettings.arenaMap.map == 0)
		ImGui::SliderFloat(UiUtf8(u8"陣地の境界X"), &m_spacingSettings.territoryBoundaryX, m_mapMinX, m_mapMaxX, "%.0f");
	else
	{
		ImGui::SliderFloat(UiUtf8(u8"左の境界（左端からの割合）"), &m_spacingSettings.arenaMap.leftFraction, 0.0f, 0.5f, "%.2f");
		ImGui::SliderFloat(UiUtf8(u8"右の境界（左端からの割合）"), &m_spacingSettings.arenaMap.rightFraction, 0.5f, 1.0f, "%.2f");
	}
	ImGui::TextUnformatted(UiUtf8(u8"マップと境界は再戦時に適用されます。"));
	ImGui::Checkbox(UiUtf8(u8"敵の射程を表示"), &m_showEnemyAttackRange);
	/** @details （詳細）射程を常に変更せず見た目だけを即時反映し、既存の対戦設定保存ボタンへまとめる。 */
	ImGui::TextUnformatted(UiUtf8(u8"射程表示の見た目"));
	/** @details （詳細）自分と敵を分け、各表示の位置・大きさ・非表示を独立して調整する。 */
	if (ImGui::TreeNode(UiUtf8(u8"頭上の資源・通常攻撃・Q")))
	{
		/** @brief （概要）位置を細かいドラッグと数値入力の両方で編集する。
		 * @param label （引数）画面に出す位置項目の名前。
		 * @param position （引数）右・下方向へのピクセル補正。
		 * @details （詳細）ドラッグは0.05単位、数値欄のボタンは0.01単位で変更する。
		 * 小数を直接入力でき、手入力した値も保存時の有効範囲にそろえる。 */
		const auto editPosition=[](const char* label,Vector2& position)
		{
			ImGui::PushID(label);
			ImGui::DragFloat2(label,&position.x,0.05f,-1000,1000,"%.3f px");
			ImGui::InputFloat(UiUtf8(u8"Xを数値入力"),&position.x,0.01f,0.1f,"%.3f");
			ImGui::InputFloat(UiUtf8(u8"Yを数値入力"),&position.y,0.01f,0.1f,"%.3f");
			position.x=std::isfinite(position.x) ? std::clamp(position.x,-1000.0f,1000.0f) : 0.0f;
			position.y=std::isfinite(position.y) ? std::clamp(position.y,-1000.0f,1000.0f) : 0.0f;
			ImGui::PopID();
		};
		ImGui::TextWrapped(UiUtf8(u8"位置は小数3桁表示。ドラッグで微調整、数値欄の±で0.01pxずつ変更できます。直接入力も可能です。"));
		ImGui::TextWrapped(UiUtf8(u8"位置は元の配置から右・下へのピクセル補正です。サイズは倍率。下の対戦設定を保存で引き継ぎます。"));
		const char* names[]={UiUtf8(u8"資源5個"),UiUtf8(u8"通常攻撃"),UiUtf8(u8"Q"),UiUtf8(u8"背景の金枠")};
		for (int side=0;side<2;++side)
		{
			ImGui::PushID(side);
			ImGui::TextUnformatted(side==0 ? UiUtf8(u8"プレイヤー") : UiUtf8(u8"敵"));
			/** @details （詳細）全体補正は背景と内容に共通、各パーツの補正はそのパーツだけへ加算する。 */
			auto& layout=m_spacingSettings.overheadLayout[side];
			editPosition(UiUtf8(u8"頭上UI全体の位置 X・Y"),layout.offset);
			ImGui::Checkbox(UiUtf8(u8"配置基準の十字を表示"),&layout.showOrigin);
			ImGui::Checkbox(UiUtf8(u8"各パーツの範囲を表示"),&layout.showBounds);
			if (ImGui::Button(UiUtf8(u8"全体位置と確認表示を初期化"))) layout=SpacingMatchSettings::OverheadLayout{};
			ImGui::TextWrapped(UiUtf8(u8"全体位置は全パーツを移動します。以下の個別位置は各パーツだけに反映され、背景は追従しません。"));
			for (int part=0;part<4;++part)
			{
				ImGui::PushID(part);
				auto& item=m_spacingSettings.overhead[side][part];
				ImGui::TextUnformatted(names[part]);
				ImGui::Checkbox(UiUtf8(u8"表示"),&item.visible);
				editPosition(UiUtf8(u8"位置補正 X・Y"),item.offset);
				ImGui::SliderFloat(UiUtf8(u8"大きさ"),&item.scale,0.25f,3,"%.2f");
				if (part==3)
				{
					ImGui::SliderFloat(UiUtf8(u8"金枠の横幅倍率"),&item.frameSize.x,0.1f,5,"%.2f");
					ImGui::SliderFloat(UiUtf8(u8"金枠の縦幅倍率"),&item.frameSize.y,0.1f,5,"%.2f");
				}
				if (ImGui::Button(UiUtf8(u8"この表示を初期値に戻す"))) item=SpacingMatchSettings::OverheadPart{};
				ImGui::PopID();
			}
			ImGui::PopID();
		}
		ImGui::TreePop();
	}
	ImGui::SliderFloat(UiUtf8(u8"プレイヤー射程の濃さ"),&m_spacingSettings.playerRangeOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"敵射程の濃さ"),&m_spacingSettings.enemyRangeOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"攻撃指示時の塗りの濃さ"),&m_spacingSettings.rangeFillOpacity,0.0f,1.0f,"%.2f");
	ImGui::SliderFloat(UiUtf8(u8"攻撃指示時の塗りの表示時間"),&m_spacingSettings.rangeFillSeconds,0.05f,3.0f,UiUtf8(u8"%.2f 秒"));
	ImGui::SliderFloat(UiUtf8(u8"敵射程内の輪郭強調"),&m_spacingSettings.enemyRangeHighlight,0.0f,1.0f,"%.2f");
	/** @details （詳細）回転は輪郭だけへ即時反映する。塗りと危険方向の強調は回転させない。 */
	for (std::size_t side=0;side<m_spacingSettings.rangeRotation.size();++side)
	{
		ImGui::PushID(static_cast<int>(side));
		ImGui::TextUnformatted(side==0 ? UiUtf8(u8"プレイヤー射程の回転") : UiUtf8(u8"敵射程の回転"));
		auto& rotation=m_spacingSettings.rangeRotation[side];
		ImGui::Checkbox(UiUtf8(u8"輪郭を回転する"),&rotation.enabled);
		int direction=rotation.clockwise ? 0 : 1;
		const char* directions[]={UiUtf8(u8"時計回り"),UiUtf8(u8"反時計回り")};
		if (ImGui::Combo(UiUtf8(u8"回転方向"),&direction,directions,IM_ARRAYSIZE(directions))) rotation.clockwise=direction==0;
		ImGui::SliderFloat(UiUtf8(u8"1周の時間"),&rotation.seconds,5.0f,120.0f,UiUtf8(u8"%.1f 秒"));
		if (ImGui::Button(UiUtf8(u8"回転を初期値に戻す"))) rotation={true,true,side==0 ? 25.0f : 35.0f};
		ImGui::PopID();
	}
	ImGui::TextWrapped(UiUtf8(u8"1周の時間が短いほど速く回ります。OFFでは現在の角度で止まります。敵の強調は常にプレイヤー方向です。下の対戦設定を保存で引き継ぎます。"));
	ImGui::TextWrapped(UiUtf8(u8"見た目は即時反映します。表示時間は次の攻撃指示から適用し、下の対戦設定を保存で次回にも引き継ぎます。"));
	if (ImGui::Button(UiUtf8(u8"対戦設定を保存")))
	{
		m_spacingSettingsStatus = SaveSpacingSettings() ? UiUtf8(u8"設定を保存しました") : UiUtf8(u8"設定を保存できませんでした");
	}
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"調整値を初期化"))) m_spacingSettings = SpacingMatchSettings{};
	if (!m_spacingSettingsStatus.empty()) ImGui::TextUnformatted(m_spacingSettingsStatus.c_str());
}

void BattleScene::DebugDrawOption()
{


	ImGui::Checkbox(UiUtf8(u8"床の当たり判定"), &m_drawFloorCollision);
	ImGui::Checkbox(UiUtf8(u8"壁の当たり判定"), &m_drawWallCollision);
	ImGui::Checkbox(UiUtf8(u8"歩行不可グリッドを表示（赤）"), &m_drawNavigationGrid);
	ImGui::Checkbox(UiUtf8(u8"自分の経路探索グリッド"), &m_drawPlayerNavigationGrid);
	ImGui::Checkbox(UiUtf8(u8"AIの経路探索グリッド"), &m_drawEnemyNavigationGrid);
	ImGui::Checkbox(UiUtf8(u8"自分の当たり判定"), &m_drawPlayerBS);
	ImGui::Checkbox(UiUtf8(u8"AIの当たり判定"), &m_drawEnemyBS);
	ImGui::Checkbox(UiUtf8(u8"マウス位置の地面判定"), &m_drawMouseHit);
	ImGui::Checkbox(UiUtf8(u8"AIの視界"), &m_drawEnemyView);


}

void BattleScene::DebugPlayerModelSettings()
{
	ImGui::Separator();
	ImGui::Text(UiUtf8(u8"キャラクターと弾の見た目"));
	if (ImGui::SliderFloat(UiUtf8(u8"キャラクターの大きさ"), &m_archerScaleMultiplier, 0.5f, 3.0f, UiUtf8(u8"%.2f倍")))
	{
		ApplyArcherModelScale();
	}
	ImGui::TextUnformatted(UiUtf8(u8"矢の生成位置は対戦設定で調整できます。"));
	ImGui::TextUnformatted(UiUtf8(u8"通常攻撃の発射時点は「攻撃確定」の終了時です。"));
	if (ImGui::Button(UiUtf8(u8"見た目の設定を初期化")))
	{
		m_archerScaleMultiplier = 1.0f;
		ApplyArcherModelScale();
	}
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"見た目の設定を保存")))
	{
		m_playerModelSettingsStatus = SavePlayerModelSettings()
			? UiUtf8(u8"設定を保存しました")
			: UiUtf8(u8"設定を保存できませんでした");
	}
	ImGui::SameLine();
	if (ImGui::Button(UiUtf8(u8"見た目の設定を読み込む")))
	{
		if (LoadPlayerModelSettings())
		{
			ApplyArcherModelScale();
			m_playerModelSettingsStatus = UiUtf8(u8"設定を読み込みました");
		}
		else
		{
			m_playerModelSettingsStatus = UiUtf8(u8"設定を読み込めませんでした");
		}
	}
	if (!m_playerModelSettingsStatus.empty())
	{
		ImGui::TextUnformatted(m_playerModelSettingsStatus.c_str());
	}
	ImGui::Text(UiUtf8(u8"保存先: ユーザーのLocalAppData/LoreofLost/player_model_settings.json"));
}
