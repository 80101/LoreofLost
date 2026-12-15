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
    Growth adjusted;adjusted.Configure(5,10);adjusted.Reset(true);
    adjusted.Advance(2);adjusted.Configure(4,10);
    assert(adjusted.remaining==2 && adjusted.generation==0);
    adjusted.Configure(1,10);assert(adjusted.Ready() && adjusted.generation==1);
    adjusted.Configure(50,3);assert(adjusted.Ready() && adjusted.generation==1);
    assert(adjusted.TryHarvest(1) && adjusted.remaining==3);
    adjusted.Advance(1);adjusted.Configure(50,4);assert(adjusted.remaining==3);
    adjusted.Reset(true);assert(adjusted.remaining==50);
    adjusted.Configure(NAN,INFINITY);assert(adjusted.initialSeconds==8 && adjusted.regrowSeconds==18);
    adjusted.Configure(.01f,999);assert(adjusted.initialSeconds==.1f && adjusted.regrowSeconds==120);
    adjusted.Reset(true);assert(adjusted.OpenFraction()==0);
    adjusted.Advance(.1f);assert(adjusted.Ready() && adjusted.OpenFraction()==1);
    Growth timing;timing.Reset(true);timing.Advance(8.25f);
    assert(timing.Ready() && timing.readyAge==.25f);
    timing.Advance(.5f);assert(timing.readyAge==.75f && timing.generation==1);
    assert(timing.TryHarvest(1) && timing.readyAge==0);
    timing.Reset(false);timing.Advance(100);assert(timing.readyAge==0);
    BloomAppearance invalid;invalid.scale=NAN;invalid.height=999;invalid.burstSeconds=-1;invalid.pollen=INFINITY;
    const auto valid=invalid.Validated();
    assert(valid.scale==1 && valid.height==120 && valid.burstSeconds==.1f && valid.pollen==.65f);
    assert(HealedHP(400,500)==450);
    assert(HealedHP(490,500)==500);
    assert(HealedHP(500,500)==500);
    assert(HealedHP(0,500)==0);
    std::cout<<"PASS: 60/120/144fps growth, opening, regrowth, first arrival, stale generation, disabled practice and HP cap\n";
}
