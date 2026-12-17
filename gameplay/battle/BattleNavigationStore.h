/** @file
 * @brief （概要）対戦用の固定地形データをメモリ共有・JSON情報・バイナリ本体から復元し、不一致時に再生成する。
 */
#pragma once
#include "BattleNavigationData.h"
#include "../../system/navigation/NavigationCache.h"
#include <chrono>
#include <functional>
#include <memory>
#include <unordered_map>
#include <deque>
#include <stdexcept>
#ifdef _WIN32
#include <Windows.h>
#endif

/** @brief （概要）固定通行データをメモリ・ユーザーファイル・同梱ファイルの順で取得する。
 * @details （詳細）描画装置とシーンに依存しない。メインスレッドから使用する。
 * 保存対象は固定情報だけで、現在位置・クリック候補・任意座標キャッシュは含めない。 */
namespace BattleNavigationStore {
using Data=BattleNavigationData;
using Clock=std::chrono::steady_clock;
inline constexpr uint32_t Version=1; ///< @brief （概要）保存形式または通行判定規則を変更したら増やす。
enum class Source { None,Memory,UserFile,BundledFile,Generated };
struct Result {
    std::shared_ptr<const Data> data;
    Source source=Source::None;
    double totalMs=0,ioMs=0,buildMs=0; ///< @brief （概要）取得全体・ファイル入出力・今回の生成時間。単位はms。
    bool saved=false; ///< @brief （概要）今回再生成した結果をユーザー領域へ保存できた場合だけtrue。
};
/** @brief （概要）再戦で再利用する強参照。条件違いは最大4件とし、古い登録から解放する。
 * @details （詳細）シーンの参照中データは登録から外れても生存する。weak_ptrだけではシーン破棄時に消えるため強参照を使う。 */
inline std::unordered_map<std::string,std::shared_ptr<const Data>> memory;
inline std::deque<std::string> order;
inline double Milliseconds(Clock::time_point start) {return std::chrono::duration<double,std::milli>(Clock::now()-start).count();}

/** @brief （概要）復元データの座標・隣接接続・領域分類を検証する。
 * @param expected （引数）現在のグリッド中心。保存座標はビット単位で一致する必要がある。
 * @param width （引数）グリッド横セル数。
 * @return （戻り値）対称な8近傍接続と、生成時と同じ連結領域の並びならtrue。
 * @details （詳細）床・壁の精密判定は繰り返さず、条件識別とファイル整合性で生成結果の対応を保証する。 */
inline bool Validate(const Data& d,const std::vector<BattleMoveGoal::Point>& expected,int width) {
    const size_t n=expected.size();
    /** @details （詳細）4000000は復元時のセル数上限。下の隣接検証はXZ差±1以内の8近傍だけを許可し、-1の領域番号は安全セルとして登録されていないことを表す。 */
    if(width<=0||n==0||n>4000000||n%width||d.centers.size()!=n||d.links.size()!=n||d.region.size()!=n||d.regions.size()>n)return false;
    for(size_t i=0;i<n;++i){
        const auto p=d.centers[i],e=expected[i];
        if(!std::isfinite(p.x)||!std::isfinite(p.z)||std::bit_cast<uint32_t>(p.x)!=std::bit_cast<uint32_t>(e.x)||
            std::bit_cast<uint32_t>(p.z)!=std::bit_cast<uint32_t>(e.z)||d.region[i]<-1||
            (d.region[i]>=0&&static_cast<size_t>(d.region[i])>=d.regions.size())||d.links[i].size()>8)return false;
        if(d.region[i]<0&&!d.links[i].empty())return false;
        std::vector<int> seen;
        for(int j:d.links[i]){
            if(j<0||static_cast<size_t>(j)>=n||j==static_cast<int>(i)||d.region[i]<0||d.region[j]!=d.region[i]||
                std::abs(j%width-static_cast<int>(i)%width)>1||std::abs(j/width-static_cast<int>(i)/width)>1||
                std::find(seen.begin(),seen.end(),j)!=seen.end())return false;
            seen.push_back(j);
        }
    }
    for(size_t i=0;i<n;++i)for(int j:d.links[i])
        if(std::find(d.links[j].begin(),d.links[j].end(),static_cast<int>(i))==d.links[j].end())return false;
    // 同じラベルの孤立群や重複登録も拒否する。Buildと同じ走査順で分類を再現する。
    std::vector<bool> visited(n,false);size_t id=0;
    for(size_t i=0;i<n;++i){
        if(d.region[i]<0||visited[i])continue;
        if(id>=d.regions.size()||d.region[i]!=static_cast<int>(id))return false;
        std::vector<int> group{static_cast<int>(i)};visited[i]=true;
        for(size_t head=0;head<group.size();++head)for(int j:d.links[group[head]])if(!visited[j]){visited[j]=true;group.push_back(j);}
        if(group!=d.regions[id++])return false;
    }
    return id==d.regions.size();
}

/** @brief （概要）条件文字列・件数・バイナリ検査値を自動生成専用のJSONへ記録する。 */
inline std::string Metadata(const std::string& conditions,size_t count,uint64_t hash) {
    return "{\n  \"formatVersion\": "+std::to_string(Version)+",\n  \"conditions\": "+conditions+
        ",\n  \"cellCount\": "+std::to_string(count)+",\n  \"binaryChecksum\": \""+std::to_string(hash)+"\"\n}\n";
}
/** @brief （概要）書き切った一時ファイルを置換する。置換失敗時に元ファイルを先に削除しない。 */
inline bool CommitFile(const std::filesystem::path& temporary,const std::filesystem::path& destination){
#ifdef _WIN32
    return MoveFileExW(temporary.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
#else
    std::error_code ec;std::filesystem::rename(temporary,destination,ec);return !ec;
#endif
}
/** @brief （概要）JSONとバイナリを検証し、成功時だけデータを返す。旧形式・欠損・破損は再生成へ戻す。
 * @details （詳細）リトルエンディアン32bit値で格納し、構造体配置・ポインタ・vector内部表現を保存しない。 */
inline std::shared_ptr<const Data> Load(const std::filesystem::path& directory,const std::string& conditions,
    const std::vector<BattleMoveGoal::Point>& expected,int width) {
    try {
        const size_t n=expected.size();if(!n||n>4000000)return {};
        const auto bin=directory/"battle_navigation.bin",json=directory/"battle_navigation.json";
        const auto size=std::filesystem::file_size(bin);
        /** @details （詳細）20バイトは固定ヘッダー分、セル数×16～56は本形式で許容するペイロードサイズ境界、16384バイトはJSONメタ情報の上限。
         * 破損・過大確保を拒否する境界で、マップ寸法ではない。
         */
        if(size<20+n*16||size>20+n*56||std::filesystem::file_size(json)>16384)return {};
        std::vector<uint8_t> bytes(static_cast<size_t>(size));std::ifstream in(bin,std::ios::binary);
        if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return {};
        std::ifstream meta(json);std::string text((std::istreambuf_iterator<char>(meta)),{});
        if(text!=Metadata(conditions,n,NavigationCache::Hash(bytes)))return {};
        size_t cursor=0;
        const auto word=[&](){if(cursor+4>bytes.size())throw std::runtime_error("truncated battle navigation");
            uint32_t v=0;for(int k=0;k<4;++k)v|=uint32_t(bytes[cursor++])<<(k*8);return v;};
        for(char c:std::string("LORBNC01"))if(bytes[cursor++]!=static_cast<uint8_t>(c))return {};
        if(word()!=Version||word()!=n)return {};
        const auto groups=word();if(groups>n)return {};
        auto d=std::make_shared<Data>();d->centers.resize(n);d->links.resize(n);d->region.resize(n);d->regions.resize(groups);
        for(size_t i=0;i<n;++i){
            d->centers[i]={std::bit_cast<float>(word()),std::bit_cast<float>(word())};
            const uint32_t r=word();if(r!=UINT32_MAX&&r>=groups)return {};
            d->region[i]=r==UINT32_MAX?-1:static_cast<int>(r);
            const auto degree=word();if(degree>8)return {};
            for(uint32_t k=0;k<degree;++k){const auto j=word();if(j>=n)return {};d->links[i].push_back(static_cast<int>(j));}
        }
        // 保存する領域一覧は並びも保持する。候補の処理順を再生成時と一致させるため。
        for(auto& group:d->regions){const auto count=word();if(count>n||count>(bytes.size()-cursor)/4)return {};
            for(uint32_t k=0;k<count;++k){const auto j=word();if(j>=n)return {};group.push_back(static_cast<int>(j));}}
        if(cursor!=bytes.size()||!Validate(*d,expected,width))return {};
        return d;
    }catch(const std::exception&){return {};}
}
/** @brief （概要）一時ファイルを書き切ってから置き換える。組の片方だけ更新された場合もLoadで拒否する。
 * @return （戻り値）両ファイル保存成功ならtrue。失敗してもメモリ上の結果は利用できる。 */
inline bool Save(const std::filesystem::path& directory,const std::string& conditions,const Data& d,int width){
    try {
        if(!Validate(d,d.centers,width))return false;
        std::vector<uint8_t> bytes;for(char c:std::string("LORBNC01"))bytes.push_back(c);
        const auto word=[&](uint32_t v){NavigationCache::Word(bytes,v);};
        word(Version);word(static_cast<uint32_t>(d.centers.size()));word(static_cast<uint32_t>(d.regions.size()));
        for(size_t i=0;i<d.centers.size();++i){
            word(std::bit_cast<uint32_t>(d.centers[i].x));word(std::bit_cast<uint32_t>(d.centers[i].z));
            word(static_cast<uint32_t>(d.region[i]));word(static_cast<uint32_t>(d.links[i].size()));
            for(int j:d.links[i])word(static_cast<uint32_t>(j));
        }
        for(const auto& group:d.regions){word(static_cast<uint32_t>(group.size()));for(int j:group)word(static_cast<uint32_t>(j));}
        std::filesystem::create_directories(directory);
        const auto bin=directory/"battle_navigation.bin",json=directory/"battle_navigation.json";
        std::string suffix=".tmp";
#ifdef _WIN32
        suffix="."+std::to_string(GetCurrentProcessId())+suffix;
#endif
        auto tmpBin=bin;tmpBin+=suffix;auto tmpJson=json;tmpJson+=suffix;
        {std::ofstream out(tmpBin,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));out.close();if(!out)return false;}
        {std::ofstream out(tmpJson);out<<Metadata(conditions,d.centers.size(),NavigationCache::Hash(bytes));out.close();if(!out)return false;}
        return CommitFile(tmpBin,bin)&&CommitFile(tmpJson,json);
    }catch(const std::exception&){return false;}
}
/** @brief （概要）条件が同じ固定データを共有し、ない場合だけファイル復元または従来判定による生成を行う。
 * @param build （引数）固定データが得られなかった場合だけ呼ぶ、従来どおりの安全判定を使う生成関数。
 * @details （詳細）ユーザー保存先へだけ書き込み、素材フォルダは変更しない。取得完了まで入力は開始しない。 */
inline Result Acquire(const std::string& key,const std::vector<BattleMoveGoal::Point>& expected,int width,
    const std::filesystem::path& user,const std::filesystem::path& bundled,
    const std::function<std::shared_ptr<const Data>()>& build){
    const auto begin=Clock::now();Result r;
    if(const auto it=memory.find(key);it!=memory.end()){r.data=it->second;r.source=Source::Memory;}
    else {
        auto io=Clock::now();r.data=Load(user,key,expected,width);
        if(r.data)r.source=Source::UserFile;
        else {r.data=Load(bundled,key,expected,width);if(r.data)r.source=Source::BundledFile;}
        r.ioMs=Milliseconds(io);
        if(!r.data){const auto generation=Clock::now();r.data=build();r.buildMs=Milliseconds(generation);r.source=Source::Generated;
            if(r.data){io=Clock::now();r.saved=Save(user,key,*r.data,width);r.ioMs+=Milliseconds(io);}}
        if(r.data){if(order.size()>=4){memory.erase(order.front());order.pop_front();}memory[key]=r.data;order.push_back(key);}
    }
    r.totalMs=Milliseconds(begin);return r;
}
}
