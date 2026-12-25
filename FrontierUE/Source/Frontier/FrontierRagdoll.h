#pragma once

#include "FrontierReaction.h"
#include "FrontierRigIK.h"

// Visual dynamics in cm. Integrate in the frozen pilot's frame, not the
// collision capsule. The same particles and projection passes run in tests.
namespace FrontierRagdoll
{
    using FrontierRigIK::Dot;
    using FrontierRigIK::Length;
    using FrontierRigIK::Unit;

    enum EPoint
    {
        Belt, Chest, Helmet,
        HipL, LegL, BootL, ArmL, ForearmL, HandL,
        HipR, LegR, BootR, ArmR, ForearmR, HandR,
        Handle, Barrel, Points
    };
    constexpr int Stride=HipR-HipL;
    constexpr int Rate=100;
    constexpr double Dt=1./Rate;
    constexpr double Duration=2.4;

    template<class V> struct TBody
    {
        V P[Points],Prev[Points];
        struct FPlane { V N; double H; };
        FPlane Planes[9];
        int Surfaces=0,Steps=0;
        struct FLink { int A,B; double Min,Max; };
        FLink Links[40];
        int Constraints=0;
        double Radius[Points];
        static constexpr double Mass[Points]={
            16.,22.,6., 6.,7.,3.,5.,3.,2., 6.,7.,3.,5.,3.,2., 3.,2.
        };
        void Plane(V Normal,V Point)
        {
            if(Surfaces>=9 || Dot(Normal,Normal)<.99) return;
            const double Height=Dot(Normal,Point);
            for(int I=0;I<Surfaces;++I)
            {
                auto& S=Planes[I];
                if(Dot(S.N,Normal)>.997 && std::abs(S.H-Height)<2.)return;
            }
            Planes[Surfaces++]={Normal,Height};
        }

        // Supply actual animated joint positions before starting. Distances
        // are taken from the chosen mesh, including its weapon and armor.
        void Start(int Role,V Away,V Velocity,double Strength)
        {
            Steps=Constraints=0;
            const bool Heavy=Role==4 || Role==5;
            constexpr double Inertia[]={1.,1.09,.97,.94,.76,.83};
            const double Power=(.9+.32*Strength)*Inertia[Role];
            const V Kick=Unit(V(Away.X,Away.Y,0),V(-1,0,0))*Power;
            const V Drift=V(Velocity.X,Velocity.Y,0);
            const double Speed=Length(Drift);
            const double Lift=Velocity.Z>160.?160.:Velocity.Z;
            const V Run=Drift*(Speed>300.?90./Speed:.30)+V(0,0,Lift);
            auto Place=[&](int I,double R,double Impact,V Extras)
            {
                Radius[I]=R;
                Prev[I]=P[I]-(Run+Kick*Impact+Extras)*Dt;
            };
            auto Rod=[&](int A,int B)
            {
                const double D=Length(P[A]-P[B]);
                Links[Constraints++]={A,B,D,D};
            };
            auto Limit=[&](int A,int B,double Near,double Far)
            {
                Links[Constraints++]={A,B,Near,Far};
            };
            Place(Belt,18.,125.,V(0,0,-53));
            Place(Chest,Heavy?24.:21.,312.,V(0,0,18));
            Place(Helmet,16.,259.,V(0,0,24));
            Rod(Belt,Chest);
            Rod(Chest,Helmet);
            const double Neck=Length(P[Helmet]-P[Belt]);
            Limit(Belt,Helmet,Neck*.936,Neck*1.008);
            Rod(HipL,HipR);
            Rod(ArmL,ArmR);
            for(int J=0;J<=Stride;J+=Stride)
            {
                const double Sign=J?1.:-1.;
                Place(HipL+J,15.,121.,V(0,0,-58));
                Place(LegL+J,12.,24.,V(112,Sign*44,-18));
                Place(BootL+J,16.,-83.,V(-10,Sign*32,12));
                Place(ArmL+J,15.,290.+Sign*24,V(0,0,12));
                Place(ForearmL+J,10.,89.,V(-53,Sign*128,-65));
                Place(HandL+J,9.,31.,V(-12,Sign*160,-118));
                Rod(Belt,HipL+J);
                Rod(Chest,HipL+J);
                Rod(Chest,ArmL+J);
                Rod(Belt,ArmL+J);
                Rod(HipL+J,ArmL+J);
                Rod(HipL+J,LegL+J);
                Rod(LegL+J,BootL+J);
                Rod(ArmL+J,ForearmL+J);
                Rod(ForearmL+J,HandL+J);
                // Bend limits and soft self-contact at the ribcage.
                Limit(HipL+J,BootL+J,37.,95.4);
                Limit(ArmL+J,HandL+J,22.,68.);
                Limit(Chest,ForearmL+J,31.,100.);
                Limit(Chest,HandL+J,31.,120.);
                Limit(Chest,LegL+J,57.,130.);
                Limit(Belt,HandL+J,27.,155.);
            }
            Limit(LegL,LegR,22.,112.);
            Limit(BootL,BootR,19.,173.);
            Place(Handle,Heavy?14.:9.,52.,V(8,157,31));
            Place(Barrel,Heavy?13.:7.,7.,V(81,211,-37));
            Rod(Handle,Barrel);
        }

        void Step()
        {
            V From[Points];
            // Once the last airborne trajectory has landed, bleed residual
            // joint vibration before the frozen retry screen takes over.
            const double Damping=.995-.68*FrontierReaction::Smooth(float(Steps-176)/62.f);
            for(int I=0;I<Points;++I)
            {
                From[I]=P[I];
                const V Motion=P[I]-Prev[I];
                // Limit speed after initial overlap against nearby cover.
                const double Speed=Length(Motion);
                P[I]=P[I]+Motion*(Speed>12.?12./Speed:Damping)-V(0,0,FrontierReaction::Gravity*Dt*Dt);
            }
            for(int Pass=0;Pass<8;++Pass)
            {
                for(int K=0;K<Constraints;++K)
                {
                    const auto& L=Links[K];
                    const V D=P[L.B]-P[L.A];
                    const double Len=Length(D);
                    const double Target=Len>L.Max?L.Max:Len<L.Min?L.Min:Len;
                    if(Len==Target || Len<.00001)continue;
                    const V Delta=D*((Len-Target)/(Len*(Mass[L.A]+Mass[L.B])));
                    P[L.A]=P[L.A]+Delta*Mass[L.B];
                    P[L.B]=P[L.B]-Delta*Mass[L.A];
                }
                for(int I=0;I<Points;++I)
                {
                    for(int K=0;K<Surfaces;++K)
                    {
                        const auto& S=Planes[K];
                        const double Gap=Dot(P[I],S.N)-S.H-Radius[I];
                        if(Gap<0.) P[I]=P[I]-S.N*Gap;
                    }
                }
            }
            for(int I=0;I<Points;++I)
            {
                V Motion=P[I]-From[I];
                for(int K=0;K<Surfaces;++K)
                {
                    const auto& S=Planes[K];
                    if(Dot(P[I],S.N)-S.H-Radius[I]>.005)continue;
                    const double Impact=Dot(From[I]-Prev[I],S.N);
                    const double Bounce=Impact<-.73?-Impact*(I>=Handle?.24:.12):0.;
                    Motion=(Motion-S.N*Dot(Motion,S.N))*.68+S.N*Bounce;
                }
                Prev[I]=P[I]-Motion;
            }
            ++Steps;
        }
        void Advance(double Age)
        {
            const int Target=int((Age>Duration?Duration:Age)*Rate+.0001);
            while(Steps<Target)Step();
        }
    };
}
