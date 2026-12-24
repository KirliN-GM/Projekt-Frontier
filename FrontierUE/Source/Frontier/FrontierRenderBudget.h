#pragma once
#include "CoreMinimal.h"

namespace FrontierMobile
{
    // Keep the 2D layer native. Only the 3D scene may dip below the preset.
    constexpr int32 ScaleFloor(int32 Ceiling)
    {
        return FMath::Max(45,Ceiling*3/4);
    }

    struct FRenderBudget
    {
        int32 Ceiling=0, Current=0;
        double Elapsed=0, Grace=1.;
        int32 Samples=0, Slow=0, Headroom=0;

        void Reset(int32 Max)
        {
            Ceiling=Current=Max;
            ClearWindow();
            Grace=1.;
        }
        void ClearWindow()
        {
            Elapsed=0;
            Samples=Slow=Headroom=0;
        }

        // Use actual frame time, not gameplay delta (time dilation) or a capped FPS average.
        // Persistent misses drop by 4 pp. Recover by 2 pp only after four stable windows.
        bool Sample(double Dt,int32 Target)
        {
            if (!FMath::IsFinite(Dt) || Dt<=0. || Dt>.25 || Target<=0)
            {
                ClearWindow();
                Grace=1.;
                return false;
            }
            if (Grace>0.) { Grace-=Dt; return false; }
            const double Ratio=Dt*Target;
            Elapsed+=Dt;
            ++Samples;
            if (Ratio>1.12) ++Slow;
            if (Elapsed<.75 || Samples<6) return false;
            const double Cost=Elapsed*Target/Samples;
            const bool UnderLoad=Cost>1.10 && Slow*4>=Samples;
            const bool Stable=Cost<=1.035 && Slow*10<=Samples;
            Headroom=Stable?Headroom+1:0;
            Elapsed=0;
            Samples=Slow=0;
            const int32 Previous=Current;
            if (UnderLoad) Current=FMath::Max(ScaleFloor(Ceiling),Current-4);
            else if (Headroom>=4) {Current=FMath::Min(Ceiling,Current+2);Headroom=0;}
            if (Current!=Previous) Grace=.35;
            return Current!=Previous;
        }
    };
}
