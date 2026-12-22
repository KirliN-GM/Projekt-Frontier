#pragma once
#include <algorithm>
#include <cmath>

// Angles are in degrees. The same dead zone and rate are used for mouse-drag and touch.
namespace FrontierFlight
{
    inline float Pitch(float Current, float Stick, float Keys, bool Reset, bool Close, float Dt)
    {
        if (!Close || Reset) return 0.f;
        const float Axis = std::copysign(std::max(0.f,std::abs(Stick)-.12f)/.88f,Stick);
        return std::clamp(Current+std::clamp(Axis+Keys,-1.f,1.f)*70.f*std::clamp(Dt,0.f,.1f),-50.f,55.f);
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
