#pragma once
#include "CoreMinimal.h"
namespace FrontierTitanRush
{
    // HeavyPilot.Advance and PilotTalents.Rush. All world distances below are centimetres.
    constexpr float Seconds=.41f, Shock=.22f;
    constexpr double Travel(double Age)
    {
        const double T=Age<=0?0:Age>=Seconds?1:Age/Seconds;
        return 1000.*T*(1.25-.25*T);
    }
    constexpr float Damage(int32 Talents) { return 90.f*(1.f+.12f*((Talents>>4)&3)); }
    constexpr double Push(double T) { return T*(2.-T); }
    static_assert(Travel(0.)==0. && Travel(Seconds)==1000. && Travel(Seconds*.5)==562.5);
    static_assert(Damage(0)==90 && Damage(3<<4)>122.39f && Damage(3<<4)<122.41f && Damage(63)==Damage(3<<4));
}
