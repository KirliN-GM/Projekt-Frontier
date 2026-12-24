#pragma once

#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FrontierMobile
{
    // The test switch exercises the same UI path on a desktop development build.
    inline bool Enabled()
    {
#if PLATFORM_ANDROID
        return true;
#elif WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING
        static const bool bEmulate = FParse::Param(FCommandLine::Get(),TEXT("FrontierMobileQA"));
        return bEmulate;
#else
        return false;
#endif
    }

    inline int32 RenderPercent(int32 Quality)
    {
        static constexpr int32 Desktop[] = {65, 72, 80, 94};
        static constexpr int32 Mobile[] = {58, 66, 74, 85};
        const int32 Index = FMath::Clamp(Quality, 0, 3);
        return Enabled() ? Mobile[Index] : Desktop[Index];
    }

    constexpr double DeckGraceSeconds = 4.;
    constexpr int32 IdleFPS = 30;

    // The limit belongs exclusively to an untouched, full-screen menu. Never
    // lower the saved preference or the update rate of a live encounter.
    constexpr bool LimitDeck(int32 Selected, bool FullMenu, bool Active,
                             double Now, double AwakeUntil, double SinceInteraction)
    {
        return FullMenu && Selected>IdleFPS && !Active &&
            Now>=AwakeUntil && SinceInteraction>=DeckGraceSeconds;
    }

    namespace Guide
    {
        constexpr int32 Columns=6, Rows=7, Side=256, Width=Columns*Side;
        constexpr int32 StripBytes=4*Width*Side;
        constexpr int32 AtlasBytes=StripBytes*Rows;
        constexpr int32 SourceRow(int32 Entry,bool Mobile) { return Mobile?Entry/Columns:0; }
        constexpr int32 Height(bool Mobile) { return Mobile?Side:Rows*Side; }
        constexpr int32 Offset(int32 Entry,bool Mobile) { return SourceRow(Entry,Mobile)*StripBytes; }
    }
}
