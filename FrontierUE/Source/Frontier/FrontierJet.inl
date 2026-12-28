#pragma once

#include "FrontierFlight.h"
#include "FrontierLanding.inl"
#include <cstdint>

// Local +X follows the engine axis. Each layer samples the same continuous
// pressure field at a different point in time as hot gas leaves the bell.
// No per-frame RNG, so the flight looks the same at different frame rates.
namespace FrontierJet
{
using V=FrontierLanding::FSitePoint;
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

constexpr int Streams=6;
constexpr int Sides(int Layer){return Layer?6:16;}
constexpr int Rings(int Layer){return Layer?6:11;}
constexpr int Vertices=Sides(0)*Rings(0)+(Streams-1)*Sides(1)*Rings(1);
constexpr int Triangles=2*(Sides(0)*(Rings(0)-1)+(Streams-1)*Sides(1)*(Rings(1)-1));

// The main plume is surrounded by five shorter twisting tongues, each
// shearing from a different part of its surface. Keep their roots embedded.
template<class Writer> void Flow(Writer&& Emit,double Time,unsigned Jet,double Reach,double Radius,double Impact)
{
    const unsigned Seed=Jet*127+13;
    const double Base=Jet*1.892+Time*1.75;
    for(int Layer=0;Layer<Streams;++Layer)
    {
        const unsigned Id=Seed+Layer*8;
        const bool Core=Layer==0;
        const double Length=Core?1.:.65+.21*Pulse(Time*9.,Id)+.08*Pulse(Time*24.,Id+1);
        const double Phase=Base+Layer*FrontierLanding::Turn/(Streams-1)+.46*Pulse(Time*5.7,Id+2);
        const int M=Sides(Layer),Rows=Rings(Layer);
        for(int Row=0;Row<Rows;++Row)
        {
            const double T=double(Row)/(Rows-1);
            const double Path=Length+Impact*(.93-Length);
            const double U=Core?T:.048+T*Path;
            const double Adv=Time*14.8-3.1*U;
            const double Q=Pulse(Adv,Id+3),W=Pulse(Adv,Id+4);
            const double A=Phase+U*(1.9+Q*.66);
            const double Drift=Core?0.:.57+.21*T+.21*W*T+Impact*T*T*T*(1.00+.18*Q);
            const double Offset=(.34-.18*Impact)*U;
            const double Y=Offset*Pulse(Adv,Seed+5)+Drift*std::cos(A);
            const double Z=Offset*Pulse(Adv,Seed+6)+Drift*std::sin(A);
            const double Cell=.11*std::sin(17.*U+.9*W)+.21*Q;
            const double Foot=Impact*std::pow(T,4.);
            const double Width=Core?.012+(1.-T)*(.98+Cell*T)+.26*Foot:
                .008+(.25+.082*Q+.24*Foot)*(1.-T*T);
            const double Hot=std::clamp(1.03-U*(Core?1.:1.38)+.12*Q+.41*Foot,0.,1.);
            for(int K=0;K<M;++K)
            {
                const double Angle=K*FrontierLanding::Turn/M;
                const double Fringe=std::sin(Angle*3.+Adv+Phase)+.55*std::sin(Angle*5.-Adv*2.);
                const double R=Width*(1.+.24*T*Fringe);
                const double Bend=1.+.045*T*Fringe*(1.-Impact);
                const double Axial=U*Bend;
                const V P(Axial*Reach,(Y+R*std::cos(Angle))*Radius,(Z+R*std::sin(Angle))*Radius);
                Emit(P,Core,Hot,Fringe);
            }
        }
    }
}
}
