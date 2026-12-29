#pragma once
#include <algorithm>
#include <cmath>

namespace FrontierFlight
{
    // Keep the original airlock and the timing of the arrival/liftoff audio.
    // The flight path uses metres. The renderer converts to UE centimetres.
    constexpr float Landing=3.55f, Walk=2.45f, Sealed=Landing+Walk, Liftoff=2.84f;
    constexpr float Hinge=-3.f, Cabin=-1.85f, Pad=-7.55f, RampLength=2.24f, Drop=.89f;
    inline float Duration(bool Pickup) { return Sealed+(Pickup?Liftoff:.24f); }
    inline float Fraction(float A,float B,float T) { return std::clamp((T-A)/(B-A),0.f,1.f); }
    inline float Ease(float A,float B,float T)
    {
        const float X=Fraction(A,B,T);
        return X*X*(3.f-2.f*X);
    }
    inline float Foot() { return Hinge-std::sqrt(RampLength*RampLength-Drop*Drop); }
    inline float Floor(float D) { return .03f+Drop*Fraction(Foot(),Hinge,D); }
    struct FCourse
    {
        float Forward=0,Right=0,Height=0,Pitch=0,Yaw=0,Roll=0;
        float Gear=1,Door=1,Thrust=0;
        float Walker=0,Fade=0,Look=0,Carry=-22,Brace=0;
        float Hover() const { return Ease(0,.8f,Gear); }
        // The hull absorbs touchdown. The four sleds remain planted.
        float Retract() const { return std::max(-Height,.71f*(1-Ease(.2f,1,Gear))); }
        bool BoardingClear() const { return Height==0 && Door==1 && Gear==1; }
        float Angle() const { return Door*std::acos(-Drop/RampLength); }
    };
    inline int Side(int Map) { return Map==6 || Map==8 || Map==10 ? -1 : 1; }
    inline FCourse Sample(int Map,bool Pickup,float T)
    {
        constexpr float Pi=3.14159265f;
        FCourse P;
        // Auto-walk has a short acceleration at either end. Hero position is
        // attached to the landed ramp and then to the departing cabin, not the pad.
        const float W=Fraction(Landing,Sealed,T);
        constexpr float Shoulder=.12f;
        const float D=std::min(W,1-W);
        const float Path=(D<Shoulder?.5f*D*D/Shoulder:D-.5f*Shoulder)/(1-Shoulder);
        P.Walker=Cabin+(Pad-Cabin)*((W<.5f)!=Pickup ? Path : 1-Path);
        const float Hand=float(Side(Map));
        // Look up at the inbound craft, lower the muzzle in the doorway and
        // scan the landing site after clearing the ramp. No gameplay aim input.
        const float Scan=Ease(.46f,.67f,W)-Ease(.78f,1.f,W);
        P.Look=Hand*(Pickup ? -14.f*(1-Ease(1.38f,3.38f,T)) : 12.f*Scan);
        P.Carry=Pickup ? -25.f+15.f*(1-Ease(.38f,2.7f,T))-6.f*Ease(.56f,1.f,W)
                       : -29.f+19.f*Ease(.32f,.92f,W);
        if (T<Landing)
        {
            const float Coast=1-Ease(0,2.4f,T),DropPhase=1-Ease(.12f,2.92f,T);
            P.Forward=(Map>=3 ? (Pickup?3.f:7.f) : Map==2 && Pickup?2.4f:11.f)*Coast;
            P.Right=(Map>=3 ? (Pickup?-8.f:-7.f) : Map==2 && Pickup?-15.f:-11.f)*Coast*Hand;
            const float Compression=Ease(2.84f,2.94f,T)-Ease(2.94f,3.105f,T);
            const float Brake=Ease(.85f,1.81f,T)-Ease(1.81f,2.62f,T);
            P.Height=(7.3f*DropPhase+.24f*std::sin(Pi*Coast)-.038f*Compression)*(Map==9?.67f:1.f);
            P.Pitch=6*Coast+5*Brake;
            P.Yaw=((Map>1 && Pickup?96.f:129.f)*Coast-3*Brake)*Hand;
            P.Roll=Hand*(-9*std::sin(Coast*Pi)+3*Brake);
            if (!Pickup) P.Brace=.68f*(Ease(2.84f,2.975f,T)-Ease(2.975f,3.26f,T));
            P.Thrust=(.57f+.38f*Ease(1.46f,2.68f,T))*(1-Ease(2.84f,3.46f,T));
            P.Gear=Ease(.38f,2.03f,T); P.Door=Ease(2.96f,Landing,T);
            P.Fade=1-Ease(0,.31f,T);
        }
        else if (Pickup && T>=Sealed)
        {
            const float A=T-Sealed;
            const float Rise=std::pow(Fraction(.62f,Liftoff,A),1.56f),Rush=std::pow(Fraction(.91f,Liftoff,A),2.65f);
            P.Forward=(Map==1?49.f:Map==2?33.f:6.f)*Rush;
            P.Right=(Map==1?-5.f:-3.f)*Rush; P.Height=(Map==1?13.3f:27.5f)*Rise;
            P.Pitch=18*Ease(.72f,2.65f,A); P.Yaw=-7*Rise;
            P.Roll=-7*Rise+5*(Ease(1.1f,1.6f,A)-Ease(1.6f,2.25f,A));
            P.Brace=.53f*(Ease(.42f,.74f,A)-Ease(.74f,1.53f,A));
            P.Thrust=Ease(.09f,.69f,A);
            P.Gear=1-Ease(1.05f,1.85f,A); P.Door=1-Ease(0,.59f,A);
            P.Fade=Ease(2.46f,2.81f,A);
        }
        else if (!Pickup) P.Fade=Ease(Sealed-.09f,Duration(false)-.02f,T);
        return P;
    }

    constexpr float LookDown=-25.f, LookUp=30.f, TiltSpeed=36.f;
    inline float Pitch(float Current, float Stick, float Keys, bool Reset, bool Close, float Dt)
    {
        if (!Close || Reset) return 0.f;
        // Ignore small vertical drift when sweeping the stick sideways. Keep
        // fine tracking near the dead zone and full speed at the rim.
        const float Travel=std::max(0.f,std::abs(Stick)-.20f)/.80f;
        const float Axis=std::copysign(Travel*(.55f+.45f*Travel),Stick);
        return std::clamp(Current+std::clamp(Axis+Keys,-1.f,1.f)*TiltSpeed*std::clamp(Dt,0.f,.1f),LookDown,LookUp);
    }

    // First hit on a finite cylinder, clipped to the barrier (all distances in cm).
    inline double BossHit(double X,double Y,double Z,double VX,double VY,double VZ,double Length)
    {
        const double A=VX*VX+VY*VY, B=X*VX+Y*VY, C=X*X+Y*Y-130.*130.;
        if (A<1.e-6 || B*B<A*C || Length<=0.) return -1.;
        const double R=std::sqrt(B*B-A*C);
        double Lo=std::max(0.,(-B-R)/A), Hi=std::min(Length,(-B+R)/A);
        if (std::abs(VZ)<1.e-6)
        {
            if (Z<0. || Z>380.) return -1.;
        }
        else
        {
            const double T=-Z/VZ, U=(380.-Z)/VZ;
            Lo=std::max(Lo,std::min(T,U));
            Hi=std::min(Hi,std::max(T,U));
        }
        return Lo<=Hi ? Lo : -1.;
    }
}
