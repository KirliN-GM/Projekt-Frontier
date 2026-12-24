// Standalone C++17 checks of the exact acquisition, aiming and motion rules.
#include "../Source/Frontier/FrontierAim.h"
#include "../Source/Frontier/FrontierFlight.h"
#include "../Source/Frontier/FrontierMotion.h"
#include <cassert>
#include <cstdio>

namespace
{
    struct V
    {
        double X,Y,Z;
        V operator-(V Other) const { return {X-Other.X,Y-Other.Y,Z-Other.Z}; }
        double Size() const { return std::sqrt(X*X+Y*Y+Z*Z); }
        V Ray() const { const double N=Size(); return {X/N,Y/N,Z/N}; }
    };
}

int main()
{
    using namespace FrontierAim;
    int Queries=0;
    const auto Clear=[&](){ ++Queries; return true; };
    const auto Blocked=[&](){ ++Queries; return false; };
    FSelection A(None);
    assert(!A.Consider(0,false,3,2000,1,Clear));
    assert(!A.Consider(1,true,2001,2000,1,Clear));
    assert(!A.Consider(2,true,-1,2000,1,Clear));
    assert(Queries==0 && A.Target==None);
    assert(!A.Consider(2,true,400,2000,1,Blocked));
    assert(A.Consider(3,true,2000,2000,1,Clear));
    assert(!A.Consider(Device,true,500,2000,1,Clear));
    assert(Queries==2 && A.Target==3);
    assert(A.Consider(4,true,750,2000,-1,Clear));
    FSelection B(A.Target);
    assert(B.Consider(4,true,800,2000,1,Clear));
    assert(!B.Consider(2,true,790,2000,1,Clear));
    assert(B.Consider(2,true,340,2000,1,Clear));
    FSelection C(B.Target);
    assert(!C.Consider(2,true,310,2000,1,Blocked));
    assert(C.Consider(Device,true,350,2000,1,Clear));
    assert(C.Consider(Boss,true,1600,2000,1,Clear));
    assert(C.Target==Boss);

    // One scene with four distinct answers. Resolve ties consistently even
    // if spawn order changes. An explicit priority overrides an old lock.
    struct Candidate { double Distance,Facing,HP,Threat; };
    const Candidate Targets[]={
        {450,0,1,0},{660,.8,.35,3},{890,.8,1,5},{550,1,1,0}
    };
    const int Expected[]={3,0,1,2};
    int Priorities=0, Order[]={0,1,2,3};
    do
    {
        for (int Mode : {Balanced,Nearest,LowestHealth,HighestThreat})
        {
            FSelection Pick(Mode==Balanced ? None : 3,Mode);
            assert(Pick.Consider(Device,true,50,900,1,Clear));
            for (int Id:Order)
            {
                const auto& T=Targets[Id];
                Pick.Consider(Id,true,T.Distance,900,T.Facing,Clear,T.HP,T.Threat);
            }
            assert(!Pick.Consider(4,true,20,900,1,Blocked,.01,100));
            assert(!Pick.Consider(4,false,20,900,1,Clear,.01,100));
            assert(!Pick.Consider(4,true,901,900,1,Clear,.01,100));
            assert(!Pick.Consider(Device,true,1,900,1,Clear,.01,100));
            assert(Pick.Target==Expected[Mode]);
            ++Priorities;
        }
    } while (std::next_permutation(Order,Order+4));
    FSelection Danger(1,HighestThreat);
    assert(Danger.Consider(1,true,250,1000,1,Clear,1,ThreatScore(8,false)));
    assert(Danger.Consider(2,true,900,1000,-1,Clear,1,ThreatScore(0,true)));
    assert(!Danger.Consider(3,true,960,1000,-1,Clear,1,ThreatScore(0,true)));
    FSelection Invalid(None,77);
    assert(Invalid.Consider(0,true,450,1000,0,Clear));
    assert(Invalid.Consider(3,true,550,1000,1,Clear));
    const TTarget<V> Screen{{500,0,0},60,180};
    assert(Screen.InFrontOf({0,0,123},{1,0,0},840));
    assert(!Screen.InFrontOf({0,0,123},{1,0,0},440));
    assert(!Screen.InFrontOf({0,0,123},{0,1,0},840));
    assert(!Screen.InFrontOf({0,0,300},{1,0,0},840));

    int Cases=0;
    for (double Scale : {.46,.505,.55,.56,1.})
    for (double Offset : {-180.,0.,180.,450.})
    for (int Distance=300;Distance<=5000;Distance+=10)
    {
        const V From{0,0,123};
        const TTarget<V> Body{{double(Distance),50,Offset},130*Scale,380*Scale};
        const V Ray=(V{double(Distance),50,Offset+.57*Body.Height}-From).Ray();
        const auto R=From-Body.Base;
        const double Actual=Body.Contact(From,Ray,6000.);
        const double Damage=FrontierFlight::BossHit(R.X/Scale,R.Y/Scale,R.Z/Scale,
            Ray.X,Ray.Y,Ray.Z,6000./Scale)*Scale;
        assert(Actual>=0. && std::abs(Actual-Damage)<1.e-6);
        assert(Body.Contact(From,Ray,Actual-.01)<0.);
        assert(Body.Contact(From,Ray,Actual+.01)>=0.);
        ++Cases;
    }

    assert(Turn(-358.,.016)==2. && Turn(358.,.016)==-2.);
    for (int Rate : {15,30,60,90,120})
    {
        FFrontierMotion Motor;
        FFrontierMotion::FInput Input;
        Input.bMoveHeld=true;
        Input.StickRight=1;
        double Yaw=0.;
        for (int Frame=0;Frame<Rate;++Frame)
        {
            const double R=Yaw*3.141592653589793/180.;
            Input.FacingX=float(std::cos(R));
            Input.FacingY=float(std::sin(R));
            const auto Move=Motor.Step(1.f/Rate,Input);
            assert(Move.X*Move.X+Move.Y*Move.Y>.95f);
            assert(std::abs(Move.X*Input.FacingX+Move.Y*Input.FacingY)<1.e-4);
            const double Change=Turn(179.-Yaw,1./Rate);
            assert(std::abs(Change)<=300./Rate+.0001);
            Yaw+=Change;
        }
        assert(std::abs(Yaw-179.)<1.e-6);
    }

    int Leads=0;
    for (int Role=0;Role<5;++Role)
    for (int Frame=0;Frame<1800;++Frame)
    {
        const V From{0,0,450};
        const double Speed=Role==0 ? 4000.:Role>=3 ? 0.:2000.;
        const auto Lane=[&](double Ahead)
        {
            const double T=Frame/60.+Ahead;
            return V{1400,700+287*std::sin(1.31*T),750+100*std::sin(.92*T)};
        };
        const V Choice=Lead(From,Speed,Lane);
        const double Arrival=Speed>0 ? (Choice-From).Size()/Speed:0.;
        assert((Choice-Lane(Arrival)).Size()<1.);
        ++Leads;
    }
    std::printf("PASS: locks, obstacles, objective, boss, %d priority cases, %d ray comparisons, 5 movement rates, %d intercepts\n",Priorities,Cases,Leads);
}
