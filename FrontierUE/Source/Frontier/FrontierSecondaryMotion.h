#pragma once

#include "FrontierAvatarMotion.h"
#include "FrontierGait.h"

// Additive performance, in degrees. The shoulder girdle is driven from the
// resolved gait and accepted shot clock. There is no second physics clock,
// no state carried across respawns and no feedback into the sight solution.
namespace FrontierSecondaryMotion
{
    struct FCharacter
    {
        double Load, Response, Fabric, Counterturn;
    };
    constexpr FCharacter Characters[]={
        {.68,.95,1.08,1.16}, // scout, long fore-end
        {.58,.83, .91,1.03}, // assault
        {.28,.63,1.19,1.12}, // medic, compact weapon
        {.75,.61, .78, .92}, // technician
        {1., .50, .61, .69}, // rotary weapon, sustained torque
        {.87,1.23,.72, .80}  // breacher, heavy impulse
    };

    struct FArm
    {
        double Pitch, Yaw, Swivel;
    };
    struct FPanel
    {
        double Pitch, Yaw, Roll, HemPitch, HemRoll;
    };
    struct FLayer
    {
        FArm Arm[2]{};
        FPanel Panel[2]{};
        double Nod=0., Look=0., Bank=0.;
    };

    // Landing oscillation with a positive lobe, a smaller reverse swing and a
    // finite stop. Age is measured from touchdown, never from a render frame.
    inline double Ring(double Age,double Delay,double Load)
    {
        using FrontierAvatarMotion::Pulse;
        const double T=(Age-Delay)/(1.+.23*Load);
        return Pulse(T,0.,.079,.089,.161)-.43*Pulse(T,.161,.223,.237,.331)
            +.13*Pulse(T,.331,.392,.401,.498);
    }

    inline FLayer Sample(int Role,const FFrontierGait& Gait,double BarrelCm,double Rate,
                         double Breath,double Exchange,double Offhand,double Freedom)
    {
        using namespace FrontierAvatarMotion;
        FLayer Result;
        if(Role<0 || Role>=int(sizeof(Characters)/sizeof(Characters[0])) || Freedom<=0.) return Result;
        const auto& Style=Characters[Role];
        // Muzzle distance is a proxy for leverage, not an item or damage stat.
        const double Load=.73*Style.Load+.27*Ramp(BarrelCm,34.,88.);
        const double Free=Clamp(Freedom);
        const double Ground=1.-Gait.Air;
        const double Running=Gait.Speed*Ground;
        const double Step=Gait.Phase*6.283185307179586;
        const double Lag=.30+.42*Load;
        const double Roll=std::sin(Step-Lag)*Running;
        const double Trail=std::sin(Step-1.89*Lag)*Running;
        const double Turn=Gait.Turn*Ground;
        const double Cut=Gait.Cut*Ground;
        const double Hold=Gait.Brace*(1.-Exchange);
        const double Airflow=Breath*(1.-.78*Hold)*(1.-.52*Exchange);
        // Let the shoulders arrive after the pelvis, the hem after the belt.
        const double Touch=Gait.TimeOnFloor();
        const double Impact=Ground*Gait.Impact;
        const double Drop=Impact*Ring(Touch,.032,Load);
        const double Hem=Impact*Ring(Touch,.108,Load);
        // Limit the recoil tail to the firing interval. At very high rates use
        // continuous torque rather than aliasing a short impulse on the phone.
        const double Span=Rate>4. ? .96/Rate:.24;
        const double Time=Gait.TimeSinceShot()/Span;
        const double Impulse=Pulse(Time,.045,.276,.328,.650)-.31*Pulse(Time,.650,.792,.812,1.);
        const double Kick=Style.Response*(1.-Exchange)*Impulse*(1.-Ramp(Rate,8.,17.));
        const double Torque=Role==4?Gait.Spin*(1.-Exchange):0.;
        Result.Nod=Free*(-.52*Airflow+.61*Drop-.87*Kick-.49*Running*std::cos(Step*2.-Lag));
        Result.Look=Free*(2.84*Style.Counterturn*Turn-.57*Trail);
        Result.Bank=Free*(-1.64*Cut-.66*Torque-.36*Roll);
        for(int I=0;I<2;++I)
        {
            const double S=I?1.:-1.;
            const double W=Free*(I?1.:1.-Clamp(Offhand));
            const double Lift=.63*Airflow+.54*S*Roll-.75*Drop+.67*Kick+.64*Hold;
            // Shoulder slides along the sphere about its locked wrist. During
            // the exchange the supporting elbow arcs out to clear the vest.
            Result.Arm[I]={
                W*(-Lift+(I?.23:.87)*Load-.49*Gait.Start),
                W*(-S*(.44*Airflow+.50*Hold+.43*Kick)+.69*Cut+.37*Turn),
                W*S*((I?1.7:3.85)*Load+1.6*Airflow+1.54*S*Roll+2.55*Kick+
                    (I?1.2:3.4)*Hold+(I?1.1:5.8)*Exchange-1.15*Drop+1.72*Torque)
            };
            const double Cloth=Free*Style.Fabric;
            // Opposite hips lead half a cycle apart. Each hem follows its
            // parent, but has more excursion and a later zero crossing.
            Result.Panel[I]={
                Cloth*(-4.25*S*Roll-3.6*Gait.Start+2.1*Drop-.55*Airflow),
                Cloth*(3.25*S*Roll-4.1*Turn-2.65*Cut),
                Cloth*(2.8*Cut+S*(2.27*Running+1.91*Drop+.38*Airflow)),
                Cloth*(-5.2*S*Trail-4.1*Gait.Start-2.75*Hem+.58*Airflow),
                Cloth*(3.8*Cut+2.7*Turn+S*(2.31*Hem+2.42*Running+.78*Kick))
            };
        }
        return Result;
    }
}
