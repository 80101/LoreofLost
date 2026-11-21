/** @file
 * @brief （概要）探索設定の数値読込補助。
 */
#pragma once
#include <string>
#include <cstdlib>
#include <cmath>
/** @brief （概要）フィールドが参照する既存JSON数値の読込補助。 */
namespace FieldSettingsDetail {
    /** @brief （概要）対戦設定のJSONから指定された数値を読む。 */
    inline bool ReadSetting(const std::string& json, const char* key, float& value)
    {
        const std::size_t at = json.find(std::string("\"") + key + "\"");
        if (at == std::string::npos) return false;
        const std::size_t colon = json.find(':', at);
        if (colon == std::string::npos) return false;
        const char* start = json.c_str() + colon + 1;
        char* end = nullptr;
        const float parsed = std::strtof(start, &end);
        if (end == start || !std::isfinite(parsed)) return false;
        value = parsed;
        return true;
    }
}
