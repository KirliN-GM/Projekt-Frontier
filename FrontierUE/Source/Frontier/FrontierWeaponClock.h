#pragma once

#include "FrontierArsenal.h"
#include "FrontierLoadoutRules.h"

struct FFrontierClass;

// Only the simulation owns these timers. No ticks, hits, magazines, weapon
// statistics or target ids are accepted from an input producer.
namespace FrontierWeaponClock
{
    inline bool Permitted(int Role, int ClassId, const char* Weapon)
    {
        if (Role<0 || Role>=FrontierStash::RoleCount || Role!=ClassId) return false;
        const auto* Design=FrontierArsenal::Find(Weapon);
        return Design && Design->Kind==FrontierStash::WeaponKinds[Role];
    }

    // Broad bounds include talents, fittings, modules and active powers.
    // Exact values must still match the approved loadout.
    constexpr bool Timing(int Capacity, float Rate, float ReloadTime)
    {
        return Capacity>0 && Capacity<=1024 && Rate>=.1f && Rate<=128.f &&
            ReloadTime>=.05f && ReloadTime<=60.f;
    }

    constexpr bool Magazine(int Capacity, int Ammo, float Delay, float Loading)
    {
        return Ammo>=0 && Ammo<=Capacity && (Ammo>0 || Loading>0) &&
            Delay>=0.f && Delay<=60.f && Loading>=0.f && Loading<=60.f;
    }

    // Empty magazines already enter the automatic reload on the last shot.
    constexpr bool CanReload(int Capacity,int Ammo,float Loading)
    {
        return Capacity>0 && Capacity<=1024 && Ammo>0 && Ammo<Capacity && Loading==0.f;
    }

    inline bool StartReload(int Capacity,int Ammo,float Duration,float& Loading)
    {
        if (!CanReload(Capacity,Ammo,Loading) || !(Duration>=.05f && Duration<=60.f)) return false;
        Loading=Duration;
        return true;
    }

    bool Valid(int Role, const FFrontierClass& Kit);
    bool Matches(const FFrontierClass& Kit, const FFrontierClass& Approved);

    // Consume a half-open interval [now,now+dt). Reload starts on the last
    // round and can complete between frame boundaries. Carry the remaining
    // fraction into the next shot, but never bank any idle time. Snap only at
    // a frame boundary to absorb float countdown error (50 microseconds).
    // Ready rechecks a moving target per shot, before spending a cartridge.
    // Dispatch may end combat mid-frame, e.g. by detonating nearby fuel.
    template<typename TReady,typename TDispatch>
    int Advance(float Seconds,int Capacity,float Rate,float ReloadTime,bool Held,
                int& Ammo,float& Delay,float& Loading,TReady Ready,TDispatch Dispatch)
    {
        if (!(Seconds>0.f && Seconds<=.5f) || !Timing(Capacity,Rate,ReloadTime) ||
            !Magazine(Capacity,Ammo,Delay,Loading)) return 0;
        constexpr double Tolerance=.00005;
        int Count=0;
        double Budget=Seconds;
        for (;;)
        {
            const double Wait=Delay>Loading ? Delay : Loading;
            if (Loading>0.f && Loading<=Budget+Tolerance) Ammo=Capacity;
            Delay=Delay>Budget+Tolerance ? float(Delay-Budget) : 0.f;
            Loading=Loading>Budget+Tolerance ? float(Loading-Budget) : 0.f;
            if (!Held || (Wait>0. && Wait>=Budget-Tolerance) || !Ready()) return Count;
            Budget-=Wait;
            ++Count;
            Delay=1.f/Rate; // Even an instant ability refill respects this interval.
            if (--Ammo==0) Loading=ReloadTime>Delay ? ReloadTime : Delay;
            if (!Dispatch()) return Count;
        }
    }
}
