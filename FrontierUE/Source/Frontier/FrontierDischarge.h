#pragma once

#include "FrontierReaction.h"
#include <cmath>

// World cosmetics use the accepted trigger counter, never the number of pellets.
// Everything here runs in centimetres and seconds and never samples gameplay RNG.
namespace FrontierDischarge
{
    struct FProfile
    {
        float Flash, Radius, Length, Width, Peak;
        bool Eject;
    };

    constexpr FProfile Gear(int Role)
    {
        constexpr FProfile Specs[]={
            {38.f,8.f,6.7f,1.35f,.18f,true},  // precision rifle
            {29.f,7.f,5.1f,1.12f,.21f,true},  // assault rifle
            {16.f,5.f,2.4f,1.03f,.34f,true},  // SMG
            {22.f,4.f,0.f,0.f,.29f,false},    // sealed optical cell
            {34.f,8.f,5.7f,1.38f,.22f,true},  // rotating barrels
            {45.f,13.f,7.1f,2.04f,.25f,true}  // shotgun
        };
        return Specs[Role>=0 && Role<6 ? Role:1];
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
