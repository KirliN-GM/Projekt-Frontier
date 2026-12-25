#pragma once

#include <cmath>

// Visual-only tracks sampled from the actual shot and magazine timers. All
// translations below are in grip-local centimetres (forward, right, up).
namespace FrontierAvatarMotion
{
    constexpr double Clamp(double T) { return T<0 ? 0:T>1 ? 1:T; }
    constexpr double Ramp(double T,double A,double B)
    {
        const double X=Clamp((T-A)/(B-A));
        return X*X*(3.-2.*X);
    }
    constexpr double Pulse(double T,double A,double B,double C,double D)
    {
        return Ramp(T,A,B)*(1.-Ramp(T,C,D));
    }
    struct FLens
    {
        double CentreX,CentreY,HorizontalDegrees;
        static constexpr double Distance=660.,Height=176.,Pitch=-6.14;
        static constexpr int Width=576,PixelsHigh=768;
    };
    constexpr FLens PortraitLens(int Role)
    {
        // Offset the pivot for the two long-barrel silhouettes. The off-axis
        // handle on a Titan shifts the centre towards the operator's right.
        return Role==5 ? FLens{12.,2.,17.9}:Role==4 ? FLens{22.,12.,18.7}:Role==0 ? FLens{22.,5.,17.5}:FLens{12.,4.,16.8};
    }
    struct FIdle
    {
        double Breath,Shift,ChestYaw,HeadYaw,HeadPitch;
    };
    inline FIdle Idle(int Role,double Clock,double Still)
    {
        // PilotIdle.Sample in Campaign/Scout/ScoutIdle.cs.
        struct FScan { double Period,Depth,Scan,Left,PitchL,Right,PitchR; };
        static constexpr FScan Scans[]={
            {3.1,.81,8.1,-27,-4,23,3},{2.85,.96,8.6,18,3,-15,-4},
            {3.75,.87,10.1,-16,8,21,2},{3.35,.93,9.3,14,12,-20,-3},
            {4.25,1.07,11.6,15,-5,-12,4},{3.92,1.18,10.8,-23,7,17,-2}};
        const auto& S=Scans[Role];
        const double Cycle=std::fmod(Clock/S.Period,1.);
        const double Breath=S.Depth*(2.*Ramp(Cycle<.41?Cycle/.41:(1.-Cycle)/.59,0,1)-1.);
        const auto Look=[](double T){return Pulse(T,0,.055,.115,.209);};
        const double T=std::fmod(Still/S.Scan,1.),A=Look(T-.17),B=Look(T-.60),Follow=T-.18/S.Scan;
        const double Twist=.22*(S.Left*Look(Follow-.17)+S.Right*Look(Follow-.60));
        const double Shift=.9*std::sin(T*6.283185307179586)+.13*Twist;
        return {Breath,Shift,Twist,S.Left*A+S.Right*B,-S.PitchL*A-S.PitchR*B};
    }

    // At phase zero the left boot catches the deck. Carry the belt towards
    // that leg, then lag the rib cage behind it and counter-roll the head.
    // All tracks use distance-driven gait time, not an independent clock.
    struct FTransfer
    {
        double Across, BeltRoll, ShoulderRoll, NeckRoll, Compression;
    };
    inline FTransfer Transfer(double Phase,double Contact,double Walk,double Speed,
                              double Side,bool Heavy)
    {
        const double A=(Phase-.5*Contact)*6.283185307179586;
        const double S=std::sin(A), C=std::cos(A);
        const double Step=Walk*(1.-.33*std::abs(Side));
        const double Loaded=C*Step, Delayed=(.8660254038*C+.5*S)*Step;
        return {-(Heavy?3.48:2.86)*Loaded, (Heavy?2.45:3.12)*Loaded,
            -1.65*Delayed, .56*Delayed, C*C*Speed*Walk};
    }

    // A lateral shuffle must release the loaded foot before it would cross
    // the other leg. Retime both authored keys together, leaving stride
    // length, the number of steps and the velocity at the cycle seam intact.
    constexpr double StanceEnd(double Contact,double Side)
    {
        return Contact*(1.-.35*(Side<0?-Side:Side));
    }
    constexpr double FootPhase(double Phase,double Contact,double Side)
    {
        const double Release=StanceEnd(Contact,Side);
        return Phase+(Contact-Release)*Pulse(Phase,0.,Release,Release,1.);
    }
    constexpr double Outward(double Walk,double Side,double Along,double Sign)
    {
        const double V=15.4-2.9*Walk+12.9*(Side<0?-Side:Side)+Sign*Along*Side*.59;
        // Avoid overlapping the opposite leg, and a wide split at the back
        // of the fastest swing. Ease both clamps over a 6 cm interval.
        const double Gap=V<13.3 ? 13.3-V : V>46.?V-46.:0.;
        if(V<=7.3) return 10.3;
        if(V>=52.) return 49.;
        return V+(V<13.3 ? 1.:-1.)*Gap*Gap/12.;
    }
    struct FSole
    {
        double Anchor,Roll,Clearance;
    };
    inline FSole Sole(double Phase,double Contact,double Forward,double Side,double Lift)
    {
        // Keep the pivot in world space through toe-off. Release the correction
        // only after the foot begins its swing. Approach the next heel softly.
        const double Anchor=1.-Ramp(Phase,Contact-.004,Contact+.087);
        const double Loading=Ramp(Phase,Contact-.027,Contact+.059)*
                             (1.-Ramp(Phase,.947,1.));
        const double Heel=(1.-Ramp(Phase,0.,.32*Contact))+Ramp(Phase,.905,1.);
        const double Toe=Pulse(Phase,.62*Contact,Contact+.019,Contact+.032,Contact+.145);
        const double Roll=(9.2*Heel-14.8*Toe)*Forward*(1.-.4*std::abs(Side));
        return {Anchor,Roll,Lift*Loading};
    }

    struct FHandling
    {
        double HipX,HipY,HipZ;
        double SpinePitch,SpineYaw,SpineRoll,Cant;
        double GripX,GripY,GripZ,Strength,Recovery;
    };
    // ScoutHandling.SampleFire, converted from Unity position and angle axes.
    constexpr FHandling Stance(int Role,bool Laser)
    {
        constexpr FHandling Profiles[]={
            {-2.2,-2.3,-6.2,-8,10,7,2,1.8,-3.5,2.8,1.14,.150},
            {3.8,.6,-4.1,-12,-11,-2,-3,3.4,-1.5,.9,.87,.097},
            {-.4,2.6,-1.9,-3,5,-7,12,-5.6,-4.2,-1.8,.53,.069},
            {1.4,-3.9,-7.4,-7,-4,8,-8,-2.4,3.2,-3.4,1.04,.124},
            {2.8,-5.2,-8.3,-9,-15,-4,4,2.1,-2.7,-1.1,.91,.108},
            {-2.7,1.5,-5.4,-7,-5,2,-3,-1.2,-1.5,4.7,1.42,.192}};
        auto P=Profiles[Role];
        if (Laser) P.Strength=.58;
        return P;
    }
    constexpr double Kick(double Age,const FHandling& P)
    {
        const double D=P.Recovery;
        return P.Strength*(1.-Ramp(Age,.005,D)-.14*Pulse(Age,.61*D,D,D,1.42*D));
    }

    struct FExchange
    {
        double Hold,Grasp,Pull,Latch;
        double X,Y,Z,Pitch,Yaw,Roll;
        double HandX,HandY,HandZ;
        double Drop,Scale,Spare;
        double Cant, Rise, Sweep, Pump, Thumb;
    };
    constexpr double Phase(double Remaining,double Duration)
    {
        return Remaining>0 && Duration>0 ? Clamp(1.-Remaining/Duration) : -1.;
    }
    struct FReloadStyle
    {
        double Exit,Return,Down,Back,Out,Tip,Roll,Raise,Cant,Sweep;
    };
    // The magazine, the supporting hand and its fingers use one timing
    // source. Local offsets are relative to the socket in FrontierArms.
    constexpr FExchange Reload(int Role,bool Laser,double T,double Balance,int Clip=0)
    {
        constexpr FReloadStyle Styles[]={
            // Withdraw the sniper box vertically, then cant the receiver in.
            {.36,.555,13.3,1.8,5.1,-8.,-6.,14.,28.,14.},
            // Rock an angled service magazine forward past the well.
            {.34,.53,15.2,-2.8,7.3,22.,-18.,9.,40.,18.},
            // A short, close-to-vest exchange on the compact weapon.
            {.31,.505,10.4,4.2,3.8,-13.,-24.,5.,23.,-6.},
            // Quarter-turn the laser cell after it clears the locking tabs.
            {.375,.55,13.9,1.4,6.1,7.,-4.,-4.,48.,11.},
            // Uncouple the belt feed sideways before lowering the box.
            {.39,.56,6.4,3.1,16.3,-4.,11.,6.,20.,10.},
            // Clear the long shotgun magazine, seat it, then cycle the slide.
            {.37,.545,17.4,4.4,6.9,-17.,-11.,11.,32.,15.}};
        const auto& S=Styles[Role];
        const bool Heavy=Role==4;
        const bool Drum=!Heavy && Clip==2;
        const double Hold=Pulse(T,0,.19,.77,.992);
        const double Grasp=Pulse(T,.015,.2,.76,Role==5?.865:.982);
        const double Pull=Pulse(T,.2,S.Exit,.585,.68);
        const double Latch=Pulse(T,.68,.72,.72,.76);
        const double Tilt=Pulse(T,S.Exit-.045,.445,S.Return,.614);
        const double Swing=Pulse(T,S.Exit-.077,.44,S.Return,.64);
        const double Belt=Pulse(T,.45,.51,.51,.623);
        const double Twist=Laser && !Drum ? Pulse(T,.11,.203,.65,.736) : 0.;
        const double X=(Heavy?1.9:8.4)-(S.Back+(Clip==1?1.7:Clip==3?-1.4:0.))*Swing-(Heavy?3.:6.)*Belt;
        const double Y=(Heavy?-29.6:-3.5)-(S.Out+(Drum?4.:0.))*(Heavy?Pull:Swing)
            +(Heavy?.9*Latch:0.)-2.*Belt;
        const double Z=(Heavy?-21.1:Role==2?-3.2:-4.7)
            -(S.Down+(Drum?3.5:0.))*(Heavy?Swing:Pull)+.7*Latch-5.7*Belt;
        const double Pump=Role==5?-7.8*Pulse(T,.87,.918,.923,.986):
                          Role==0?-3.8*Pulse(T,.794,.852,.858,.943):
                          Role==4?-2.6*Pulse(T,.748,.815,.817,.883):0.;
        const double SupportX=(Heavy?19.4:Role==0?21.2:Role==2?15.1:Role==3?17.4:Role==5?24.3:18.7)+(Heavy?0.:Balance);
        const double Arc=4.*Grasp*(1.-Grasp);
        const double Drop=Clamp((T-.45)/.24);
        return {Hold,Grasp,Pull,Latch,X,Y,Z,Tilt*S.Tip,(Drum?11.:15.)*Tilt+52.*Twist,Tilt*(S.Roll+(Drum?8.:0.)),
            (SupportX+Pump)*(1.-Grasp)+X*Grasp,(Heavy?-36.:-2.2)*(1.-Grasp)+Y*Grasp-4.4*Arc,
            (Heavy?9.:Role==5?2.75:-.1)*(1.-Grasp)+Z*Grasp-4.3*Arc,
            Drop,T>=.45 && T<.69 ? 1.-Ramp(Drop,.74,1):0.,T>=.45 ? 1.-Ramp(T,.484,.531):0.,
            S.Cant+(Drum?4.:0.),S.Raise,S.Sweep,Pump,
            Pulse(T,.065,.132,.136,.207)+.7*Pulse(T,.423,.46,.484,.556)+.96*Pulse(T,.743,.797,.813,.89)};
    }
}
