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
}
