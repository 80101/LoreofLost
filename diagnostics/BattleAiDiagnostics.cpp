/** @file
 * @brief （概要）対戦AIの判断記録と参考評価の開発用表示。
 * @details （詳細）対戦状態はBattleSceneが所有する。このファイルでは担当する処理だけを実装する。
 */
/** @details （詳細）編集用数値の表記：Slider/Dragの最小・最大は右側ラベルに対応する設定の編集範囲、Dragの直後の小数はマウス移動への感度。
 * %.nfのnは表示小数桁数で保存精度ではない。
 * 色は0～1またはIM_COL32の0～255、単位は各項目の秒・倍率・px表示に従う。
 * 採用範囲の実測根拠は未記録のものを含む。
 */
#include "../scene/BattleScene.h"
#include "../system/imgui/imgui.h"
#include "../ui/battle/BattleUiText.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>
using BattleUiDetail::UiUtf8;

/** @brief （概要）実際の判断記録と参考評価を開発用のImGuiへ表示する。 */
void BattleScene::DrawAiDiagnostics()
{
	if (!ImGui::TreeNode(UiUtf8(u8"AI判断診断（工程1～5）"))) return;
	ImGui::TextWrapped(UiUtf8(u8"実際の行動は4種類の旧判断方式です。以下の共通評価は参考表示で、操作には使いません。両者の点数は尺度が異なります。"));
	const char* sources[] = { UiUtf8(u8"実際の判断記録"), UiUtf8(u8"固定例：通常攻撃は届かずQは届く"),
		UiUtf8(u8"固定例：通常攻撃で安全に取得"), UiUtf8(u8"固定例：相手と資源が一直線"),
		UiUtf8(u8"固定例：HP1で反撃の危険"), UiUtf8(u8"固定例：あと資源1個で勝利") };
	ImGui::Combo(UiUtf8(u8"診断の入力"), &m_aiDiagnosticScenario, sources, IM_ARRAYSIZE(sources));
	AiDiagnosticFrame synthetic;
	const AiDiagnosticFrame* displayed = nullptr;
	if (m_aiDiagnosticScenario == 0 && !m_aiDiagnosticHistory.empty())
	{
		if (ImGui::Button(UiUtf8(u8"最新の記録を追う"))) m_aiDiagnosticHistoryIndex = -1;
		int index = m_aiDiagnosticHistoryIndex < 0 ? static_cast<int>(m_aiDiagnosticHistory.size()) - 1 : m_aiDiagnosticHistoryIndex;
		if (ImGui::SliderInt(UiUtf8(u8"過去の記録（最大64件）"), &index, 0, static_cast<int>(m_aiDiagnosticHistory.size()) - 1))
		{
			m_aiDiagnosticHistoryIndex = index;
			m_aiDiagnosticViewed = m_aiDiagnosticHistory[index];
		}
		displayed = m_aiDiagnosticHistoryIndex < 0 ? &m_aiDiagnosticHistory.back() : &m_aiDiagnosticViewed;
		ImGui::TextUnformatted(m_aiDiagnosticHistoryIndex < 0 ? UiUtf8(u8"表示：最新を追跡") : UiUtf8(u8"表示：過去の一件を固定（ゲームは進行します）"));
	}
	else if (m_aiDiagnosticScenario > 0)
	{
		synthetic.input = AiDecisionDiagnostics::Scenario(m_aiDiagnosticScenario - 1);
		synthetic.synthetic = true;
		auto& in = synthetic.input;
		in.observed.style = std::clamp(m_spacingSettings.aiStyle, 0, 3);
		synthetic.candidates = AiDecisionDiagnostics::Build(in);
		synthetic.situation = AiSituationEvaluator::Evaluate(in, synthetic.candidates);
		synthetic.phase = UiUtf8(u8"固定入力の共通評価（操作は実行していない）");
		synthetic.reason = UiUtf8(u8"固定例の位置・時間・射線はテスト用入力です。実際のマップや設定を変更しません。");
		displayed = &synthetic;
	}
	if (displayed && ImGui::Button(UiUtf8(u8"表示中の一件を比較基準として固定")))
	{ m_aiDiagnosticPinned = *displayed; m_aiDiagnosticHasPinned = true; }
	const auto stateName = [](MatchIntent state)
	{
		switch (state)
		{
		case MatchIntent::Attack: return UiUtf8(u8"攻撃"); case MatchIntent::Resource: return UiUtf8(u8"通常攻撃で資源取得／出現待ち");
		case MatchIntent::Poke: return UiUtf8(u8"Q"); case MatchIntent::Retreat: return UiUtf8(u8"撤退");
		case MatchIntent::ContestResource: return UiUtf8(u8"資源妨害"); case MatchIntent::Dodge: return UiUtf8(u8"回避");
		default: return UiUtf8(u8"防衛");
		}
	};
	const auto draw = [&](const AiDiagnosticFrame& frame)
	{
		using namespace AiDecisionDiagnostics;
		const auto& in = frame.input; const auto& u = in.observed;
		ImGui::Text(UiUtf8(u8"時刻 %.2f秒 / %s"), in.time, frame.phase.c_str());
		if (frame.synthetic) ImGui::TextUnformatted(UiUtf8(u8"固定例：参考評価のみ（ゲームは操作していません）"));
		else ImGui::Text(UiUtf8(u8"実際の旧AIの状態: %s / 目的地 (%.1f, %.1f)"),
			stateName(frame.actualState), frame.actualDestination.x, frame.actualDestination.z);
		ImGui::TextWrapped("%s", frame.reason.c_str());
		if (frame.legacyScoresCurrent && ImGui::TreeNode(UiUtf8(u8"実際に使った旧AIの点数")))
		{
			for (const auto& score : frame.legacyScores.scores)
			{
				if (score.available)
					ImGui::Text(UiUtf8(u8"%s: %.3f / 戦術補正 %+.3f%s"), stateName(score.state), score.value, score.tacticalAdjustment,
						score.state == frame.legacyScores.choice ? UiUtf8(u8" ← 旧AIが採点で選択") : "");
				else ImGui::Text(UiUtf8(u8"%s: 旧AIでは候補外"), stateName(score.state));
			}
			ImGui::TreePop();
		}
		else if (!frame.synthetic && !frame.legacyScoresCurrent)
			ImGui::TextUnformatted(UiUtf8(u8"この記録では旧AIの再採点を行っていません。"));
		if (ImGui::TreeNodeEx(UiUtf8(u8"判断材料"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::Text(UiUtf8(u8"観測の古さ %.2f秒 / HP 自分%d 相手%d / 資源数 自分%d 相手%d"), in.observationAge, u.enemyHP, u.playerHP, u.enemyResources, u.playerResources);
			ImGui::Text(UiUtf8(u8"位置XZ: 自分(%.1f, %.1f) 相手(%.1f, %.1f) 資源(%.1f, %.1f)"), in.self.x, in.self.z, in.player.x, in.player.z, in.resource.x, in.resource.z);
			ImGui::Text(UiUtf8(u8"通常射程 %.1f / Q射程 %.1f / 距離 相手%.1f 資源%.1f 相手から資源%.1f"), u.attackRange, u.qRange, u.distance, u.resourceDistance, u.playerResourceDistance);
			ImGui::Text(UiUtf8(u8"通常攻撃待ち 自分%.2f 相手%.2f / Q待ち %.2f / 動作固定 %d"), u.enemyAttackCooldown, u.playerAttackCooldown, in.qCooldownSeconds, in.locked);
			ImGui::Text(UiUtf8(u8"相手Q: 待ち%.2f ため残り%.2f 硬直残り%.2f / 相手が資源を攻撃対象にしている%d"), in.playerQCooldownSeconds, in.playerQWindupSeconds, u.playerPokeRecovery, u.playerTargetsResource);
			ImGui::Text(UiUtf8(u8"通常発射まで %.2f秒 / Qため %.2f秒・硬直 %.2f秒 / Q資源射線%d 両取り射線%d"), in.autoReleaseSeconds, in.qWindupSeconds, in.qRecoverySeconds, u.qCanHitResource, u.qCanHitBoth);
			ImGui::Text(UiUtf8(u8"通常ダメージ%d Qダメージ%d / Q再使用設定%.2f秒 / 相手の攻撃周期%.2f秒"), in.autoDamage, in.qDamage, in.qReuseSeconds, in.playerAttackCycle);
			ImGui::Text(UiUtf8(u8"資源 出現中%d 出現まで%.2f秒 / 識別番号 観測%d 現在%d / 現在有効%d"), u.resourceActive, in.resourceSpawnSeconds, in.observedGeneration, in.currentGeneration, in.currentResourceActive);
			ImGui::Text(UiUtf8(u8"マップ%d 境界 %.1f / %.1f / 次の陣地ダメージ %.2f秒（-1は危険陣地外） / 帰還危険%d Q脅威%d"), in.map.map, in.map.Left(), in.map.Right(), in.territorySecondsLeft, in.territoryDanger, in.qThreat);
			ImGui::TreePop();
		}
		if (ImGui::TreeNodeEx(UiUtf8(u8"工程4：個性倍率なしの共通評価"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::TextWrapped(UiUtf8(u8"評価点＝利益－危険－時間－Q消費。1HPを1点、資源を1.2点、勝利を追加6点として共通評価します。"));
			if (frame.situation.bestIndex >= 0)
			{
				const auto& candidate = frame.candidates[frame.situation.bestIndex];
				ImGui::Text(UiUtf8(u8"この観測での共通評価最高点: %s / %s"), Name(candidate.action),
					UiUtf8(u8"参考のみ・未実行"));
				if (candidate.status == Status::Waiting) ImGui::TextUnformatted(UiUtf8(u8"この候補には移動または待機が必要です。今すぐの発射指示ではありません。"));
			}
			else ImGui::TextUnformatted(UiUtf8(u8"共通評価の参考候補なし（成立する候補がない／入力が不正）"));
			if (frame.situation.emergency) ImGui::TextWrapped(UiUtf8(u8"緊急帰還またはQ回避が必要です。下の通常評価だけでは行動を決めません。"));
			if (ImGui::BeginTable("commonSituation", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
			{
				ImGui::TableSetupColumn(UiUtf8(u8"候補"), ImGuiTableColumnFlags_WidthStretch, 3);
				ImGui::TableSetupColumn(UiUtf8(u8"利益")); ImGui::TableSetupColumn(UiUtf8(u8"危険"));
				ImGui::TableSetupColumn(UiUtf8(u8"時間")); ImGui::TableSetupColumn(UiUtf8(u8"Q消費"));
				ImGui::TableSetupColumn(UiUtf8(u8"評価点")); ImGui::TableHeadersRow();
				for (std::size_t i = 0; i < frame.candidates.size(); ++i)
				{
					const auto& score = frame.situation.scores[i];
					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0);
					ImGui::TextWrapped("%s%s", Name(frame.candidates[i].action), static_cast<int>(i) == frame.situation.bestIndex ? " *" : "");
					if (!score.eligible)
					{
						ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(UiUtf8(u8"採点対象外"));
						continue;
					}
					const float values[] = { score.benefit, score.risk, score.timeCost, score.qCost, score.total };
					for (int col = 0; col < 5; ++col)
					{ ImGui::TableSetColumnIndex(col + 1); ImGui::Text("%.3f", values[col]); }
				}
				ImGui::EndTable();
			}
			ImGui::TextWrapped(UiUtf8(u8"各候補を下で展開すると内訳を確認できます。取得見込み・命中見込みは簡易指標で、実測した確率ではありません。相手の飛行中の弾、迂回、Q回避後の将来は未評価です。"));
			ImGui::TreePop();
		}
		ImGui::TextWrapped(UiUtf8(u8"新候補は物理条件だけで整理します。危険は警告として残し、性格や点数では除外しません。時間は直線移動・静止した観測対象での見積もりです。候補外の時間は参考値です。"));
		for (const auto& c : frame.candidates)
		{
			ImGui::PushID(static_cast<int>(c.action));
			const char* status = c.status == Status::Rejected ? UiUtf8(u8"候補外") : c.status == Status::Waiting ? UiUtf8(u8"移動・待機が必要") : UiUtf8(u8"開始可能");
			if (ImGui::TreeNode("candidate", "%s: %s / %.2fs", Name(c.action), status, c.completionSeconds))
			{
				ImGui::Text(UiUtf8(u8"対象: %s / 資源ID%d / 仮目的地(%.1f, %.1f) / 射撃方向(%.2f, %.2f)"), c.bothTargets ? UiUtf8(u8"相手＋資源") : c.resourceTarget ? UiUtf8(u8"資源") : c.action == Action::Retreat ? UiUtf8(u8"安全な位置") : UiUtf8(u8"相手"), c.resourceGeneration, c.destination.x, c.destination.z, c.direction.x, c.direction.z);
				ImGui::Text(UiUtf8(u8"移動%.2f 待ち%.2f 発射準備%.2f 飛行%.2f / 完了見込み%.2f秒"), c.approachSeconds, c.waitSeconds, c.releaseSeconds, c.flightSeconds, c.completionSeconds);
				const auto& score = frame.situation.scores[static_cast<std::size_t>(c.action)];
				if (score.eligible)
				{
					ImGui::Text(UiUtf8(u8"利益: 資源%.3f ダメージ%.3f 位置%.3f 勝利%.3f / 合計%.3f"), score.resourceBenefit, score.damageBenefit, score.positionBenefit, score.victoryBenefit, score.benefit);
					ImGui::Text(UiUtf8(u8"危険: 反撃%.3f 陣地%.3f 死亡%.3f 経路不明%.3f / 合計%.3f"), score.retaliationRisk, score.territoryRisk, score.deathRisk, score.pathRisk, score.risk);
					ImGui::Text(UiUtf8(u8"時間コスト%.3f Q消費%.3f / 評価点%.3f / 予測HP損失%.2f"), score.timeCost, score.qCost, score.total, score.expectedDamageTaken);
					if (c.action == Action::AutoResource || c.action == Action::ApproachResource || c.action == Action::QResource || c.action == Action::QBoth)
						ImGui::Text(UiUtf8(u8"資源取得見込み %.2f / 相手の最短取得見積もり %.2f秒"), score.resourceChance, score.playerResourceSeconds);
					if (score.raceDisadvantage) ImGui::TextUnformatted(UiUtf8(u8"注意: 相手の取得が先になる見積もり"));
					if (score.lethalRisk) ImGui::TextUnformatted(UiUtf8(u8"注意: 予測HP損失が残りHP以上"));
				}
				else ImGui::TextUnformatted(UiUtf8(u8"共通評価の採点対象外。成立条件と入力の有効性を確認してください。"));
				for (unsigned bit = 1; bit <= Dead; bit <<= 1)
					if (c.reasons & bit) ImGui::BulletText("%s", ReasonText(static_cast<Reason>(bit)));
				if (c.reasons == None) ImGui::TextUnformatted(UiUtf8(u8"候補条件を満たす"));
				if (c.retaliationRisk) ImGui::TextUnformatted(UiUtf8(u8"警告: 行動中に相手が通常攻撃で反撃できる見込み"));
				if (!c.directPath) ImGui::TextUnformatted(UiUtf8(u8"警告: 直線経路不可。迂回経路と迂回時間は未評価"));
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	};
	if (displayed) { ImGui::PushID("live"); draw(*displayed); ImGui::PopID(); }
	else ImGui::TextUnformatted(UiUtf8(u8"試合開始後に旧判断方式の判断記録を表示します。固定例は開始前でも確認できます。"));
	if (m_aiDiagnosticHasPinned && ImGui::TreeNode(UiUtf8(u8"固定した比較基準（再戦しても保持）")))
	{ ImGui::PushID("pinned"); draw(m_aiDiagnosticPinned); ImGui::PopID(); ImGui::TreePop(); }
	ImGui::TreePop();
}

