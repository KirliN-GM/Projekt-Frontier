#pragma once
#include "FrontierMilestone.h"
namespace FrontierStash
{
struct FMagazines
{
    int Other=-1;
    bool Second=false;
    constexpr bool Switch(int& Ammo,bool Blocked)
    {
        if (Blocked || Other<0 || Ammo<=0) return false;
        int Previous=Other;
        Other=Ammo;
        Ammo=Previous;
        Second=!Second;
        return true;
    }
};
constexpr int Module = 9, Utility = 10, ArmorBase = 16;
constexpr int Levels[] = {1,1,7,15,25,35};
constexpr int ArmorWeights[] = {1,0,1,2,2,2};
// Both weapon mounts share a single category per role. Modules and armor
// remain shareable. Keep the old rule strictly for reading legacy saves.
constexpr int WeaponKinds[] = {2,1,0,7,5,3};
constexpr int RoleCount = sizeof(WeaponKinds)/sizeof(WeaponKinds[0]);
static_assert(sizeof(ArmorWeights)/sizeof(ArmorWeights[0])==RoleCount);
constexpr bool PlayableKind(int Kind)
{
    for (int Active : WeaponKinds) if (Kind==Active) return true;
    return false;
}
constexpr bool Fits(int Role,int Kind,int Weight=-1)
{
    if (Role<0 || Role>=RoleCount) return false;
    if (Weight>=0) return ArmorWeights[Role]==Weight;
    return Kind==Module || Kind==WeaponKinds[Role];
}
constexpr bool LegacyFits(int Role,int Kind,int Weight=-1)
{
    if (Weight>=0 || Role<3 || Role>=5 || Kind>=Module) return Fits(Role,Kind,Weight);
    return Kind==5 || (Role==4 && Kind==7);
}
constexpr int ChestPercent=100, FocusPercent=70;
constexpr bool Focused(int Roll) { return Roll>=0 && Roll<FocusPercent; }

// Piece counts are per set (grade), never across different sets. Health is
// an additive fraction of base health. Other fields are multiplicative.
struct FSetBonus
{
    float Health=0.f, Incoming=1.f, Damage=1.f, Cooldown=1.f;
};
constexpr FSetBonus SetBonus(int Role,int Count)
{
    if (Role<0 || Role>=RoleCount || Count<2 || Count>6) return {};
    const bool Support=Role==2 || Role==3;
    return {.05f, Count>=4?.95f:1.f, Count==6?(Support?1.06f:1.12f):1.f,
        Count==6 && Support?.88f:1.f};
}
// Unity LootRules.Tier, including threat accumulated from the defeated roster.
constexpr int Bonus(int Maximum, int Threat)
{
    return (Maximum * Threat + (12 + Threat)/2) / (12 + Threat);
}
// PvE extraction only. Floor the first two grades at rare on milestone
// missions, keeping each epic, legendary and mythic ticket unchanged.
constexpr int MissionGrade(int Map,int Grade)
{
    return FrontierMilestone::IsMap(Map) && Grade>=0 && Grade<2 ? 2 : Grade;
}
constexpr int Tier(int Roll, int Map, int /*Level*/, int Threat)
{
    if (Roll < 2500 - Bonus(1500,Threat)) return MissionGrade(Map,0);
    const int Weights[] = {0,0,1300,500,170,30};
    const int Increases[] = {0,0,1000,700,330,90};
    int Top = 10000;
    for (int G=5; G>=2; --G)
    {
        Top -= Weights[G] + Bonus(Increases[G],Threat);
        if (Roll >= Top) return G;
    }
    return MissionGrade(Map,1);
}
}
