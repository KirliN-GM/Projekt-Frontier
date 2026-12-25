#pragma once

#include "FrontierAvatarMotion.h"
#include "FrontierGait.h"

// Secondary motion in character space, cm and degrees. All tracks use the
// resolved movement or combat timers. Nothing here drives the collision root.
namespace FrontierBodyMotion
{
    using FrontierAvatarMotion::Ramp;
    using FrontierAvatarMotion::Pulse;
    using FrontierAvatarMotion::Clamp;

    struct FBoot
    {
        double X, Z, Pitch;
    };
    struct FFlight
    {
        double Rise, Crest, Reach, Blend;
        constexpr FFlight(double Vertical,double Air)
            : Rise(Ramp(Vertical,.05,.79)), Crest(Pulse(Vertical,-.71,-.11,.05,.76)),
              Reach(Ramp(-Vertical,.08,.82)), Blend(Air) {}

        constexpr FBoot Boot(bool Lead) const
        {
            // At push-off the back toe trails, the other knee lifts at the
            // apex, then uncurls to meet the floor in front of the pelvis.
            if (Lead)
                return {Blend*(17.+10.*Crest-9.*Reach), Blend*(26.+11.*Crest-25.*Reach),
                        Blend*(-13.-5.*Crest+18.*Reach)};
            return {Blend*(-28.-9.*Rise+20.*Reach), Blend*(18.-6.*Rise+7.*Crest-15.*Reach),
                    Blend*(-27.-8.*Rise+21.*Reach)};
        }
        constexpr double Pitch() const { return Blend*(-5.-5.4*Crest+7.*Reach); }
        constexpr double Carry() const { return Blend*(2.2*Rise-1.6*Crest-3.1*Reach); }
    };

    struct FStride
    {
        double Pitch, Bank, Twist, CarryX, CarryY, CarryZ;
        double HipSink, ShoulderSink, Follow;
    };
    inline FStride Stride(const FFrontierGait& Gait,double Ground,double Brace,bool Heavy)
    {
        const double Drive=Ground*Gait.Speed;
        const double Running=Drive*Ramp(Gait.Speed,.34,.86);
        const double Swing=6.283185307179586*Gait.Phase;
        const double Delay=Heavy?.74:.53;
        const double Step=std::sin(Swing-Delay);
        const double Bounce=std::cos(Swing*2.-Delay-.83);
        const double Plant=Clamp(Brace);
        const double Carry=Running*(1.-.84*Plant)*(Heavy?.76:1.);
        const double Start=Gait.Start*Ground, Cut=Gait.Cut*Ground;
        const double Time=Gait.TimeOnFloor();
        const double Impact=(.32+.68*Gait.Impact)*(Heavy?1.12:1.)*Ground;
        const double Land=Impact*Gait.Landing;
        // The pelvis takes the load first. The shoulder and then the barrel
        // travel through their lowest points later, with a smaller rebound.
        const double Weight=Impact*Pulse(Time,.019,.099,.12,.294);
        const double Follow=Impact*(Pulse(Time,.046,.128,.145,.284)-.24*Pulse(Time,.218,.305,.32,.412));
        return {
            -7.2*Start-(Heavy?3.4:5.2)*Running*Gait.Forward-9.1*Weight,
            9.*Cut+3.1*Running*Gait.Turn,
            -(Heavy?1.65:2.33)*Running*Step*(1.-.7*Plant)+3.6*Cut,
            Carry*(.89*Bounce-.92*Gait.Forward)-2.4*Start,
            -Carry*2.15*Step-1.7*Cut,
            Carry*(1.12*Bounce-1.6)-2.1*Follow,
            9.4*Land,
            Weight,
            Follow
        };
    }

    struct FRoll
    {
        double Tuck, Turns, Sink, Twist, Bank, CarryYaw, Lead;
        constexpr FRoll(double T,double Forward,double Side,bool Heavy)
            : Tuck(Pulse(T,.0,Heavy?.24:.205,.735,1.)),
              Turns(Ramp(T,.075,.905)),
              Sink((Heavy?31.:28.)*Tuck+6.*Pulse(T,.69,.79,.825,.965)),
              Twist((-16.*Forward+8.*Side)*Pulse(T,0.,.21,.47,.86)),
              Bank((11.*Forward+6.*Side)*Pulse(T,.025,.225,.54,.88)),
              // Fold the muzzle across the chest for a forward roll.
              // During a strafe the weapon is already parallel to the axis.
              CarryYaw((-76.*Forward-7.*Side)*Pulse(T,0.,.196,.72,.968)),
              Lead((Forward*.84+Side)*Tuck) {}
    };

    struct FFall
    {
        double Knee, Hand, Head, Recover;
        constexpr FFall(double T)
            : Knee(Pulse(T,0.,.238,.326,.835)), Hand(Ramp(T,.075,.535)),
              Head(Ramp(T,.27,.87)), Recover(Pulse(T,.741,.839,.879,1.065)) {}
    };
}
