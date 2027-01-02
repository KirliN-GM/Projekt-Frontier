#pragma once

#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Scalability.h"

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

    // Device input and presentation quality are independent. High and Ultra
    // use full assemblies even on a phone. Keep the two reduced tiers explicit.
    inline bool ArtDetail()
    {
        return !Enabled() || Scalability::GetQualityLevels().ViewDistanceQuality>=2;
    }

    // Persist the selected quality and frame limit independently. The saver
    // caps them only at the point where graphics settings are applied.
    constexpr int32 BatteryOff=0, BatteryAuto=1, BatterySaver=2;
    constexpr double DeckGraceSeconds = 4.;
    constexpr int32 IdleFPS = 30;

    constexpr int32 ActiveFPS(int32 Selected, int32 Mode)
    {
        return Mode==BatterySaver && Selected>30 ? 30 : Selected;
    }

    // Auto is mobile-only. A laptop user can explicitly opt into Saver.
    constexpr int32 MenuFPS(int32 Selected, int32 Mode, bool Mobile=Enabled())
    {
        if (Mode==BatterySaver) return Selected>20?20:Selected;
        if (Mode==BatteryAuto && Mobile && Selected>IdleFPS) return IdleFPS;
        return Selected;
    }

    inline int32 RenderPercent(int32 Quality, int32 Mode, bool Mobile=Enabled())
    {
        static constexpr int32 Desktop[] = {65, 76, 96, 100};
        static constexpr int32 Handheld[] = {58, 70, 94, 100};
        static constexpr int32 HandheldSaver[] = {52, 58, 64, 70};
        const int32 Index = FMath::Clamp(Quality, 0, 3);
        static constexpr int32 DesktopSaver[] = {58, 66, 74, 85};
        if (Mode==BatterySaver) return Mobile?HandheldSaver[Index]:DesktopSaver[Index];
        return Mobile ? Handheld[Index] : Desktop[Index];
    }

    // The additional idle limit belongs exclusively to an untouched full-screen
    // menu. Live encounters always keep the active limit for the selected mode.
    constexpr bool LimitDeck(int32 Selected, bool FullMenu, bool Active,
                             double Now, double AwakeUntil, double SinceInteraction,
                             int32 MenuLimit=IdleFPS)
    {
        return FullMenu && Selected>MenuLimit && !Active &&
            Now>=AwakeUntil && SinceInteraction>=DeckGraceSeconds;
    }

    namespace Guide
    {
        constexpr int32 Columns=6, Rows=8, Side=256, Width=Columns*Side;
        constexpr int32 StripBytes=4*Width*Side;
        constexpr int32 AtlasBytes=StripBytes*Rows;
        constexpr int32 SourceRow(int32 Entry,bool Mobile) { return Mobile?Entry/Columns:0; }
        constexpr int32 Height(bool Mobile) { return Mobile?Side:Rows*Side; }
        constexpr int32 Offset(int32 Entry,bool Mobile) { return SourceRow(Entry,Mobile)*StripBytes; }
    }
}
