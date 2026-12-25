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
        double Attention=0,LowReady=0,Raise=0;
    };
    inline FAct Sample(int Role,double Seconds)
    {
        using namespace FrontierAvatarMotion;
        const double T=std::fmod(Seconds,18.0);
        if(Role==5)
        {
            // Count shells on the harness, roll the shotgun in to check the
            // chamber, then signal the squad with a slow raised fist.
            const double Look=Pulse(T,.3,1.18,1.6,2.64);
            const double Tap=Pulse(T,3.8,4.69,5.87,6.82);
            const double CheckGun=Pulse(T,7.44,8.48,10.,11.25);
            // Inspect the receiver below the visor. Shoulder briefly, then
            // turn the barrel down again before returning to the low carry.
            const double Sight=Pulse(T,7.69,8.21,8.45,9.13);
            const double Raise=.27*CheckGun+.73*Sight;
            const double Fist=Pulse(T,12.21,13.07,14.01,15.09);
            const double Nod=Pulse(T,13.22,13.48,13.58,13.95);
            const double Scan=Pulse(T,15.03,16.02,16.67,17.91);
            const double Attention=Clamp(Fist+CheckGun+Tap+Look+Scan);
            return {Fist,Nod*.24,CheckGun,Tap,Look,
                2*Look-27*Tap-8*CheckGun+5*Sight-7*Nod,
                21*Look-12*Tap+14*CheckGun+12*Fist-22*Scan,
                5*Look-7*Tap-6*CheckGun+8*Fist-5*Scan,-6*Tap-3*CheckGun-2*Nod,
                Attention,1.-CheckGun,Raise};
        }
        const double Wave=Pulse(T,.62,1.35,2.52,3.37);
        const double Oscillate=std::sin((T-1.35)*8.55)*Pulse(T,1.19,1.58,2.26,2.7);
        // Medic examines the plate first, technician checks the laser first.
        const bool Reverse=Role==2 || Role==4;
        const double First=Pulse(T,4.35,5.39,7.00,8.10);
        const double Second=Pulse(T,10.45,11.38,12.76,13.71);
        const double Check=Reverse?Second:First, Vest=Reverse?First:Second;
        const double Sight=Role==3?Pulse(T,6.14,6.65,6.90,7.56):0.;
        const double Raise=Role==3?.25*Check+.75*Sight:Check;
        const double Focus=Pulse(T,.36,1.13,2.68,3.52);
        const double Sweep=Pulse(T,14.01,14.95,15.48,16.29)-Pulse(T,15.93,16.65,17.05,17.96);
        double Scale=Role==4?.84:1.;
        return {Wave,Oscillate*Scale,Check,Vest,Focus,
            (Role==3?-10.:-21.)*Check+6.*Sight-32*Vest+3*Focus-5*Pulse(T,1.50,1.76,1.81,2.18),
            29*Focus+Check*(Role==4?18.:6.)-13*Vest+Sweep*(Role==0?37.:23.),
            8*Focus-8*Check-5*Vest+Sweep*6.,-7.*Vest-4.*Check,
            Clamp(Focus+Check+Vest+std::abs(Sweep)),0.,Raise};
    }
}
