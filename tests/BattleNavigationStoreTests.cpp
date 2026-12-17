/** @file
 * @brief （概要）対戦ナビゲーションの共有・保存・復元と無効化条件を検証するテスト。
 */
#include "../gameplay/battle/BattleNavigationStore.h"
#include "../gameplay/battle/BattleWallClickCache.h"
#include <cassert>
#include <iostream>

/** @brief （概要）ゲームを起動せず、共有寿命・保存復元・破損時の復旧・補正結果の一致を検証する。 */
int main(){
    using namespace BattleNavigationStore;
    using Point=BattleMoveGoal::Point;
    constexpr int width=4;
    const std::string key="{\"rulesVersion\":1,\"test\":123}";
    std::vector<Point> centers;
    for(int z=0;z<4;++z)for(int x=0;x<width;++x)centers.push_back({x*20.f+10,z*20.f+10});
    const auto neighbors=[](int i,std::vector<int>& out){
        out.clear();for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
            int nx=i%width+x,nz=i/width+z;
            if((x||z)&&nx>=0&&nx<width&&nz>=0&&nz<4)out.push_back(nz*width+nx);
        }
    };
    const auto canMove=[](Point a,Point b){return a.x>=2&&b.x>=2&&a.x<80&&b.x<80&&a.z>=0&&b.z>=0&&a.z<80&&b.z<80;};
    int builds=0;
    const auto build=[&](){++builds;BattleWallClickCache c;c.Build(centers,std::vector<bool>(centers.size(),true),neighbors,canMove);return c.data;};
    const auto root=std::filesystem::current_path()/"bld/foundation"/("battle-navigation-"+std::to_string(Clock::now().time_since_epoch().count()));
    const auto user=root/"user",bundle=root/"bundle";
    memory.clear();order.clear();
    auto first=Acquire(key,centers,width,user,bundle,build);
    assert(first.source==Source::Generated&&first.saved&&builds==1&&Validate(*first.data,centers,width));
    auto shared=Acquire(key,centers,width,user,bundle,build);
    assert(shared.source==Source::Memory&&shared.data==first.data&&builds==1&&shared.buildMs==0&&shared.ioMs==0);
    // マネージャーがシーン相当の参照の破棄後も保持する。別起動は登録を空にして再現する。
    std::weak_ptr<const Data> retained=shared.data;first.data.reset();shared.data.reset();assert(!retained.expired());
    memory.clear();order.clear();assert(retained.expired());
    auto restored=Acquire(key,centers,width,user,bundle,build);
    assert(restored.source==Source::UserFile&&builds==1&&restored.buildMs==0);
    assert(Save(bundle,key,*restored.data,width));
    auto disk=Load(bundle,key,centers,width);assert(disk&&disk->links==restored.data->links&&disk->region==restored.data->region&&disk->regions==restored.data->regions);
    // バイト数が正常な破損もチェックサムで検出する。検査値を書き換えた不正接続も構造検証で拒否する。
    {
        std::ifstream in(user/"battle_navigation.bin",std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});in.close();
        bytes[36]^=1; // 最初のセルの最初の接続先を変更する。
        {std::ofstream out(user/"battle_navigation.bin",std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}
        assert(!Load(user,key,centers,width));
        for(int k=0;k<4;++k)bytes[36+k]=255; // 範囲外のセル番号にする。
        {std::ofstream out(user/"battle_navigation.bin",std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());}
        {std::ofstream out(user/"battle_navigation.json");out<<Metadata(key,centers.size(),NavigationCache::Hash(bytes));}
        assert(!Load(user,key,centers,width));
        assert(Save(user,key,*disk,width));
    }
    // 復元後も壁近傍・遠方・角・真正面の補正結果が完全に同じであることを確認する。
    BattleWallClickCache a,b;a.Attach(restored.data);b.Attach(disk);
    for(Point click:{Point{-4,57},Point{-100,67},Point{-10,50},Point{100,100}}){
        a.Prepare({8},click,20);b.Prepare({8},click,20);
        const auto x=a.Resolve({2.1f,50},click,20,canMove),y=b.Resolve({2.1f,50},click,20,canMove);
        assert(std::bit_cast<uint32_t>(x.x)==std::bit_cast<uint32_t>(y.x)&&std::bit_cast<uint32_t>(x.z)==std::bit_cast<uint32_t>(y.z));
    }
    assert(!Load(user,"{\"test\":999}",centers,width));
    auto different=centers;different[0].x+=.001f;assert(!Load(user,key,different,width));
    // チェックサムを更新しても、接続・領域が不正なら採用しない。
    auto invalid=*disk;invalid.links[0].push_back(0);assert(!Validate(invalid,centers,width));
    invalid=*disk;invalid.links[0].clear();assert(!Validate(invalid,centers,width));
    invalid=*disk;invalid.regions[0].pop_back();assert(!Validate(invalid,centers,width));
    invalid=*disk;invalid.region[0]=-1;assert(!Validate(invalid,centers,width));
    invalid=*disk;invalid.centers[0].x=std::numeric_limits<float>::infinity();assert(!Validate(invalid,centers,width));
    {std::ofstream out(user/"battle_navigation.bin",std::ios::binary|std::ios::trunc);out<<"broken";}
    memory.clear();order.clear();
    auto fallback=Acquire(key,centers,width,user,bundle,build);
    assert(fallback.source==Source::BundledFile&&builds==1);
    {std::ofstream out(bundle/"battle_navigation.json",std::ios::trunc);out<<"{}";}
    memory.clear();order.clear();
    auto regenerated=Acquire(key,centers,width,user,bundle,build);
    assert(regenerated.source==Source::Generated&&regenerated.saved&&builds==2);
    // 保存不能でも生成したメモリを使う。条件変更は別キーとして再生成する。
    const auto blocked=root/"blocked";{std::ofstream out(blocked);out<<"file";}
    auto unsaved=Acquire("{\"test\":2}",centers,width,blocked,bundle,build);
    assert(unsaved.source==Source::Generated&&unsaved.data&&!unsaved.saved&&builds==3);
    const auto alive=regenerated.data;
    for(int i=3;i<9;++i)Acquire("{\"test\":"+std::to_string(i)+"}",centers,width,blocked,bundle,build);
    assert(memory.size()==4&&alive&&Validate(*alive,centers,width));
    // このテスト自身が作成した既知のファイル・空ディレクトリだけを削除する。
    for(const auto& dir:{user,bundle}){for(const char* file:{"battle_navigation.json","battle_navigation.bin","battle_navigation.json.tmp","battle_navigation.bin.tmp"})std::filesystem::remove(dir/file);std::filesystem::remove(dir);}
    std::filesystem::remove(blocked);std::filesystem::remove(root);
    std::cout<<"PASS: memory lifetime, disk round-trip, identical goals, condition invalidation, corruption/bundle fallback, save failure, bounded sharing\n";
}
