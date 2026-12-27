#pragma once
#include "CoreMinimal.h"
#include "FrontierEncounterRules.h"

namespace FrontierCodex
{
    struct FGuideRecord
    {
        const TCHAR *PL,*English,*ToolPL,*ToolEN;
        int32 HP[16],Armor[16];
        struct FMove { const TCHAR *PL,*English; } Moves[6];
    };
    inline constexpr FGuideRecord Records[]={
#include "FrontierGuide.inl"
    };
    static_assert(UE_ARRAY_COUNT(Records)==FrontierEncounters::CatalogCount);
}
