#pragma once
#include "FrontierFreighterDrive.h"

namespace FrontierFreighter
{
struct FLink
{
    FPoint Base;
    double Length,Pitch,Yaw;
};
inline FLink Link(const FPose& P,int J)
{
    const FHub& H=P.Hubs[J];
    const int S=J<3?-1:1;
    const auto A=P.Attached({Axle[J%3],S*47.,44.});
    const auto B=H.Center+Rotate({0.,-S*6.,0.},0.,H.Heading,0.);
    const auto D=B-A;
    return {A,std::sqrt(Dot(D,D)),std::atan2(D.Z,std::sqrt(D.X*D.X+D.Y*D.Y))/RadiansPerDegree,
        std::atan2(D.Y,D.X)/RadiansPerDegree};
}
// Unit-length longitudinal span, always stretched along local X.
template<class T> void Shaft(T& G)
{
    auto Ring=[&](double A,double B,double R,unsigned C){G.Tube({A,0.,0.},{B,0.,0.},R,R,C,16);};
    Ring(0.,1.,4.7,0x697780);
    Ring(.04,.40,7.5,0x303a42);
    Ring(.38,.44,8.,0xc86731);
    Ring(.73,.98,7.1,0x333d48);
    for(int I=0;I<5;++I)Ring(.70+I*.04,.725+I*.04,8.,0x192227);
}
}
