#pragma once

#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Game-thread samples. Collect after presentation in the same engine frame.
// UploadBytes estimates the CPU staging payload, not measured GPU bandwidth.
namespace FrontierCreatureMetrics
{
    struct FFrame
    {
        int32 Draws=0, VisibleDetail=0, Created=0, Skinned=0, Skipped=0;
        int32 DetailSkins=0, Vertices=0, Triangles=0, DeathSkins=0, Pending=0, Cached=0;
        int64 UploadBytes=0, SkinBytes=0;
        double SkinMs=0, DecodeMs=0;
    };

    inline bool Recording()
    {
#if WITH_DEV_AUTOMATION_TESTS
        static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("FrontierPerfQA"));
        return Enabled;
#else
        return false;
#endif
    }

    inline bool Baseline()
    {
#if WITH_DEV_AUTOMATION_TESTS
        static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("FrontierPerfBaseline"));
        return Enabled;
#else
        return false;
#endif
    }

    inline FFrame& Current()
    {
        check(IsInGameThread());
        static uint64 FrameNumber=0;
        static FFrame Result;
        if(FrameNumber!=GFrameCounter) { FrameNumber=GFrameCounter; Result=FFrame{}; }
        return Result;
    }

    void CountDetail(FFrame& Result);

    inline FFrame Collect()
    {
        if(!Recording()) return {};
        FFrame Result=Current();
        CountDetail(Result);
        return Result;
    }
}
