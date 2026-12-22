#include "../Source/Frontier/FrontierLoadoutRules.h"
#include "../Source/Frontier/FrontierTraining.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace FrontierStash;
    using namespace FrontierTraining;
    // Counts cross-checked against the campaign JSON in Profile.test.cjs.
    constexpr int Models[]={8,10,6,3,9,4,3,5,5,124,63};
    constexpr int Expected[]={136,140,138,134,139};
    int Decisions=0;
    for (int Role=0;Role<5;++Role)
    for (int Grade=0;Grade<6;++Grade)
    {
        int Allowed=0;
        for (int Kind=0;Kind<11;++Kind)
        {
            if (Fits(Role,Kind)) Allowed+=Models[Kind];
            Decisions+=Models[Kind];
        }
        for (int Weight=0;Weight<3;++Weight)
        {
            if (Fits(Role,-1,Weight)) Allowed+=6;
            Decisions+=6;
        }
        assert(Allowed==Expected[Role]);
        assert(!Fits(-1,Module) && !Fits(5,Module) && !Fits(Role,Utility));
    }
    assert(Decisions==7740);
    for (int Primary=1;Primary<=150;++Primary)
    for (int Side=1;Side<=150;++Side)
    {
        FMagazines Pair;
        int Bullets=Primary;
        assert(!Pair.Switch(Bullets,false) && Bullets==Primary);
        Pair.Other=Side;
        assert(!Pair.Switch(Bullets,true) && Bullets==Primary && Pair.Other==Side);
        assert(Pair.Switch(Bullets,false) && Bullets==Side && Pair.Second);
        if (Side>1) --Bullets;
        assert(Pair.Switch(Bullets,false) && Bullets==Primary && !Pair.Second);
        assert(Pair.Other==Side-int(Side>1));
        Bullets=0;
        assert(!Pair.Switch(Bullets,false));
    }
    int Counts[6]={};
    for (int Map=1;Map<=16;++Map)
    for (int Lv=1;Lv<=100;++Lv)
    for (int Roll=0;Roll<10000;++Roll)
    {
        const int Gear=Tier(Roll,Map,Lv,8);
        assert(Gear>=0 && Gear<5 && Levels[Gear]<=Lv);
        assert(Map>=4 || Gear==1);
        assert((Map>=7 || Gear<2) && (Map>=10 || Gear<3) && (Map>=13 || Gear<4));
        if (Map==16 && Lv==100) ++Counts[Gear];
    }
    assert(Counts[0]==1900 && Counts[1]==5318 && Counts[2]==1700 && Counts[3]==780 && Counts[4]==302);
    int Transitions=0;
    for (int Lv=1;Lv<=100;++Lv)
    for (int Build=0;Build<=4095;++Build)
    {
        if (!Valid(Lv,Build)) continue;
        assert(Free(Lv,Build)>=0 && Free(Lv,Build)<=12);
        assert(!CanLearn(Lv,Build,-1) && !CanLearn(Lv,Build,6));
        for (int Slot=0;Slot<6;++Slot)
        {
            const bool Legal=Free(Lv,Build)>0 && Rank(Build,Slot)<3 && Lv>=LevelFor(Slot)
                && (!(Slot%3) || Rank(Build,Slot-1)>=2);
            assert(CanLearn(Lv,Build,Slot)==Legal);
            if (!Legal) continue;
            const int After=Build+(1<<(2*Slot));
            assert(Valid(Lv,After) && Rank(After,Slot)==Rank(Build,Slot)+1);
            assert(Free(Lv,After)==Free(Lv,Build)-1);
            ++Transitions;
        }
    }
    std::printf("Loadout %d combinations, 16000000 loot rolls, %d legal upgrades\n",Decisions,Transitions);
}
