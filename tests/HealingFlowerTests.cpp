/** @file
 * @brief （概要）回復花のFPS非依存成長、先着・世代・最大HPの規則を検証する。
 */
#include "../gameplay/environment/HealingFlowerRules.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace HealingFlowerRules;
    for(int fps:{60,120,144})
    {
        Growth flower;flower.Reset(true);
        assert(!flower.Ready() && flower.OpenFraction()==0);
        assert(!flower.TryHarvest(0));
        for(int i=0;i<6*fps;++i)flower.Advance(1.f/fps);
        assert(flower.OpenFraction()<.001f);
        for(int i=0;i<fps;++i)flower.Advance(1.f/fps);
        assert(std::abs(flower.OpenFraction()-.5f)<.001f);
        for(int i=0;i<fps+1;++i)flower.Advance(1.f/fps);
        assert(flower.Ready() && flower.generation==1 && flower.OpenFraction()==1);
        flower.Advance(1);assert(flower.generation==1);
        assert(!flower.TryHarvest(0));assert(flower.TryHarvest(1));assert(!flower.TryHarvest(1));
        assert(!flower.Ready() && flower.OpenFraction()==0);
        for(int i=0;i<18*fps+1;++i)flower.Advance(1.f/fps);
        assert(flower.Ready() && flower.generation==2);
        assert(!flower.TryHarvest(1));assert(flower.TryHarvest(2));
        const float remaining=flower.remaining;
        flower.Advance(0);flower.Advance(-1);flower.Advance(NAN);
        assert(flower.remaining==remaining);
        flower.Reset(false);flower.Advance(100);
        assert(!flower.Ready() && !flower.TryHarvest(0) && flower.OpenFraction()==0);
    }
    assert(HealedHP(400,500)==450);
    assert(HealedHP(490,500)==500);
    assert(HealedHP(500,500)==500);
    assert(HealedHP(0,500)==0);
    std::cout<<"PASS: 60/120/144fps growth, opening, regrowth, first arrival, stale generation, disabled practice and HP cap\n";
}
