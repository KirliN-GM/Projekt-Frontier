#pragma once

#include "FrontierAvatarMotion.h"

// Visual tracks are driven by the live duration and shot timers. A missed
// frame cannot extend a cast, trigger a second cast, or alter the fire rate.
namespace FrontierOperatorAction
{
    struct FSignal
    {
        double Peak,Length,HeadPitch,HeadYaw,Lean,Twist,Bank,Sink;
        double GripX,GripY,GripZ,Roll;
        double ArmX,ArmY,ArmZ,PalmPitch,PalmYaw,PalmRoll;
        double CameraX,CameraY,CameraZ,Release;
    };
    constexpr FSignal Signals[]={
        // Scout touches the helmet link as the optical field engages.
        {.18,.38,-8.,-13.,-4.,-7.,-4.,2., -2.,3.,-4.,-6.,
             12.,-18.,52., -8.,-27.,174., 35.,-30.,-5.,1.},
        // Assault drives the stock into the pocket and rolls forward.
        {.21,.54,4.,4.,-12.,-13.,6.,6., -5.,3.,4.,-12.,
             0.,0.,0.,0.,0.,0.,0.,0.,0.,0.},
        // Medic directs the field down and out across the squad.
        {.34,.75,-19.,-16.,-11.,-12.,-9.,9., 0.,6.,-5.,12.,
             39.,-43.,8., -71.,-4.,-83., 49.,-21.,-11.,1.},
        // Technician raises a wrist terminal and looks at the drone pad.
        {.29,.71,-14.,-23.,-2.,11.,-5.,2., -4.,7.,-6.,15.,
             33.,-19.,38., -5.,-12.,-109., 43.,-22.,-14.,1.},
        // Titan plants the forward boot and shields the feed with the shoulder.
        {.22,.64,-15.,-5.,-17.,16.,-10.,12., -6.,-6.,3.,-9.,
             0.,0.,0.,0.,0.,0.,0.,0.,0.,0.},
        // Breacher locks the stock, snaps the slide back and shoulders it.
        {.25,.61,-9.,6.,-9.,-13.,5.,8., -5.,2.,6.,17.,
             0.,0.,0.,0.,0.,0.,0.,0.,0.,0.}};

    struct FDrive
    {
        double Press,Follow,Offhand,Slide,Curl,Wind;
    };
    constexpr FDrive Sample(int Role,double Age,double Enabled)
    {
        if(Role<0 || Role>=6 || Age<0. || Age>=Signals[Role].Length || Enabled<=0.) return {};
        using namespace FrontierAvatarMotion;
        const auto& S=Signals[Role];
        const double A=Pulse(Age,0.,S.Peak,S.Peak+.025,S.Length-.045)*Clamp(Enabled);
        const double B=Pulse(Age,.035,S.Peak+.057,S.Peak+.083,S.Length)*Clamp(Enabled);
        const double C=Pulse(Age,.012,S.Peak-.008,S.Peak+.047,S.Length-.027)*Clamp(Enabled);
        const double Slide=Role==5 ? -7.35*Pulse(Age,.062,.197,.222,.354) :
                           Role==1 ? -2.75*A : Role==4 ? 1.65*A : 0.;
        const double Palm=C*S.Release;
        const double Curl=Palm*(Role==2 ? .98 : Role==0 ? .55 : .32);
        return {A,B,Palm,Role==5 ? Slide*Clamp(Enabled):Slide,Curl,4.*Palm*(1.-Palm)};
    }

    // Digit 0 is the index. The little finger starts opening last, then
    // returns first. The pair of pivots keeps each fingertip on a curved arc.
    struct FFlex
    {
        double Proximal,Distal,Spread,Thumb;
    };
    constexpr FFlex Flex(int Digit,double Release,double Trigger)
    {
        using namespace FrontierAvatarMotion;
        const double Open=Ramp(Release,.061*Digit,1.);
        const double Hook=Digit==0 ? Clamp(Trigger) : 0.;
        return {64.+2.7*Digit-Open*(49.+Digit)+5.*Hook,
            48.+2.*Digit-Open*35.+9.*Hook,(1.5-Digit)*4.7*Open,
            17.+27.*Ramp(Release,0.,.87)};
    }
    constexpr double RootLength(int Digit)
    {
        constexpr double Length[]={5.14,5.45,5.19,4.52};
        return Length[Digit];
    }
    constexpr double TipLength(int Digit)
    {
        constexpr double Length[]={4.36,4.57,4.31,3.8};
        return Length[Digit];
    }
}
