#include "../Source/Frontier/FrontierLoadoutRules.h"
#include "../Source/Frontier/FrontierArsenal.h"
#include "../Source/Frontier/FrontierTraining.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace FrontierStash;
    using namespace FrontierTraining;
    // Imported counts are cross-checked against Campaign.json by Profile.test.cjs.
    constexpr int Models[]={8,10,6,3,9,4,3,5,5,124,63};
    constexpr int Expected[]={140,144,142,139,138,137};
    int Added[9]={}, Originals[9]={}, Active=0, Total=0;
    for (const auto& Row : FrontierArsenal::Designs)
    {
        assert(Row.Kind>=0 && Row.Kind<9 && Row.Grade>=0 && Row.Grade<6);
        assert(Row.Id && Row.Id[0] && FrontierArsenal::Find(Row.Id)==&Row);
        Active+=PlayableKind(Row.Kind);
        ++Total;
        if (!Row.IsNew) { ++Originals[Row.Kind]; continue; }
        ++Added[Row.Kind];
        const auto& S=Row.Stats;
        assert(S.Capacity>0 && S.Damage>0 && S.Rate>0 && S.Range>0 && S.Reload>0);
        assert(S.Accuracy>0 && S.Accuracy<=100);
    }
    assert(!FrontierArsenal::Find(nullptr) && !FrontierArsenal::Find("Vekt") &&
        !FrontierArsenal::Find("Vektor2") && !FrontierArsenal::Find(""));
    assert(Total==89 && Active==60);
    static_assert(RoleCount==6 && Fits(5,3) && Fits(5,-1,2) && !Fits(5,-1,1) && !Fits(5,-1,0));
    static_assert(ChestPercent==100);
    int Focus=0;
    for (int Roll=0;Roll<100;++Roll) Focus+=Focused(Roll);
    assert(Focus==70 && !Focused(-1) && !Focused(100));
    for (int Kind=0;Kind<9;++Kind)
    {
        int Owners=0;
        for (int Role=0;Role<RoleCount;++Role) Owners+=Fits(Role,Kind);
        assert(Owners==int(Kind==2 || Kind==1 || Kind==0 || Kind==7 || Kind==5 || Kind==3));
        assert(Fits(5,Kind)==(Kind==3));
        assert(PlayableKind(Kind)==bool(Owners));
        assert(Originals[Kind]==Models[Kind] && Added[Kind]==4);
    }
    assert(LegacyFits(3,5) && LegacyFits(4,7) && !Fits(3,5) && !Fits(4,7));
    assert(Fits(3,7) && Fits(4,5) && !LegacyFits(3,7));
    for (int Role=-1;Role<=RoleCount;++Role)
    for (int N=-1;N<=7;++N)
    {
        const auto B=SetBonus(Role,N);
        const bool ValidCount=Role>=0 && Role<RoleCount && N>=2 && N<=6;
        const bool Support=Role==2 || Role==3;
        assert(B.Health==(ValidCount?.05f:0.f));
        assert(B.Incoming==(ValidCount && N>=4?.95f:1.f));
        assert(B.Damage==(ValidCount && N==6?(Support?1.06f:1.12f):1.f));
        assert(B.Cooldown==(ValidCount && N==6 && Support?.88f:1.f));
    }
    int Decisions=0;
    for (int Role=0;Role<RoleCount;++Role)
    for (int Grade=0;Grade<6;++Grade)
    {
        int Allowed=0;
        for (int Kind=0;Kind<11;++Kind)
        {
            const int Count=Models[Kind]+(Kind<9?Added[Kind]:0);
            if (Fits(Role,Kind)) Allowed+=Count;
            Decisions+=Count;
        }
        for (int Weight=0;Weight<3;++Weight)
        {
            if (Fits(Role,-1,Weight)) Allowed+=6;
            Decisions+=6;
        }
        assert(Allowed==Expected[Role]);
        assert(!Fits(-1,Module) && !Fits(RoleCount,Module) && !Fits(Role,Utility));
    }
    assert(Decisions==10584);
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
    std::printf("Loadout %d models, %d playable, %d combinations, 16000000 loot rolls, %d legal upgrades\n",
        Total,Active,Decisions,Transitions);
}
