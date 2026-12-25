#pragma once

#include "CoreMinimal.h"

// Each recipient has one career. The same match can settle once on each
// career, regardless of class changes or a retried end-of-match message.
namespace FrontierPersonalLoot
{
    enum class EClaim : uint8 { Granted, AlreadyClaimed, Ineligible, Failed };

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
