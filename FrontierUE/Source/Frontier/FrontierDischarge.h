#pragma once

#include "FrontierArsenal.h"
#include "FrontierLoadoutRules.h"
#include "FrontierReaction.h"
#include <cmath>

// World cosmetics use the accepted trigger counter, never the number of pellets.
// Everything here runs in centimetres and seconds and never samples gameplay RNG.
namespace FrontierDischarge
{
    // A hit scan is a timing rule, independent of how ammunition looks.
    // In particular, heavy guns and shotguns are instant but never draw rays.
    enum class EPayload : unsigned char { Bullet, Buckshot, Rocket, Laser, Plasma };
    struct FProfile
    {
        float Flash, Radius, Length, Width, Peak;
        bool Eject;
        EPayload Ammo;
        constexpr bool VisiblePath() const
        {
            return Ammo==EPayload::Laser || Ammo==EPayload::Rocket || Ammo==EPayload::Plasma;
        }
        constexpr bool Cold() const { return Ammo==EPayload::Laser || Ammo==EPayload::Plasma; }
        constexpr float FlashLife() const
        {
            return Cold()?.067f:Ammo==EPayload::Buckshot?.061f:.044f;
        }
    };

    constexpr FProfile ForKind(int Kind)
    {
        constexpr FProfile Specs[]={
            {12.f,4.2f,2.4f,1.03f,.34f,true,EPayload::Bullet},    // SMG
            {21.f,5.8f,5.1f,1.12f,.21f,true,EPayload::Bullet},    // assault rifle
            {29.f,6.4f,6.7f,1.35f,.18f,true,EPayload::Bullet},    // precision rifle
            {24.f,10.f,7.1f,2.04f,.25f,true,EPayload::Buckshot},
            {10.f,3.8f,2.1f,.97f,.21f,true,EPayload::Bullet},     // pistol
            {25.f,7.6f,5.7f,1.38f,.22f,true,EPayload::Bullet},    // rotating barrels
            {21.f,9.f,0.f,0.f,.21f,false,EPayload::Rocket},
            {8.f,3.6f,0.f,0.f,.29f,false,EPayload::Laser},
            {13.f,7.f,0.f,0.f,.29f,false,EPayload::Plasma}
        };
        return Specs[Kind>=0 && Kind<int(sizeof(Specs)/sizeof(Specs[0])) ? Kind:1];
    }

    constexpr FProfile Gear(int Role)
    {
        return ForKind(FrontierStash::WeaponKinds[Role>=0 && Role<FrontierStash::RoleCount ? Role:1]);
    }

    constexpr FProfile ForWeapon(const char* Id,int Role)
    {
        const auto* Weapon=FrontierArsenal::Find(Id);
        return Weapon ? ForKind(Weapon->Kind):Gear(Role);
    }

    // The pool updates both local and linked views from the selected quality.
    // Only the two lower handheld presets use the smaller effects batches.
    constexpr bool ReducedEffects(int Detail,bool Handheld)
    {
        return Handheld && FrontierReaction::Quality(Detail)<2;
    }

    constexpr int CaseLimit(int Detail,bool Mobile)
    {
        return Mobile ? 3+FrontierReaction::Quality(Detail) : 6+4*FrontierReaction::Quality(Detail);
    }

    constexpr int CloudLimit(int Detail,bool Mobile)
    {
        return Mobile ? 2+FrontierReaction::Quality(Detail) : 4+2*FrontierReaction::Quality(Detail);
    }

    struct FTriggers
    {
        int Rounds=0;
        bool On=false;
        int Fire(int Counter)
        {
            const int Delta=Counter-Rounds;
            Rounds=Counter;
            return Delta<0 ? 0 : Delta>6 ? 6 : Delta;
        }
        bool Activate(bool Enabled)
        {
            const bool Rise=Enabled && !On;
            On=Enabled;
            return Rise;
        }
    };

    // Integrate analytically to the exact time of contact. The two bounces
    // and friction interval are independent of frame duration, even at 15 Hz.
    struct FArc
    {
        double Height, Drift, Rotation;
        int Impacts;
    };
    inline FArc Flight(double Above,double Lift,double Age)
    {
        constexpr double G=FrontierReaction::Gravity;
        double H=Above>0. ? Above:0., V=Lift, X=0., Spin=0.;
        double T=Age>0. ? Age:0., Travel=1., Angular=1.;
        for(int I=0;I<3;++I)
        {
            const double Down=std::sqrt(V*V+2.*G*H);
            const double Hit=(V+Down)/G;
            if(T<Hit)
            {
                const double Z=H+T*(V-.5*G*T);
                return {Z>0.?Z:0.,X+T*Travel,Spin+T*Angular,I};
            }
            X+=Hit*Travel;
            Spin+=Hit*Angular;
            T-=Hit;
            H=0.;
            V=Down*.32;
            Travel*=.48;
            Angular*=-.58;
        }
        const double Slide=T>.16?.16:T;
        const double Integral=Slide*(1.-Slide/.32);
        return {0.,X+Integral*Travel,Spin+Integral*Angular,3};
    }

    constexpr float Fade(float Age,float Life)
    {
        return 1.f-FrontierReaction::Smooth((Age/Life-.68f)/.32f);
    }

    constexpr float Pulse(float Age,float Peak)
    {
        if(Age<Peak) return FrontierReaction::Smooth(Age/Peak);
        return 1.f-FrontierReaction::Smooth((Age-Peak)/.32f);
    }
}
