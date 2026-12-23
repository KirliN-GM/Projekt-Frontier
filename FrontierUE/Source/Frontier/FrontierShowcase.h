#pragma once
#include "FrontierAvatarMotion.h"

// A looping, layered performance. The character's feet stay planted. Grip and
// support targets are solved independently, so the left hand can leave the rifle.
namespace FrontierShowcase
{
    struct FAct
    {
        double Wave=0, Sweep=0, Check=0, Vest=0, Focus=0;
        double Pitch=0,Yaw=0,Twist=0,Bow=0;
    };
    inline FAct Sample(int Role,double Seconds)
    {
        using namespace FrontierAvatarMotion;
        const double T=std::fmod(Seconds,18.0);
        const double Wave=Pulse(T,.62,1.35,2.52,3.37);
        const double Oscillate=std::sin((T-1.35)*8.55)*Pulse(T,1.19,1.58,2.26,2.7);
        // Medic examines the plate first, technician checks the laser first.
        const bool Reverse=Role==2 || Role==4;
        const double First=Pulse(T,4.35,5.39,7.00,8.10);
        const double Second=Pulse(T,10.45,11.38,12.76,13.71);
        const double Check=Reverse?Second:First, Vest=Reverse?First:Second;
        const double Focus=Pulse(T,.36,1.13,2.68,3.52);
        const double Sweep=Pulse(T,14.01,14.95,15.48,16.29)-Pulse(T,15.93,16.65,17.05,17.96);
        double Scale=Role==4?.84:1.;
        return {Wave,Oscillate*Scale,Check,Vest,Focus,
            -21*Check-32*Vest+3*Focus-5*Pulse(T,1.50,1.76,1.81,2.18),
            29*Focus+Check*(Role==4?18.:6.)-13*Vest+Sweep*(Role==0?37.:23.),
            8*Focus-8*Check-5*Vest+Sweep*6.,-7.*Vest-4.*Check};
    }
}
