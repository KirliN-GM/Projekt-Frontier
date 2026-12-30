#pragma once

#include "CoreMinimal.h"

// Each recipient has one career. The same match can settle once on each
// career, regardless of class changes or a retried end-of-match message.
namespace FrontierPersonalLoot
{
    enum class EClaim : uint8 { Granted, AlreadyClaimed, Ineligible, Failed };

    // Award against the selected class. Practice bypasses every loot roll,
    // even on profiles with archived pre-0.1.16 training chests.
    inline constexpr int32 PvPXP=50;
    inline constexpr int32 TrainingXP=PvPXP/2;
    inline constexpr int32 TrainingCredits=100;
    inline constexpr int32 TrainingScrap=2;
    inline constexpr int32 ArenaCount=30;
    constexpr bool ValidArena(int32 Map,int32 TeamSize)
    {
        return Map>=1 && Map<=ArenaCount && (TeamSize==1 || TeamSize==3 || TeamSize==5);
    }

    struct FGearDraw
    {
        bool Armor, Weapon;
        constexpr int32 Count() const { return int32(Armor)+int32(Weapon); }
    };

    // Rolls are percentiles 0..99. Grade, class affinity and modules are
    // different draws. Neither result can suppress or force the other.
    constexpr FGearDraw DrawGear(int32 ArmorRoll,int32 WeaponRoll)
    {
        return {ArmorRoll<90,WeaponRoll<90};
    }
#if WITH_DEV_AUTOMATION_TESTS
    // Tests can force all four outcomes without reseeding the game RNG.
    inline thread_local int32 ForcedGearMask=INDEX_NONE;
#endif
    inline FGearDraw RollGear()
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (ForcedGearMask!=INDEX_NONE) return DrawGear((ForcedGearMask&1)?89:90,(ForcedGearMask&2)?89:90);
#endif
        const int32 ArmorRoll=FMath::RandRange(0,99);
        const int32 WeaponRoll=FMath::RandRange(0,99);
        return DrawGear(ArmorRoll,WeaponRoll);
    }

    struct FExtraction
    {
        FString Match;
        int32 Role=INDEX_NONE, Map=0, Players=0;
        int32 XP=0, Credits=0, Supplies=0;
        int32 Objectives=0, Deaths=0;
        bool bEligible=false;
    };

    inline constexpr const TCHAR* PvPNames[]={
        TEXT("Argus"),TEXT("Citadel"),TEXT("Drift"),TEXT("Torque"),TEXT("Stride"),TEXT("Relay")
    };
    inline constexpr int32 PvPCount=UE_ARRAY_COUNT(PvPNames);
    // Keep the exclusive collection wearable at level one. Its paint and
    // identifier differ, not its combat power relative to equal rarity.
    inline constexpr int32 PvPGrade=1;
    inline constexpr int32 PvPPaint=5;
    static_assert(PvPCount==6);
    constexpr bool IsPvPIndex(int32 Index) { return Index>=0 && Index<PvPCount; }

    inline FString PvPChest(int32 Index,bool /*English*/)
    {
        if (!IsPvPIndex(Index)) return {};
        return FString::Printf(TEXT("PVP %02d · %s"),Index+1,PvPNames[Index]);
    }

    inline FString PvPItem(int32 Index,bool English)
    {
        if (!IsPvPIndex(Index)) return {};
        static const TCHAR* PL[]={TEXT("Hełm"),TEXT("Napierśnik"),TEXT("Buty"),TEXT("Rękawice"),TEXT("Spodnie"),TEXT("Plecak")};
        static const TCHAR* EN[]={TEXT("Helmet"),TEXT("Chestplate"),TEXT("Boots"),TEXT("Gloves"),TEXT("Leggings"),TEXT("Backpack")};
        return FString::Printf(TEXT("PVP · %s %s"),English?EN[Index]:PL[Index],PvPNames[Index]);
    }

    inline FString PvPId(int32 Index,int32 Weight)
    {
        if (!IsPvPIndex(Index) || Weight<0 || Weight>2) return {};
        return FString::Printf(TEXT("PVP-%s-%d"),PvPNames[Index],Weight);
    }
}
