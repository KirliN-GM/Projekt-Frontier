#pragma once

#include "CoreMinimal.h"

namespace FrontierUnity
{
    constexpr int32 MaxBytes = 2 * 1024 * 1024;
    constexpr int32 MaxItems = 16384;
    constexpr int32 SpeciesCount = 26;
    // Frozen export schema. Unity stores inactive loadouts in groups of five bits.
    constexpr int32 ExportClassCount = 5;

    struct FTrack
    {
        int32 Level = 1, Experience = 0, Talents = 0;
        int32 ActiveBuild = 0;
    };

    struct FItem
    {
        FString Id;
        int32 ArmorType = -1, Weight = 0, Grade = 0, Stars = 0;
        int32 MainMask = 0, SideMask = 0, ModuleMask = 0;
        int32 ParkedMain = 0, ParkedSide = 0;
        int32 Rank = 0, Fitting = 0, Livery = 0;
        bool bFavorite = false, bPending = false;
    };

    struct FSnapshot
    {
        TArray<FTrack> Classes;
        TArray<FItem> Items;
        TArray<int32> Materials;
        // Missing in legacy documents. Otherwise one entry per Unity species: 0 unknown, kills + 1 seen.
        TArray<int32> Encounters;
        int32 Credits = 0, Premium = 0, Role = 0, EdenModule = 0, Fragments = 0;
        int32 View = 0, Avatar = 0, LastLanding = 1;
        // Quality is the menu index, not Unity's historical encoded value. -1 keeps the UE default.
        int32 Quality = -1, Volume = 100;
        int32 InboxRead = 0, InboxDeleted = 0, NoticesRead = 0;
        FString Nick;
        bool bMusicMuted = false, bVoicesMuted = false, bMeter = false;
        bool bSwap = false, bEnglish = false, bEffectsMuted = false;
    };

    // Parse in memory. The caller owns the snapshot and decides whether to persist it.
    // On failure Out stays untouched. Items preserve order, including identical copies.
    bool Read(const FString& Json, FSnapshot& Out);
}
