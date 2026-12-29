#pragma once
#include <cstdint>

// Loot schema v6. Keep these pools, their order, ranges and draw sequence stable
// for v6 copies. A future rebalance that changes the roll needs its own schema.
namespace FrontierAffixes
{
enum EStat
{
    DamagePct, FireRatePct, RangePct, RangeMetres, MagazinePct, Rounds, ReloadPct, ReloadMs,
    HealthPct, HealthFlat, DefencePct, SpeedPct, SpeedCm, DurationPct, DurationMs,
    ReusePct, ReuseMs, EquipmentChance, SalvageChance, FocusChance, CreditsPct, CreditsFlat,
    StatCount
};
struct FBand { int Low,High,Step; };
constexpr FBand Bands[]={
    {3,6,1}, {2,5,1}, {4,8,1}, {1,2,1}, {5,10,1}, {1,2,1}, {4,8,1}, {50,100,10},
    {1,3,1}, {2,4,1}, {1,2,1}, {1,2,1}, {4,8,1}, {2,4,1}, {100,200,20},
    {1,3,1}, {150,300,30}, {1,2,1}, {2,4,1}, {2,4,1}, {2,4,1}, {10,25,5}
};
static_assert(sizeof(Bands)/sizeof(*Bands)==StatCount);
// One effect per family per item, e.g. +metres and +% range are alternatives.
struct FFamily { EStat A,B; };
constexpr FFamily Families[]={
    {DamagePct,DamagePct}, {FireRatePct,FireRatePct}, {RangePct,RangeMetres},
    {MagazinePct,Rounds}, {ReloadPct,ReloadMs},
    {HealthPct,HealthFlat}, {DefencePct,DefencePct}, {SpeedPct,SpeedCm},
    {DurationPct,DurationMs}, {ReusePct,ReuseMs}, {EquipmentChance,EquipmentChance},
    {SalvageChance,SalvageChance}, {FocusChance,FocusChance}, {CreditsPct,CreditsFlat}
};
constexpr int WeaponFamilies=5, FamilyCount=sizeof(Families)/sizeof(*Families);
static_assert(WeaponFamilies>=4 && FamilyCount-WeaponFamilies>=4);

constexpr int Count(int Grade) { return Grade>=2 && Grade<=5 ? Grade-1 : 0; }
constexpr int MapPct(int Map) { return Map>1 ? 2*(Map-1) : 0; }
constexpr float Scale(int Map) { return 1.f+.01f*MapPct(Map); }

struct FBonus { EStat Stat; int Value; };
struct FRoll
{
    int Num=0;
    FBonus Entries[4]{};
};

constexpr FRoll Roll(int Grade,bool Armor,uint32_t Seed)
{
    FRoll Result;
    if (!Seed || !Count(Grade)) return Result;
    // The local stream never advances the game's RNG on equip, reload or preview.
    const auto Next=[&Seed](int Bound)
    {
        Seed ^= Seed<<13;
        Seed ^= Seed>>17;
        Seed ^= Seed<<5;
        return int((uint64_t(Seed)*uint32_t(Bound))>>32);
    };
    // No repeats. Keep a weapon's effects exclusive to its own magazine
    // and firing loop. Swapping guns must never change HP, abilities or loot.
    const int First=Armor ? WeaponFamilies : 0;
    const int Size=Armor ? FamilyCount-First : WeaponFamilies;
    int Pool[FamilyCount]{};
    for (int I=0;I<Size;++I) Pool[I]=First+I;
    Result.Num=Count(Grade);
    for (int I=0;I<Result.Num;++I)
    {
        const int Pick=Next(Size-I);
        const auto& Family=Families[Pool[Pick]];
        const EStat Stat=Next(2) ? Family.A : Family.B;
        Pool[Pick]=Pool[Size-I-1];
        const auto& Band=Bands[Stat];
        Result.Entries[I]={Stat,Band.Low+Band.Step*Next(1+(Band.High-Band.Low)/Band.Step)};
    }
    return Result;
}

struct FTotals
{
    int Points[StatCount]{};

    constexpr void Add(const FRoll& Draw)
    {
        for (int I=0;I<Draw.Num;++I)
        {
            const auto& B=Draw.Entries[I];
            Points[B.Stat]+=B.Value;
        }
    }

    // Percentages within one stat add together. Flat modifiers apply last.
    // These are multiplied into the class kit after its upgrades and set bonuses.
    template<typename TKit>
    void Apply(TKit& Kit) const
    {
        Kit.Hit*=1.f+.01f*Points[DamagePct];
        Kit.Rate*=1.f+.01f*Points[FireRatePct];
        Kit.Range=Kit.Range*(1.f+.01f*Points[RangePct])+Points[RangeMetres];
        Kit.Capacity+=(Kit.Capacity*Points[MagazinePct]+99)/100+Points[Rounds];
        if (Points[ReloadPct] || Points[ReloadMs])
        {
            const float Seconds=Kit.Reload*(1.f-.01f*Points[ReloadPct])-.001f*Points[ReloadMs];
            Kit.Reload=Seconds<.05f ? .05f : Seconds;
        }
        Kit.HP=Kit.HP*(1.f+.01f*Points[HealthPct])+Points[HealthFlat];
        if (Points[DefencePct]) Kit.Armor+=(100.f-Kit.Armor)*(.01f*Points[DefencePct]);
        Kit.Speed=Kit.Speed*(1.f+.01f*Points[SpeedPct])+.01f*Points[SpeedCm];
        Kit.Duration=Kit.Duration*(1.f+.01f*Points[DurationPct])+.001f*Points[DurationMs];
        if (Points[ReusePct] || Points[ReuseMs])
        {
            const float Seconds=Kit.Cooldown*(1.f-.01f*Points[ReusePct])-.001f*Points[ReuseMs];
            Kit.Cooldown=Seconds<.1f ? .1f : Seconds;
        }
    }

    constexpr int ChestCredits(int Amount) const
    {
        return Amount+(Amount*Points[CreditsPct]+50)/100+Points[CreditsFlat];
    }
};
}
