/** @file
 * @brief （概要）固定地形の探索データの識別情報とJSON・バイナリ保存。
 */
#pragma once
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <vector>

/** @brief （概要）固定通行データのJSON条件情報と、明示的な形式のバイナリを保存・検証する。 */
namespace NavigationCache
{
    constexpr uint32_t Version=1; ///< @brief （概要）判定規則や保存形式を変更したら増やし、古いキャッシュを無効化する。
    /** @brief （概要）ポインタやC++構造体の配置に依存しない、1ノード分の保存情報。 */
    struct Cell { bool walkable=false;float height=0,ground=0;uint8_t safe=0,clear=0;std::array<uint8_t,9> edges{}; };
    /** @brief （概要）バイト列の破損検出用ハッシュ。暗号用途では使用しない。 */
    /** @details （詳細）14695981039346656037はFNV-1a 64bitの初期値、1099511628211は同アルゴリズムの素数。
     * ファイル識別用で、暗号学的な安全性を保証する署名ではない。
     */
    inline uint64_t Hash(const std::vector<uint8_t>& bytes)
    { uint64_t h=14695981039346656037ull;for(auto b:bytes){h^=b;h*=1099511628211ull;}return h; }
    /** @brief （概要）条件識別とバイナリの整合性をJSONへ記録する。
     * @details （詳細）自動生成専用の正規形式。手編集や未知の形式は一致しないため再生成される。 */
    inline std::string Metadata(const std::string& conditions,size_t count,uint64_t checksum)
    { return "{\n  \"formatVersion\": "+std::to_string(Version)+",\n  \"conditions\": "+conditions+",\n  \"cellCount\": "+std::to_string(count)+",\n  \"binaryChecksum\": \""+std::to_string(checksum)+"\"\n}\n"; }
    /** @brief （概要）固定サイズ・リトルエンディアンで数値を書き出す。 */
    inline void Word(std::vector<uint8_t>& out,uint32_t v) {for(int i=0;i<4;++i)out.push_back(static_cast<uint8_t>(v>>(i*8)));}
    /** @brief （概要）JSONとバイナリを全検証し、成功した場合だけ出力を更新する。
     * @details （詳細）不足・旧条件・チェックサム不一致・不正な値はfalse。呼び出し側が安全な再生成へ戻す。 */
    inline bool Load(const std::filesystem::path& directory,const std::string& conditions,size_t expected,std::vector<Cell>& result)
    {
        try
        {
            if(expected==0 || expected>4000000) return false;
            const auto binary=directory/"field_navigation.bin",json=directory/"field_navigation.json";
            if(std::filesystem::file_size(binary)!=16+expected*20 || std::filesystem::file_size(json)>8192) return false;
            std::ifstream in(binary,std::ios::binary);std::vector<uint8_t> bytes(16+expected*20);
            if(!in.read(reinterpret_cast<char*>(bytes.data()),bytes.size())) return false;
            std::ifstream meta(json);std::string text((std::istreambuf_iterator<char>(meta)),{});
            if(text!=Metadata(conditions,expected,Hash(bytes))) return false;
            size_t cursor=0;
            const auto word=[&]() {uint32_t v=0;for(int i=0;i<4;++i)v|=uint32_t(bytes[cursor++])<<(i*8);return v;};
            for(char ch:std::string("LORNAV01")) if(bytes[cursor++]!=static_cast<uint8_t>(ch)) return false;
            if(word()!=Version || word()!=expected) return false;
            std::vector<Cell> cells(expected);
            for(auto& c:cells)
            {
                const auto walk=bytes[cursor++];if(walk>1)return false;c.walkable=walk!=0;
                c.height=std::bit_cast<float>(word());c.safe=bytes[cursor++];c.ground=std::bit_cast<float>(word());c.clear=bytes[cursor++];
                if(!std::isfinite(c.height)||!std::isfinite(c.ground)||c.safe>2||c.clear>1||
                    (c.clear && c.safe!=1)||(c.safe==1 && !c.walkable)) return false;
                for(auto& edge:c.edges){edge=bytes[cursor++];if(edge>2)return false;}
            }
            result.swap(cells);return true;
        }
        catch(const std::exception&) {return false;}
    }
    /** @brief （概要）一時ファイル経由で保存する。途中失敗した組はLoadの整合性検証で使用されない。
     * @return （戻り値）保存成功ならtrue。失敗してもメモリ上の生成結果は引き続き利用できる。 */
    inline bool Save(const std::filesystem::path& directory,const std::string& conditions,const std::vector<Cell>& cells)
    {
        try
        {
            std::vector<uint8_t> bytes;bytes.reserve(16+cells.size()*20);
            for(char c:std::string("LORNAV01"))bytes.push_back(c);
            Word(bytes,Version);Word(bytes,static_cast<uint32_t>(cells.size()));
            for(const auto& c:cells)
            { bytes.push_back(c.walkable);Word(bytes,std::bit_cast<uint32_t>(c.height));bytes.push_back(c.safe);
                Word(bytes,std::bit_cast<uint32_t>(c.ground));bytes.push_back(c.clear);for(auto edge:c.edges)bytes.push_back(edge); }
            std::filesystem::create_directories(directory);
            const auto bin=directory/"field_navigation.bin",json=directory/"field_navigation.json";
            auto tmpBin=bin;tmpBin+=".tmp";auto tmpJson=json;tmpJson+=".tmp";
            { std::ofstream out(tmpBin,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());out.close();if(!out)return false; }
            { std::ofstream out(tmpJson);out<<Metadata(conditions,cells.size(),Hash(bytes));out.close();if(!out)return false; }
            std::error_code ec;std::filesystem::remove(bin,ec);std::filesystem::rename(tmpBin,bin);
            std::filesystem::remove(json,ec);std::filesystem::rename(tmpJson,json);return true;
        }
        catch(const std::exception&) {return false;}
    }
}
