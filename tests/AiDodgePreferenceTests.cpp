/** @file
 * @brief （概要）Q回避の左方向優先が、壁・陣地・被弾リスクの評価を逆転させないことをゲームなしで検証する。
 */
#include "../gameplay/ai/AiDodgePreference.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <limits>

int main(){
    using AiDodgePreference::Candidate;
    using AiDodgePreference::Select;
    std::array<Candidate,2> choices{{{10,0,0,false,-1},{10,0,0,false,1}}};
    assert(Select(choices.data(),choices.size())==1);
    std::reverse(choices.begin(),choices.end());
    assert(Select(choices.data(),choices.size())==0);
    choices={{{10,0,0,false,-1},{10.5f,0,0,false,1}}};
    assert(Select(choices.data(),choices.size())==1);
    choices[1].cost=11.1f;assert(Select(choices.data(),choices.size())==0);
    choices[1].cost=10.5f;
    choices[1].qPenetration=.0001f;assert(Select(choices.data(),choices.size())==0);
    choices[0].qPenetration=.1f;assert(Select(choices.data(),choices.size())==0);
    choices[0].qPenetration=choices[1].qPenetration=0;
    choices[1].territoryDepth=1;assert(Select(choices.data(),choices.size())==0);
    choices[0].territoryDepth=1;choices[1].territoryDepth=2;assert(Select(choices.data(),choices.size())==0);
    choices[1].territoryDepth=0;choices[1].nearWall=true;assert(Select(choices.data(),choices.size())==0);
    choices[1].nearWall=false;assert(Select(choices.data(),choices.size())==1);
    /** @details （詳細）許容差を前回選択候補から積み上げず、常に最小コストから比較する。 */
    std::array<Candidate,3> chain{{{10,0,0,false,-1},{10.8f,0,0,false,.5f},{11.6f,0,0,false,1}}};
    assert(Select(chain.data(),chain.size())==1);
    std::reverse(chain.begin(),chain.end());assert(Select(chain.data(),chain.size())==1);
    assert(Select(nullptr,0)==0);
    choices[0].cost=choices[1].cost=std::numeric_limits<float>::infinity();
    assert(Select(choices.data(),choices.size())==choices.size());
    choices[0]={0,0,0,false,0};choices[1]={2,0,0,false,1};
    assert(Select(choices.data(),choices.size())==0);
    std::cout<<"PASS: camera-left preference, order-independent cost limit, unchanged unsafe-Q choice, territory depth, wall clearance, stationary/empty/invalid candidates\n";
}
