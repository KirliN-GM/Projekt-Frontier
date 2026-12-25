#pragma once

#include "FrontierReaction.h"
#include <cmath>

namespace FrontierDeathMotion
{
    // One analytical trajectory per defeated creature. Keep the species'
    // authored joint animation and integrate recoil at the root, without a
    // persistent physics island or per-bone traces for each member of a pack.
    struct FThrow
    {
        double Slide,Height;
        float Bend;
        FThrow(double Age,double Stature,float Force,bool Heavy)
        {
            const double Power=(.46+.63*FrontierReaction::Unit(Force/1.4f))*(Heavy?.68:1.);
            const double T=Age<0.?0.:Age;
            const double Stop=Heavy?.74:.49;
            const double Time=T>Stop?Stop:T;
            const double Speed=Stature*Power*(Heavy?.49:.81);
            Slide=Speed*Time*(1.-.5*Time/Stop);
            const double Up=Power*std::sqrt(Stature*FrontierReaction::Gravity*.137);
            const double Landing=2.*Up/FrontierReaction::Gravity;
            const double Restitution=Heavy?.12:.21;
            const double Elapsed=T<Landing?T:T-Landing;
            const double Rise=T<Landing?Up:Up*Restitution;
            const double Z=Elapsed*(Rise-.5*FrontierReaction::Gravity*Elapsed);
            Height=Z>0.?Z:0.;
            const FrontierReaction::FDown Pose(float(T),Heavy);
            Bend=float(Power*(.36*(1.-Pose.Drop)-.14*Pose.Settle));
        }
    };
}
