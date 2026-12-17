/** @file
 * @brief （概要）対戦設定の保存キー・個性プリセット・JSON補助・入力値補正を内部で共用する。
 */
#pragma once
#include "BattleSettings.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <utility>
/** @brief （概要）設定の保存キー・プリセット・互換読込と編集の補助。
 * @details （詳細）対戦設定専用。無名名前空間により翻訳単位内に限定する。 */
namespace {
	/** @brief （概要）六倍率のUIと保存キーを同じ順番で扱うための項目表。 */
	constexpr float AiUtility::Behavior::* kBehaviorMembers[]={&AiUtility::Behavior::engage,&AiUtility::Behavior::pursue,
		&AiUtility::Behavior::resource,&AiUtility::Behavior::intercept,&AiUtility::Behavior::safety,&AiUtility::Behavior::qUse};
	constexpr const char* kBehaviorKeys[]={"Engage","Pursue","Resource","Intercept","Safety","QUse"};
	constexpr const char* kOverlaySettingNames[] = {
		"welcomeTitle", "welcomeHint", "welcomeRule", "welcomeControls", "startButton",
		"resultTitle", "victoryText", "defeatText", "scoreValue", "scoreCaption",
		"hpValue", "resourceValue", "rematchButton"
	};
	/** @brief （概要）設定ファイル内でAIタイプと六つの行動を識別する名前。 */
	constexpr const char* kAiWeightStyleNames[] = { "Standard", "Kill", "Resource", "Improved" };
	constexpr const char* kAiWeightActionNames[] = { "Attack", "Resource", "Defend", "Retreat", "Poke", "Contest" };
	constexpr float AiUtility::Weights::* kAiWeightFields[] = {
		&AiUtility::Weights::attack, &AiUtility::Weights::resource,
		&AiUtility::Weights::defend, &AiUtility::Weights::retreat, &AiUtility::Weights::poke,
		&AiUtility::Weights::contestResource
	};
	template <typename Character>
	const char* UiUtf8(const Character* text) noexcept
	{
		return reinterpret_cast<const char*>(text);
	}
	/** @brief （概要）資源判断の設定名・表示名・範囲を一か所で定義する。
	 *  @details （詳細）保存と読込とImGuiが同じ項目を扱い、項目の追加漏れを防ぐ。
	 */
	struct ResourceDecisionField
	{
		const char* key; ///< @brief （概要）JSON内で項目を識別する英語名。
		const char* label; ///< @brief （概要）ImGuiに表示する項目名と単位。
		float AiUtility::ResourceDecision::* member; ///< @brief （概要）調整する係数を指すメンバーポインタ。
		float maximum; ///< @brief （概要）入力と読込で許可する最大値。最小値は0。
	};
	const ResourceDecisionField kResourceDecisionFields[] = {
		{ "AutoWeight", UiUtf8(u8"通常攻撃による取得（倍率）"), &AiUtility::ResourceDecision::autoWeight, 3.0f },
		{ "QWeight", UiUtf8(u8"Qによる取得（倍率）"), &AiUtility::ResourceDecision::qWeight, 3.0f },
		{ "BothBonusWeight", UiUtf8(u8"両取りの追加評価（倍率）"), &AiUtility::ResourceDecision::bothBonusWeight, 3.0f },
		{ "SpeedBonus", UiUtf8(u8"Qの到達時間の優位性（最大加点）"), &AiUtility::ResourceDecision::speedBonus, 2.0f },
		{ "RiskWeight", UiUtf8(u8"Q中の反撃リスク（減点倍率）"), &AiUtility::ResourceDecision::riskWeight, 3.0f },
		{ "ConservePenalty", UiUtf8(u8"安全な通常攻撃がある時のQ温存（減点）"), &AiUtility::ResourceDecision::conservePenalty, 2.0f },
		{ "MatchPointWeight", UiUtf8(u8"勝利直前の取得評価（加点倍率）"), &AiUtility::ResourceDecision::matchPointWeight, 3.0f }
	};
	/** @brief （概要）資源取得の七係数をまとめた調整開始用プリセット。
	 *  @details （詳細）配列の順番を保存用IDとして使う。既存IDの意味を変えないよう末尾へ追加する。
	 */
	struct ResourceDecisionPreset
	{
		const char* name; ///< @brief （概要）選択欄と適用状態に表示する名前。
		AiUtility::ResourceDecision values; ///< @brief （概要）適用ボタンでコピーする七係数。
	};
	const ResourceDecisionPreset kResourceDecisionPresets[] = {
		{ UiUtf8(u8"バランス型"), {1.00f, 1.00f, 1.00f, 0.30f, 1.00f, 0.35f, 1.00f} },
		{ UiUtf8(u8"両取り重視"), {0.80f, 0.85f, 1.60f, 0.30f, 0.80f, 0.30f, 1.20f} },
		{ UiUtf8(u8"堅実取得型"), {1.30f, 1.10f, 0.70f, 0.40f, 1.40f, 0.55f, 1.40f} },
		{ UiUtf8(u8"Q取得重視"), {0.70f, 1.45f, 1.00f, 0.55f, 1.20f, 0.15f, 1.20f} },
		{ UiUtf8(u8"勝ち切り重視"), {1.00f, 1.10f, 1.10f, 0.35f, 1.20f, 0.35f, 1.80f} }
	};
	/** @brief （概要）数値が指定したプリセットと一致するか確認する。
	 *  @param values （引数）実際に使用・保存されている七係数。
	 *  @param preset （引数）比較するプリセットID。
	 *  @return （戻り値）有効なIDで全係数が一致すればtrue。
	 *  @details （詳細）保存時の小数点以下三桁への丸め誤差だけを許容する。
	 */
	bool MatchesResourcePreset(const AiUtility::ResourceDecision& values, int preset)
	{
		if (preset < 0 || preset >= static_cast<int>(std::size(kResourceDecisionPresets))) return false;
		for (const auto& field : kResourceDecisionFields)
			if (!std::isfinite(values.*field.member) ||
				std::abs(values.*field.member - kResourceDecisionPresets[preset].values.*field.member) > 0.0005f)
				return false;
		return true;
	}
	bool ReadJsonFloat(const std::string& json, const char* key, float& value)
	{
		const std::string quotedKey = std::string("\"") + key + "\"";
		const std::size_t keyPosition = json.find(quotedKey);
		if (keyPosition == std::string::npos)
		{
			return false;
		}

		const std::size_t colonPosition = json.find(':', keyPosition + quotedKey.size());
		if (colonPosition == std::string::npos)
		{
			return false;
		}

		char* end = nullptr;
		const char* numberStart = json.c_str() + colonPosition + 1;
		const float parsed = std::strtof(numberStart, &end);
		if (end == numberStart || !std::isfinite(parsed))
		{
			return false;
		}

		value = parsed;
		return true;
	}
	std::string EscapeJsonString(const std::string& value)
	{
		std::string escaped;
		for (unsigned char ch : value)
		{
			if (ch == '"' || ch == '\\') { escaped += '\\'; escaped += static_cast<char>(ch); }
			else if (ch == '\n') escaped += "\\n";
			else if (ch == '\r') escaped += "\\r";
			else if (ch == '\t') escaped += "\\t";
			else if (ch >= 0x20) escaped += static_cast<char>(ch);
		}
		return escaped;
	}
	bool ReadJsonString(const std::string& json, const std::string& key, std::string& value)
	{
		const std::size_t keyPos = json.find('"' + key + '"');
		if (keyPos == std::string::npos) return false;
		const std::size_t colon = json.find(':', keyPos + key.size() + 2);
		if (colon == std::string::npos) return false;
		std::size_t pos = json.find_first_not_of(" \t\r\n", colon + 1);
		if (pos == std::string::npos || json[pos++] != '"') return false;
		std::string parsed;
		for (; pos < json.size(); ++pos)
		{
			const char ch = json[pos];
			if (ch == '"') { value = std::move(parsed); return true; }
			if (ch == '\\' && ++pos < json.size())
			{
				switch (json[pos])
				{
				case 'n': parsed += '\n'; break;
				case 'r': parsed += '\r'; break;
				case 't': parsed += '\t'; break;
				case '"': parsed += '"'; break;
				case '\\': parsed += '\\'; break;
				default: return false;
				}
			}
			else parsed += ch;
		}
		return false;
	}
	void NormalizeAttackPhaseRatio(BattleConfiguration::AttackPhaseRatio& ratio)
	{
		const auto positive = [](float value) { return std::isfinite(value) ? (std::max)(0.0f, value) : 0.0f; };
		ratio.prepare = positive(ratio.prepare);
		ratio.commit = positive(ratio.commit);
		ratio.recovery = positive(ratio.recovery);
		const float total = ratio.prepare + ratio.commit + ratio.recovery;
		if (total <= 0.00001f) { ratio = {}; return; }
		ratio.prepare /= total;
		ratio.commit /= total;
		ratio.recovery = 1.0f - ratio.prepare - ratio.commit;
	}
	void SetAttackPhaseRatio(BattleConfiguration::AttackPhaseRatio& ratio, int edited, float percent)
	{
		float* values[] = { &ratio.prepare, &ratio.commit, &ratio.recovery };
		const int firstOther = (edited + 1) % 3;
		const int secondOther = (edited + 2) % 3;
		const float remainder = 1.0f - std::clamp(percent / 100.0f, 0.0f, 1.0f);
		const float oldOthers = *values[firstOther] + *values[secondOther];
		const float firstShare = oldOthers > 0.00001f ? *values[firstOther] / oldOthers : 0.5f;
		*values[edited] = 1.0f - remainder;
		*values[firstOther] = remainder * firstShare;
		*values[secondOther] = remainder - *values[firstOther];
	}
}
