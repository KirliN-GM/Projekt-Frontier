// Standalone regression for the tracks used by FFrontierRig::Solve.
// The transform test Frontier.Data.ArmContact runs in the UE automation suite.
#include "../Source/Frontier/FrontierSecondaryMotion.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace
{
using namespace FrontierSecondaryMotion;
constexpr double Rates[]={5.5,8.,10.125,12.2474487,31.5238005,2.4};
constexpr int Roles=int(sizeof(Rates)/sizeof(Rates[0]));
static_assert(Roles==int(sizeof(Characters)/sizeof(Characters[0])));
using Values=std::array<double,19>;
Values Tracks(const FLayer& L)
{
    return {L.Nod,L.Look,L.Bank,
        L.Arm[0].Pitch,L.Arm[0].Yaw,L.Arm[0].Swivel,L.Arm[1].Pitch,L.Arm[1].Yaw,L.Arm[1].Swivel,
        L.Panel[0].Pitch,L.Panel[0].Yaw,L.Panel[0].Roll,L.Panel[0].HemPitch,L.Panel[0].HemRoll,
        L.Panel[1].Pitch,L.Panel[1].Yaw,L.Panel[1].Roll,L.Panel[1].HemPitch,L.Panel[1].HemRoll};
}

void Boundaries(int Role)
{
    FFrontierGait Gait;
    Gait.Speed=.95f;
    Gait.Forward=.85f;
    Gait.Side=.45f;
    Gait.Turn=.53f;
    Gait.Brace=.6f;
    const auto Layer=[&](double Length,double Breath,double Loose=0.,double Weight=1.)
    {
        return Sample(Role,Gait,Length,Rates[Role],Breath,.45,Loose,Weight);
    };
    // Longer lever arms shift the supporting elbow. Breathing remains
    // visible through the shoulder even when the weapon is braced.
    assert(Layer(96.,0.).Arm[0].Swivel<Layer(34.,0.).Arm[0].Swivel);
    assert(Layer(77.,1.).Arm[1].Pitch<Layer(77.,-1.).Arm[1].Pitch);
    const auto Released=Layer(77.,1.,1.);
    assert(Released.Arm[0].Swivel==0 && Released.Arm[0].Pitch==0 && Released.Arm[0].Yaw==0);
    for(double X:Tracks(Layer(77.,1.,0.,0.))) assert(X==0.);
    Gait.Phase=0;
    const auto First=Tracks(Layer(68.,.66));
    Gait.Phase=1;
    const auto Last=Tracks(Layer(68.,.66));
    for(std::size_t I=0;I<First.size();++I) assert(std::abs(First[I]-Last[I])<1.e-10);
    // Opposed upper panels lead their lower attachment, even in a short coat.
    Gait.Turn=Gait.Brace=0;
    Gait.Phase=.5f;
    const auto Swing=Layer(68.,0.);
    assert(Swing.Panel[0].Pitch>0 && Swing.Panel[0].Pitch==-Swing.Panel[1].Pitch);
    assert(Swing.Panel[0].HemPitch>Swing.Panel[0].Pitch);
    Gait.Speed=0;
    assert(Layer(68.,0.).Panel[0].HemPitch==0.);
    assert(Ring(.105,.032,.5)>Ring(.105,.108,.5));
    assert(Ring(.348,.108,.5)<0. && Ring(.895,.108,.5)==0.);
}

int Exercise(int Role,int Hz,double Barrel)
{
    FFrontierGait G;
    const float Dt=1.f/Hz;
    const int Period=std::max(1,int(std::ceil(Hz/Rates[Role])));
    int N=0;
    for(int Frame=0;Frame<Hz*12;++Frame)
    {
        const double T=double(Frame)/Hz;
        const double A=std::sin(T*3.1)*2.1;
        const float Speed=T>1. && T<8. ? 485.f:0.f;
        const bool Jump=T>=2. && T<2.7;
        const bool Dodge=T>=4. && T<4.85;
        G.Fired=Frame>=5*Hz && Frame<7*Hz && Frame%Period==0;
        const double Reload=FrontierAvatarMotion::Phase(9.-T,1.75);
        const auto Feed=FrontierAvatarMotion::Reload(Role,Role==3,Reload,0.);
        G.Advance(Dt,float(std::cos(A))*Speed,float(std::sin(A))*Speed,Speed,485.f,float(std::cos(A)),
            !Jump,Dodge,Role>=4,float(std::max(0.,9.-T)),float((2.35-T)/.35));
        const auto Idle=FrontierAvatarMotion::Idle(Role,T,T);
        const double Breath=Idle.Breath*(1.-G.Speed)*(1.-G.Air);
        const auto Pose=Sample(Role,G,Barrel,Rates[Role],Breath,Feed.Hold,0.,Dodge?0.:1.);
        for(double X:Tracks(Pose)) assert(std::isfinite(X) && std::abs(X)<18.);
        for(const auto& Arm:Pose.Arm)
        {
            assert(std::abs(Arm.Pitch)<4.);
            assert(std::abs(Arm.Yaw)<3.);
            assert(std::abs(Arm.Swivel)<14.);
        }
        // Further layers and extra viewport captures cannot consume any event.
        const auto Repeat=Sample(Role,G,Barrel,Rates[Role],Breath,Feed.Hold,0.,Dodge?0.:1.);
        assert(Tracks(Repeat)==Tracks(Pose));
        ++N;
    }
    return N;
}

void Shot(int Role)
{
    FFrontierGait G;
    const double Rate=Rates[Role];
    const auto Arm=[&](){return Sample(Role,G,74.,Rate,0.,0.,0.,1.).Arm[1].Swivel;};
    const double Base=Arm();
    G.Fired=true;
    G.Advance(.005f,0,0,0,480,0,true,false,Role>=4,0);
    // Isolate recoil from the slower pressure response. A rotary weapon
    // uses continuous torque while the other five have a discrete impulse.
    const double Span=Rate>4. ? .96/Rate:.24;
    G.Advance(float(.30*Span),0,0,0,480,0,true,false,Role>=4,0);
    G.Brace=0;
    assert(Arm()>Base);
    G.Spin=0;
    if(Role==4) assert(Arm()==Base);
    else assert(Arm()>Base);
    G.Advance(float(.46*Span),0,0,0,480,0,true,false,Role>=4,0);
    G.Spin=G.Brace=0;
    if(Role!=4) assert(Arm()<Base);
    for(int I=0;I<240;++I) G.Advance(.01f,0,0,0,480,0,true,false,Role>=4,0);
    assert(std::abs(Arm()-Base)<1.e-5);
}
}

int main()
{
    int Poses=0;
    for(int Role=0;Role<Roles;++Role)
    {
        Boundaries(Role);
        Shot(Role);
        for(int Hz:{15,24,30,60,90,120,144,240})
            for(double Barrel:{34.,59.,88.}) Poses+=Exercise(Role,Hz,Barrel);
    }
    for(int Bad:{-1,Roles}) for(double X:Tracks(Sample(Bad,{},49.,5.,1.,1.,0.,1.))) assert(X==0.);
    std::printf("PASS: %d poses, %d roles, 8 frame rates, 3 barrel lengths, phase and recoil checks\n",Poses,Roles);
}
