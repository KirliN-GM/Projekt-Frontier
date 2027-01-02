#pragma once
#include "FrontierFreighterMesh.h"

// Visual suspension for the surveyed Khepri corridor only. No ticks, random
// state, collision, saves or gameplay authority. Depth alone reconstructs a
// frame after a stop, culling, a late join or restoring an escort checkpoint.
namespace FrontierFreighter
{
inline constexpr double Radius=36.5;
inline constexpr double Axle[3]={-122.,-43.,116.};
inline constexpr double TrackHalf=94.;
inline double Limit(double V,double A,double B){return V<A?A:V>B?B:V;}
struct FHub
{
    FPoint Center;
    double Heading=0.,Spin=0.,Travel=0.;
};
struct FPose
{
    FPoint Origin;
    double Yaw=0.,Pitch=0.,Roll=0.;
    FHub Hubs[6];
    FPoint Attached(FPoint Local) const {return Origin+Rotate(Local,Pitch,Yaw,Roll);}
};

// FCO5 ground hull top faces in centimetres (not the rounded navigation
// stations in FCR5). Contiguous panels on the same line are coalesced.
// The test compares these against Colony02.bin including half-cm overlaps.
inline double Deck(double X)
{
    return 515.-.1609375*(Limit(X-6300.,0.,1800.)+Limit(X-6500.,0.,1400.));
}
// The shipped mesh has layered strips and chevrons up to ten cm
// above the physical road. Only the surveyed low relief is brought
// closer to the deck. Preserve ordering, the collision file and the
// rest of the map. All faces sharing the same point move together.
inline double RoadDetail(double X,double Y,double Z)
{
    if(X<4550. || X>10900.)return Z;
    const double Floor=Deck(X), H=Z-Floor;
    if(H<=0. || H>=15.)return Z;
    const bool Bridge=X>=6290. && X<=8110. && Y>=180. && Y<=840.;
    const bool Paint=X>=5398. && X<=5602. && Y>=35. && Y<=240. && std::abs(H-5.3)<.1;
    // The thin brown ribbons are at metre stations and about
    // 2.3 cm above the deck. Do not lower unrelated ground props.
    const bool Ribbon=std::abs(H-2.3)<.06 && std::abs(std::remainder(X,100.))<.01 &&
        Y>=-850. && Y<=930.;
    const bool EntryBars=X>=6139. && X<=6274. && Y>=280. && Y<=740. && std::abs(H-3.2)<.06;
    if(!Bridge && !Paint && !Ribbon && !EntryBars)return Z;
    const double Strength=Limit((15.-H)/4.,0.,1.);
    return Z-.92*H*Strength;
}
inline double Support(double X,double Yaw)
{
    // Highest permissible contact over the lower rolling arc, also valid
    // when the tangent would lie beyond a crest or inside a valley.
    constexpr double Edge[]={4500.,6300.,6500.,7900.,8100.,11000.};
    const double C=std::cos(Yaw*RadiansPerDegree);
    double Height=-1.e6;
    for(int I=0;I<5;++I)
    {
        const double A=Edge[I],B=Edge[I+1];
        if(X+Radius+.5<A || X-Radius-.5>B)continue;
        const double S=(Deck(B)-Deck(A))/(B-A), Extra=.5/std::sqrt(1.+S*S);
        const double K=S*C;
        const double Tangent=Radius*K/std::sqrt(1.+K*K);
        const double U=Limit(Tangent,(A-X-Extra)/C,(B-X+Extra)/C);
        if(std::abs(U)>Radius)continue;
        const double H=Deck(A)+S*(X-A)+K*U+std::sqrt(Radius*Radius-U*U);
        if(H>Height)Height=H;
    }
    return Height;
}

class FDrive
{
    static constexpr int Count=1201;
    static constexpr double Start=47.,End=107.,PerMetre=20.;
    struct FSample
    {
        FPoint Pivot;
        double Yaw=0.,Pitch=0.;
        FPoint Axes[6];
        double Head[6]{},Dist[6]{};
    };
    FSample Samples[Count]{};
    static double Mix(double A,double B,double T){return A+(B-A)*T;}
public:
    // The production road callback returns centimetres for a depth in m.
    // Read it only while building the immutable track. Five-cm stations
    // avoid integrating spin from a variable or skipped rendering delta.
    template<class RoadFn>
    explicit FDrive(RoadFn Road)
    {
        for(int I=0;I<Count;++I)
        {
            FSample& S=Samples[I];
            const double D=Start+I/PerMetre;
            const auto P=Road(D),A=Road(D-1.30),B=Road(D+1.30);
            S.Pivot={P.X,P.Y,0.};
            S.Yaw=std::atan2(B.Y-A.Y,B.X-A.X)/RadiansPerDegree;
            const double C=std::cos(S.Yaw*RadiansPerDegree);
            S.Pitch=std::atan2(Deck(P.X+116.*C)-Deck(P.X-122.*C),238.)/RadiansPerDegree;
            // Keep the wheelbase constant on a steady grade.
            for(int Pass=0;Pass<2;++Pass)
            {
                const double L=std::cos(S.Pitch*RadiansPerDegree)*238.;
                S.Pitch=std::atan2(Deck(P.X+L*116./238.*C)-Deck(P.X-L*122./238.*C),L)/RadiansPerDegree;
            }
            for(int J=0;J<6;++J)
                S.Axes[J]=S.Pivot+Rotate({Axle[J%3],J<3?-TrackHalf:TrackHalf,0.},S.Pitch,S.Yaw,0.);
        }
        for(int I=0;I<Count;++I)
        {
            FSample& S=Samples[I];
            for(int J=0;J<6;++J)
            {
                // Smooth heading over the footprint. A tight tandem has
                // mechanical stops before the neighbouring treads touch.
                const auto D=Samples[I+7<Count?I+7:Count-1].Axes[J]-Samples[I>=7?I-7:0].Axes[J];
                const double Target=std::atan2(D.Y,D.X)/RadiansPerDegree;
                S.Head[J]=S.Yaw+Limit(Target-S.Yaw,-17.,17.);
                S.Axes[J].Z=Support(S.Axes[J].X,S.Head[J]);
                if(I>0)
                {
                    const auto Delta=S.Axes[J]-Samples[I-1].Axes[J];
                    S.Dist[J]=Samples[I-1].Dist[J]+std::sqrt(Dot(Delta,Delta));
                }
            }
        }
    }

    FPose At(double Depth) const
    {
        const double Index=(Limit(std::isfinite(Depth)?Depth:Start,Start,End)-Start)*PerMetre;
        const int I=Index>=Count-1?Count-2:int(Index);
        const double T=Index-I;
        const auto& A=Samples[I]; const auto& B=Samples[I+1];
        FPose P;
        P.Yaw=Mix(A.Yaw,B.Yaw,T);
        FPoint Center=A.Pivot+(B.Pivot-A.Pivot)*T;
        double XZ=0.,XX=0.,YZ=0.;
        constexpr double Mean=(Axle[0]+Axle[1]+Axle[2])/3.;
        for(int J=0;J<6;++J)
        {
            auto& H=P.Hubs[J];
            H.Center=A.Axes[J]+(B.Axes[J]-A.Axes[J])*T;
            H.Heading=Mix(A.Head[J],B.Head[J],T);
            H.Center.Z=Support(H.Center.X,H.Heading);
            H.Spin=-Mix(A.Dist[J],B.Dist[J],T)/(Radius*RadiansPerDegree);
            Center.Z+=H.Center.Z/6.;
            const double X=Axle[J%3]-Mean;
            XZ+=X*H.Center.Z;
            XX+=X*X;
            YZ+=(J<3?-1.:1.)*H.Center.Z;
        }
        // Least-squares chassis across all six springs. Keep the hub
        // motion independent on the breakover rather than tilting a rigid rig.
        P.Pitch=std::asin(Limit(XZ/XX,-.6,.6))/RadiansPerDegree;
        P.Roll=-std::asin(Limit(YZ/(6.*TrackHalf*std::cos(P.Pitch*RadiansPerDegree)),-.25,.25))/RadiansPerDegree;
        Center.Z-=Mean*std::sin(P.Pitch*RadiansPerDegree);
        P.Origin=Center-Rotate({0,0,Radius},P.Pitch,P.Yaw,P.Roll);
        for(int J=0;J<6;++J)
        {
            auto& H=P.Hubs[J];
            H.Travel=H.Center.Z-P.Attached({Axle[J%3],J<3?-TrackHalf:TrackHalf,Radius}).Z;
        }
        return P;
    }
};
}
