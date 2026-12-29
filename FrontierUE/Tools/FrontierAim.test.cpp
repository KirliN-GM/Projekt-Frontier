// Standalone C++17 checks of the exact acquisition, aiming and motion rules.
#include "../Source/Frontier/FrontierAim.h"
#include "../Source/Frontier/FrontierEncounterRules.h"
#include "../Source/Frontier/FrontierDuel.h"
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
    constexpr auto Phone=FProjection::From(1458,698,1536,698,0,0,78,0);
    static_assert(Phone.X(729)+78>767.999 && Phone.X(729)+78<768.001 && Phone.Y(349)==349);
    int ProjectedPoints=0;
    for (double Width:{1280.,1536.,2400.})
    for (double Height:{698.,720.,1080.})
    for (double Left:{0.,64.,78.})
    for (double Right:{0.,16.,78.})
    for (double Top:{0.,21.})
    for (double Bottom:{0.,11.})
    for (double Origin:{0.,40.})
    {
        const double W=Width-Left-Right,H=Height-Top-Bottom;
        const auto Screen=FProjection::From(W,H,Width,Height,Origin,Origin,Origin+Left,Origin+Top);
        for (double X:{.03,.22,.45,.5,.75,.98})
        for (double Y:{.02,.37,.5,.88,.99})
        {
            assert(std::abs(Screen.X(W*X)+Origin+Left-(Origin+Width*X))<1.e-8);
            assert(std::abs(Screen.Y(H*Y)+Origin+Top-(Origin+Height*Y))<1.e-8);
            ++ProjectedPoints;
        }
    }
    const auto Tank=[](double Side,double Z,double Limit=500.)
    {
        return TankContact(V{-265,Side,Z},V{1,0,0},Limit,V{0,0,0});
    };
    assert(Tank(0,100)==211. && Tank(0,100,210)<0. && Tank(0,100,211)==211.);
    assert(Tank(0,100,0)<0. && Tank(0,227)<0.);
    for (double Sign:{-1.,1.})
    {
        assert(Tank(Sign*78.,110)<0. && Tank(Sign*58.,110)<0.);
        assert(Tank(Sign*53.,110)>0. && Tank(Sign*54.,110)==265.);
        assert(Tank(Sign*45.,211)<0. && Tank(Sign*33.,216)>0. && Tank(Sign*30.,220)<0.);
        for (double Z:TankBands)
            assert(Tank(Sign*58.,Z+6.)>0. && Tank(Sign*60.,Z+6.)<0.);
    }
    assert(TankContact(V{0,0,300},V{0,0,-1},400.,V{0,0,0})==75.);
    assert(TankContact(V{0,0,110},V{1,0,0},400.,V{0,0,0})==0.);
    std::printf("PASS: %d safe-zone samples and tank contacts\n",ProjectedPoints);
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
    assert(!A.Consider(4,true,750,2000,-1,Clear));
    assert(A.Consider(4,true,750,2000,1,Clear));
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
        {450,.98,1,0},{660,.98,.35,3},{890,.998,1,5},{550,.998,1,0}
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
    assert(!Danger.Consider(2,true,900,1000,-1,Clear,1,ThreatScore(0,true)));
    assert(Danger.Consider(2,true,900,1000,.99,Clear,1,ThreatScore(0,true)));
    assert(!Danger.Consider(3,true,960,1000,-1,Clear,1,ThreatScore(0,true)));
    FSelection Invalid(None,77);
    assert(Invalid.Consider(0,true,450,1000,.98,Clear));
    assert(Invalid.Consider(3,true,550,1000,1,Clear));
    const TTarget<V> Screen{{500,0,0},60,180};
    assert(Screen.InFrontOf({0,0,123},{1,0,0},840));
    assert(!Screen.InFrontOf({0,0,123},{1,0,0},440));
    assert(!Screen.InFrontOf({0,0,123},{0,1,0},840));
    assert(!Screen.InFrontOf({0,0,300},{1,0,0},840));

    // Same four cylinders as the automatic weapon balance probe. A crossing
    // sentry must screen the epic without screening the wounded elite too.
    const V Origin{0.,0.,123.};
    const int Species[]={25,24,22,23};
    const V Locations[]={{750,-154,0},{825,169,0},{890,-59,0},{795,53,0}};
    TTarget<V> Live[4];
    for (int I=0;I<4;++I)
    {
        const auto& Kind=FrontierEncounters::Species[Species[I]];
        const double Scale=.46+.045*Kind.Rank;
        Live[I]={Locations[I],130.*Scale,380.*Scale,I==1?.35:1.,double(Kind.Threat)};
    }
    for (int Mode=0;Mode<=4;++Mode)
    {
        if (Mode==4) Live[3].Base={445,-29.5,0};
        FSelection Pick(Mode==4 ? 2 : None,Mode==4 ? HighestThreat : Mode);
        for (int I=0;I<4;++I)
        {
            const auto& T=Live[I];
            const V Ray=V{T.Base.X,T.Base.Y,.57*T.Height-Origin.Z}.Ray();
            const double Contact=T.Contact(Origin,Ray,900.);
            const bool Chosen=Pick.Consider(I,true,Contact,900.,T.Base.Ray().X,[&](){
                for (int J=0;J<4;++J)
                    if (J!=I && Live[J].InFrontOf(Origin,Ray,Contact)) return false;
                return true;
            },T.LifeFraction,T.Threat);
            if (Chosen) assert(T.Contact(Origin,Ray,900.)>0.);
        }
        assert(Pick.Target==(Mode==4 ? 1:Expected[Mode]));
    }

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

    for (double Angle : {-179.,-90.,-12.1,-11.9,-6.1,-5.9,0.,5.9,6.1,11.9,12.1,90.,179.})
    {
        const double Facing=std::cos(Angle*3.141592653589793/180.);
        assert(InCone(Facing)==(std::abs(Angle)<12.));
        assert(InCone(Facing,true)==(std::abs(Angle)<6.));
        for (int Mode : {Balanced,Nearest,LowestHealth,HighestThreat})
        {
            FSelection Pick(9,Mode);
            assert(Pick.Consider(9,true,10,1000,Facing,Clear,0.,100.)==InCone(Facing));
            assert(!Pick.Consider(Boss,true,1,1000,-1,Clear,0.,200.));
        }
    }
    for (int Rate : {15,30,60,90,120})
    {
        FFrontierMotion Motor;
        FFrontierMotion::FInput Input;
        Input.bMoveHeld=true;
        Input.StickRight=1;
        for (int Frame=0;Frame<Rate;++Frame)
        {
            const double Yaw=179.+360.*Frame/Rate;
            const double R=Yaw*3.141592653589793/180.;
            Input.FacingX=float(std::cos(R));
            Input.FacingY=float(std::sin(R));
            const auto Move=Motor.Step(1.f/Rate,Input);
            assert(Move.X*Move.X+Move.Y*Move.Y>.95f);
            assert(std::abs(Move.X*Input.FacingX+Move.Y*Input.FacingY)<1.e-4);
            FSelection Pick(None);
            const double Facing=std::cos(R-(-179.*3.141592653589793/180.));
            assert(Pick.Consider(0,true,600,1000,Facing,Clear)==InCone(Facing));
            if (Frame==0) assert(Pick.Target==0); // seam between +179 and -179
        }
    }

    // The short-range benchmark must issue player input to follow the boss.
    // A lateral dodge alone should escape stationary aim at seven metres.
    for (int Hz : {30,60})
    {
        FFrontierDuel Duel;
        Duel.Reset(20000,7700);
        Duel.bActive=true;
        FFrontierMotion Pilot;
        const float Dt=1.f/Hz;
        double Heading=0.;
        int Reacquired=0;
        for (int Frame=0;Frame<Hz*10;++Frame)
        {
            Duel.Step(Dt,0,568);
            const double Target=std::atan2(Duel.X,double(Duel.Z)-568.)*180./3.141592653589793;
            FFrontierMotion::FInput Controls;
            Controls.Turn=std::clamp(float(std::remainder(Target-Heading,360.)/(Dt*FFrontierMotion::TurnRate)),-1.f,1.f);
            const float Turn=Pilot.Step(Dt,Controls).TurnDegrees;
            assert(std::abs(Turn)<=Dt*FFrontierMotion::TurnRate+.0001f);
            if (std::abs(Turn)>.01f) Heading+=Turn;
            const bool Fixed=InCone(std::cos(Target*3.141592653589793/180.));
            const bool Tracked=InCone(std::cos((Target-Heading)*3.141592653589793/180.),std::abs(Turn)>.01f);
            if (!Fixed && Tracked) ++Reacquired;
        }
        assert(Reacquired>0);
    }

    int Leads=0;
    for (int Role=0;Role<6;++Role)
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
