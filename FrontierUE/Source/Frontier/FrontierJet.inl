#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Each layer samples the pressure field at a different transit time.
// No per-frame RNG, so the flight looks the same at different frame rates.
namespace FrontierJet
{
inline double Pulse(double Time,unsigned Stream)
{
    const int Left=int(std::floor(Time));
    const double F=Time-Left;
    auto Sample=[Stream](int I)
    {
        std::uint32_t N=std::uint32_t(I)*0x9E3779B9u+Stream*0x85EBCA6Bu;
        N^=N>>16;
        N*=0x7FEB352Du;
        N^=N>>15;
        return double(N&65535u)/32767.5-1.;
    };
    const double A=Sample(Left),B=Sample(Left+1);
    return A+(B-A)*F*F*(3.-2.*F);
}
inline double Pressure(double T,unsigned J)
{
    return 1.+.15*Pulse(T*7.7,J*11+3)+.12*Pulse(T*19.7,J*11+4)+.065*Pulse(T*32.1,J*11+7);
}

// Six square tiles. Density and linear temperature live in the texture,
// not in opaque triangles. UVs stay half a texel away from adjacent tiles.
enum class EField { Column, Mixing, Thread, Throat, Haze, Foot, Count };
constexpr int Extent=128;
constexpr int AtlasWidth=Extent;
constexpr int AtlasHeight=Extent*int(EField::Count);
struct FSample { double R,G,B,A; };
inline double Fade(double A,double B,double X)
{
    const double T=std::clamp((X-A)/(B-A),0.,1.);
    return T*T*(3.-2.*T);
}

// Coherent noise stretched into the direction of flow. Only used while
// baking the transient texture. Keep the high frequencies out of the mesh.
inline double Grain(double X,double Y)
{
    const int Row=int(std::floor(Y));
    const double K=Fade(0.,1.,Y-Row);
    return Pulse(X,unsigned(Row))*(1.-K)+Pulse(X,unsigned(Row+1))*K;
}
inline FSample Field(EField Type,double X,double T)
{
    const double Y=2.*T-1.;
    if (Type==EField::Haze || Type==EField::Foot || Type==EField::Throat)
    {
        const double R=std::sqrt(X*X+Y*Y);
        if (Type==EField::Throat)
        {
            // Glowing nozzle rim and radial hot streaks between the vanes.
            const double Band=Fade(.66,.79,R)*(1.-Fade(.83,.94,R));
            const double Blade=.5+.5*std::cos(24.*std::atan2(Y,X)+1.4*R);
            return {1.,.75-Band*(.39+.22*Blade),.42-.41*Band,1.-Fade(.83,.998,R)};
        }
        const bool Deck=Type==EField::Foot;
        const double A=std::exp(-(Deck?4.7:5.8)*R*R)*(1.-Fade(.72,1.,R));
        return {.96,Deck?.177:.12,.009,A*(Deck?.38:.183)};
    }
    const double A=std::abs(X);
    if (A>=.995 || T>=.998) return {1.,.12,.01,0.};
    // Stretch a soft eddy into the exhaust before carving the finer rim.
    // The cool fringe dissolves first, leaving rounded, detached billows.
    const double Drift=Grain(3.8*X+7.,6.1*T+4.);
    const double Swirl=X+.18*Drift;
    const double N=.42*Drift+.33*Grain(8.7*Swirl+13.,13.*T+1.)+.24*Grain(18.*Swirl,23.*T+8.)+
        .13*Grain(37.*Swirl+5.,43.*T)+.09*Grain(62.*Swirl,67.*T+14.);
    if(Type==EField::Thread)
    {
        const double Dist=std::abs(X+.23*N);
        const double Glow=std::exp(-3.7*Dist*Dist);
        const double Fold=std::exp(-13.*Dist*Dist);
        const double Tint=Fold*(1.-T);
        const double Edge=(1.-Fade(.68,.995,A))*(1.-Fade(.83,.995,T));
        const double Dense=std::clamp(.65+.83*N+.10*std::cos(T*26.+Drift),.14,1.);
        return {.96,.063+.12*Tint+.03*N,.007+.014*Tint,
            (.29*Glow+.24*Fold)*Dense*Fade(.04,.23,T)*(1.-Fade(.50,.99,T+.14*N))*Edge};
    }
    const bool Core=Type==EField::Column;
    const double Dist=A+N*(.062+.46*T);
    const double U=T+.205*N*T;
    const double Dense=1.-Fade(.55-.38*U,.90-.12*U,Dist);
    const double End=1.-Fade(Core?.33:.31,Core?.92:.996,U);
    const double Hot=1.-Fade(.14,.68,U+.48*Dist+.093*N);
    const double Cell=.06*std::cos(25.*T+2.7*N);
    const double Density=Dense*End*(1.-Fade(.86,.993,A))*(1.-Fade(.81,.994,T));
    if(Core)
        return {1.,.082+.74*Hot,.008+.55*Hot*Hot,Density*std::clamp(.97+Cell+.26*N,.45,1.)};
    return {.99,.054+.18*Hot,.006+.016*Hot,
        std::clamp(.64+.55*N+Cell,.1,1.)*Density*Fade(0.,.12,T)};
}

// The front of the cylindrical jet is swept around its axis from far to
// near. Each layer has thickness, curvature and a separate noise phase.
// The last sheets simulate hot streaks peeling away in the shear layer.
struct FProfile
{
    int Rows,Columns,Threads;
    constexpr int Points() const { return (2*Columns+Threads*2)*Rows; }
    constexpr int Faces() const { return (2*(Columns-1)+Threads)*2*(Rows-1); }
};
constexpr FProfile Flight{21,7,5},Handheld{15,5,3},Distant{6,3,0};
struct FSlice
{
    double Distance,Across,Depth,Width,Curve,Along;
};
inline FSlice Slice(double Time,unsigned Jet,int Layer,double T,double Impact)
{
    const unsigned Seed=Jet*127+13;
    const double Flow=Time*10.6-4.1*T;
    const double Bend=Pulse(Flow,Seed),Lift=Pulse(Flow,Seed+1);
    const double Ripple=Pulse(Flow*2.35,Seed+2);
    const double Wave=Pulse(Flow-1.6*Layer,Seed+3+Layer);
    const double Roll=T*T*Impact;
    const double Drag=T*(.08+.31*T);
    const double Offset=Drag*(Bend+.31*Ripple);
    const double Depth=Drag*Lift;
    // UV advection is bounded at the mouth and at the tip, even on a
    // short column under a hovering aircraft.
    const double Along=T+.20*T*(1.-T)*Wave;
    if(Layer<2)
    {
        const bool Core=Layer==1;
        const double Wavelet=.065*std::cos(25.*T+1.8*Bend)+.19*Wave+.17*Ripple;
        const double Radius=(Core?1.18:1.55)*(1.-(Core?.39:.09)*T+Wavelet*T)+Roll*Roll*.61;
        return {T,Offset+(Core?0.:.19*T*Wave),Depth,Radius,Core?.79:-.47,Along};
    }
    const unsigned Stream=Seed+Layer*11;
    const double Fold=Pulse(Time*6.4-2.6*T,Stream+2);
    const double A=Layer*2.4+Jet*3.1+Time*1.35+T*(1.75+.71*Fold);
    const double Spread=.63+.165*T+.27*T*Fold+Roll*Roll*.61;
    const double Length=.83+.115*Pulse(7.7*Time,Stream)+.05*Pulse(17.2*Time,Stream+1);
    const double StrandWidth=(Layer%2?.28:.49)*(.86+.27*Wave+.16*Ripple);
    return {T*(Length+Impact*(1.-Length)),Offset*.73+Spread*std::cos(A),
        Depth+.76*Spread*std::sin(A),StrandWidth,0.,Along};
}
}
