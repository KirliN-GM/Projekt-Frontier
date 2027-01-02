#pragma once

#include <cmath>

// Visual-only, in-place turns. One instance per suit. All angles are in
// degrees, all distances in cm. Input yaw comes from the resolved actor pose,
// never from the stick. No changes to the capsule, camera or aim.
struct FFrontierPivot
{
    struct FBoot
    {
        double Yaw=0., Lift=0.;
        // Inverse actor yaw about the centre of the stance. The resting
        // offset may be different on each side (e.g. the Breacher).
        void Rotate(double& X,double& Y) const
        {
            const double R=Yaw*.017453292519943295;
            const double C=std::cos(R), S=std::sin(R), PrevX=X;
            X=C*X-S*Y;
            Y=S*PrevX+C*Y;
        }
    };
    struct FPose
    {
        FBoot Boot[2];
        double Across=0., Sink=0.;
    };

    void Reset() { *this=FFrontierPivot{}; }

    FPose Advance(double Seconds,double ActorYaw,bool Grounded,bool Still,bool Heavy)
    {
        if (!Grounded || !(Seconds>0.) || Seconds>.125 || !std::isfinite(ActorYaw))
        {
            Reset();
            return {};
        }
        // Release into the walking track without carrying a world anchor
        // through a translation. Never resume a half-finished step.
        if (!Still || (!Ready && Fade>0.))
        {
            Ready=false;
            Swing=-1;
            if (!(Fade>0.)) return {};
            Fade=Seconds>=Fade ? 0. : Fade-Seconds;
            const double Alpha=Smooth(Fade/.105);
            FPose Blend=Last;
            for (auto& Foot:Blend.Boot) { Foot.Yaw*=Alpha; Foot.Lift*=Alpha; }
            Blend.Across*=Alpha;
            Blend.Sink*=Alpha;
            return Blend;
        }
        const double Delta=std::remainder(ActorYaw-PreviousYaw,360.);
        // Discontinuous rotations are respawns or corrections, not steps.
        if (!Ready || !std::isfinite(Delta) || std::abs(Delta)>24.)
        {
            Reset();
            Ready=true;
            PreviousYaw=ActorYaw;
            return {};
        }
        PreviousYaw=ActorYaw;
        for (double& Angle:Offset) Angle-=Delta;
        Quiet=std::abs(Delta)<.01 ? Quiet+Seconds : 0.;
        if (Swing<0)
        {
            const double Left=std::abs(Offset[0]), Right=std::abs(Offset[1]);
            const double Gap=Left>Right?Left:Right;
            // Do not chase tiny aim adjustments. Settle the trailing boot
            // once the torso stops rotating.
            if (Gap>=12. || (Gap>2. && Quiet>=.085))
            {
                Swing=std::abs(Left-Right)<1. ? int(Offset[1]<0.) : int(Right>Left);
                Elapsed=0.;
                Duration=(Heavy?.335:.303)*(.91+.09*Smooth(Gap/24.));
                Height=(Heavy?6.6:7.6)*(.42+.58*Smooth(Gap/26.));
                Takeoff=Offset[Swing];
                Goal=0.;
            }
        }
        FPose P;
        if (Swing>=0)
        {
            // Express both ends of the step in today's actor frame. Stop
            // retargeting on approach so the heel lands at zero world speed.
            if (Elapsed>0.) Takeoff-=Delta;
            // Direct aim and mouse input can exceed the keyboard turn rate.
            // Increase cadence by angular distance before the support knee
            // can twist through the centre line, even at low frame rates.
            const double AngularTime=std::abs(Delta)/(Heavy?90.:120.);
            const double Dt=AngularTime>Seconds+1.e-9 ? AngularTime:Seconds;
            Elapsed+=Dt;
            const double T=Elapsed/Duration;
            // At high angular travel per sample, freezing the goal a whole
            // frame early would leave the next support point behind the hip.
            const double Freeze=1.-Smooth((std::abs(Delta)-4.)/7.);
            if (Elapsed>Dt) Goal-=Delta*Smooth((T-.58)/.32)*Freeze;
            const double Mix=Smooth(T);
            Offset[Swing]=Takeoff+(Goal-Takeoff)*Mix;
            const double Arch=4.*Mix*(1.-Mix);
            P.Boot[Swing].Lift=Height*Arch;
            P.Across=(Swing?-1.:1.)*(Heavy?3.7:3.)*Arch;
            P.Sink=(Heavy?2.2:1.55)*Arch;
            if (T>=1.) Swing=-1;
        }
        for (int I=0;I<2;++I)
        {
            // Unexpected rapid yaw corrections cannot twist the legs through
            // the opposite side of the capsule.
            if (std::abs(Offset[I])>72.) { Reset(); return {}; }
            P.Boot[I].Yaw=Offset[I];
        }
        Fade=.105;
        Last=P;
        return P;
    }
private:
    static double Smooth(double T)
    {
        return T<=0. ? 0. : T>=1. ? 1. : T*T*(3.-2.*T);
    }
    bool Ready=false;
    int Swing=-1;
    double PreviousYaw=0., Offset[2]{}, Quiet=0., Fade=0.;
    double Elapsed=0., Duration=0., Height=0., Takeoff=0., Goal=0.;
    FPose Last{};
};
