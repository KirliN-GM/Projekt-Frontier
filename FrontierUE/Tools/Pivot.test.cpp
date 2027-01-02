// Standalone C++17/20. Exercise the exact pivot controller used by FrontierRig.
#include "../Source/Frontier/FrontierPivot.h"
#include "../Source/Frontier/FrontierAvatarMotion.h"
#include "../Source/Frontier/FrontierRigIK.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <limits>

namespace
{
struct V
{
    double X,Y,Z;
    V(double X0,double Y0,double Z0): X(X0),Y(Y0),Z(Z0) {}
    V operator+(V B)const { return {X+B.X,Y+B.Y,Z+B.Z}; }
    V operator-(V B)const { return {X-B.X,Y-B.Y,Z-B.Z}; }
    V operator*(double S)const { return {X*S,Y*S,Z*S}; }
};

using FPose=FFrontierPivot::FPose;
constexpr double Rad=.017453292519943295;
int Contacts=0, Frames=0, Runs=0;
double Worst=0.,MinSide=100.,Peak=0.;

void Zero(const FPose& P)
{
    assert(P.Across==0. && P.Sink==0.);
    for(const auto& B:P.Boot) assert(B.Lift==0. && B.Yaw==0.);
}

V World(double X,double Y,double Angle)
{
    const double R=Angle*Rad, C=std::cos(R), S=std::sin(R);
    return {C*X-S*Y,S*X+C*Y,0.};
}

// Heel and toe must stay stationary on the same flat deck while both
// translations AND orientations of the supporting boot counter the actor.
void Run(double Rate,int Hz,int Role,bool Tailored,bool Braced,bool Reverse)
{
    using namespace FrontierRigIK;
    const bool Heavy=Role>=4, Wide=Heavy||Tailored;
    FFrontierPivot State;
    V Old[2][2]={{{0,0,0},{0,0,0}},{{0,0,0},{0,0,0}}};
    int Lifts[2]{};
    bool Contact[2]{};
    const double Dt=1./Hz;
    FPose P;
    for(int Frame=0;Frame<=5*Hz;++Frame)
    {
        const double Time=Frame*Dt;
        const double Travel=Time<1.6 ? Time : (Reverse?1.6-std::min(1.6,Time-1.6):1.6);
        const double Yaw=std::remainder(171.+Travel*Rate,360.);
        P=State.Advance(Dt,Yaw,true,true,Heavy);
        ++Frames;
        assert(P.Boot[0].Lift==0. || P.Boot[1].Lift==0.);
        assert(P.Sink>=0. && P.Sink<=2.21 && std::abs(P.Across)<=3.71);
        V Boots[2]={{0,0,0},{0,0,0}};
        for(int I=0;I<2;++I)
        {
            const auto& B=P.Boot[I];
            const double S=I?1.:-1.;
            assert(B.Lift>=0. && B.Lift<=7.601 && std::abs(B.Yaw)<=72.);
            if(B.Lift>0.)
            {
                if(Contact[I]) ++Lifts[I];
                assert(P.Across*S<=0.);
            }
            double X=-1.4-(Role==5?S*(8.+3.*Braced):0.);
            double Y=S*(FrontierAvatarMotion::Outward(0.,0.,0.,S)+(Wide?6.8:0.));
            B.Rotate(X,Y);
            MinSide=std::min(MinSide,Y*S);
            Boots[I]=V(X,Y,16.26+B.Lift);
            const auto Centre=World(X,Y,Yaw);
            for(int End=0;End<2;++End)
            {
                const auto Point=Centre+World(End?Toe:Heel,0.,Yaw+B.Yaw+5.*S);
                if(Contact[I] && B.Lift==0.)
                {
                    Worst=std::max(Worst,Length(Point-Old[I][End]));
                    ++Contacts;
                }
                Old[I][End]=Point;
            }
            Contact[I]=B.Lift==0.;
            Peak=std::max(Peak,B.Lift);
        }
        // Keep the skeleton in reach after lowering the belt as in Solve().
        V Hips(-2.,P.Across,(Role==5?108.75:110.8)-P.Sink);
        const V Hip[2]={{0.,-(Wide?13.8:10.436893),Wide?-1.:-.9708643},
                        {0.,Wide?13.8:10.436893,Wide?-1.:-.9708643}};
        const double Reach=48.35035+47.088-.25;
        for(int I=0;I<2;++I)
        {
            const auto D=Boots[I]-Hips-Hip[I];
            Hips.Z=LimitHeight(Hips.Z,Boots[I].Z-Hip[I].Z+std::sqrt(Reach*Reach-D.X*D.X-D.Y*D.Y));
        }
        for(int I=0;I<2;++I)
        {
            V End=Boots[I];
            const auto Knee=Bend(Hips+Hip[I],End,V(1.,I?.12:-.12,0.),48.35035,47.088);
            assert(Length(End-Boots[I])<1.e-7);
            assert(std::abs(Length(Knee-End)-47.088)<1.e-7);
            assert(std::abs(Length(Knee-Hips-Hip[I])-48.35035)<1.e-7);
        }
    }
    for(int I=0;I<2;++I)
        assert(Lifts[I]>0 && std::abs(P.Boot[I].Yaw)<=2. && P.Boot[I].Lift==0.);
    ++Runs;
}

void Transitions()
{
    FFrontierPivot State;
    constexpr double Dt=1./60.;
    const double Nan=std::numeric_limits<double>::quiet_NaN();
    Zero(State.Advance(Dt,0.,true,true,false));
    Zero(State.Advance(Dt,120.,true,true,false));
    Zero(State.Advance(Dt,120.,false,true,false));
    Zero(State.Advance(Dt,Nan,true,true,false));
    Zero(State.Advance(Nan,0.,true,true,false));
    Zero(State.Advance(.3,15.,true,true,false));
    Zero(State.Advance(0.,15.,true,true,false));
    for(bool Heavy:{false,true})
    {
        State.Reset();
        for(int I=0;I<100;++I)
        {
            const auto P=State.Advance(Dt,std::sin(I*.31)*1.6,true,true,Heavy);
            assert(P.Sink==0.);
        }
        State.Reset();
        for(int I=0;I<=25;++I) State.Advance(Dt,2.*I,true,true,Heavy);
        auto P=State.Advance(Dt,52.,true,false,Heavy);
        const double Start=std::abs(P.Boot[0].Yaw)+std::abs(P.Boot[1].Yaw);
        assert(Start>10.);
        // A one-frame translation must not cut a 105 ms release short.
        for(int I=0;I<10;++I)
        {
            const auto Next=State.Advance(Dt,52.,true,true,Heavy);
            for(int J=0;J<2;++J) {
                assert(std::abs(Next.Boot[J].Yaw)<=std::abs(P.Boot[J].Yaw));
                assert(Next.Boot[J].Lift<=P.Boot[J].Lift);
            }
            if(I==0) assert(std::abs(Next.Boot[0].Yaw)+std::abs(Next.Boot[1].Yaw)>.5*Start);
            P=Next;
        }
        Zero(P);
        for(int I=0;I<14;++I)State.Advance(Dt,52.+1.8*I,true,true,Heavy);
        // Jump, roll, first-person, scene change or death.
        Zero(State.Advance(Dt,81.,false,true,Heavy));
        Zero(State.Advance(Dt,-140.,true,true,Heavy));
    }
}
}
int main()
{
    Transitions();
    for(int Hz:{20,24,30,45,60,90,120,144})
    for(double Rate:{30.,90.,120.,180.,240.,360.})
    for(double Direction:{-1.,1.})
    for(int Role=0;Role<6;++Role)
    for(bool Tailored:{false,true})
    for(bool Braced:{false,true})
    for(bool Reverse:{false,true})
        Run(Direction*Rate,Hz,Role,Tailored,Braced,Reverse);
    std::printf("%d turns, %d poses, %d support samples. Peak lift %.2f cm, min signed lateral %.3f cm, max planar drift %.9g cm.\n",
                Runs,Frames,Contacts,Peak,MinSide,Worst);
    std::fflush(stdout);
    assert(Peak>7.5 && MinSide>0. && Worst<1.e-6);
    std::puts("PASS: stationary turns, reversal, wrap, fading, discontinuities and two-link reach.");
}
