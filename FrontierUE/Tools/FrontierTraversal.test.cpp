// Standalone C++17 checks. No editor or world is required for these policies.
#include "../Source/Frontier/FrontierMissions.h"
#include "../Source/Frontier/FrontierMotion.h"
#include "../Source/Frontier/FrontierTraversal.h"
#include "../Source/Frontier/FrontierTerrain.h"
#include "../Source/Frontier/FrontierWorldRules.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#ifdef NDEBUG
#error The traversal suite requires active assertions.
#endif
#include <cstdio>
#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>

// FrontierTraversal.audit.cjs supplies the deployed collision volumes.
// Evaluate the runtime policy, then independently compare the resulting
// barrier against the launch envelope of every nearby walkable surface.
namespace
{
    using namespace FrontierTraversal;
    struct FBox
    {
        double X,Y,Z,HalfX,HalfY,Height,Top,Floor;
        bool Ground,Pitch;
        ESurface Kind;
    };

    struct FLaunch { double X,Y,HalfX,HalfY,Top; };
    struct FShield { int Map,Sector,X,Y,Z,D,W,H; };
    constexpr FShield Shields[]={
#include "../Source/Frontier/FrontierHabitatSites.inl"
    };
    struct FProp { int Map,Kind,X,Y,Z,Yaw; };
    constexpr FProp Props[]={
#include "../Source/Frontier/FrontierWorldSites.inl"
    };

    constexpr double Radius=48.,Step=42.,Clearance=5.;
    // Independent safety check. A jump cannot even reach a ledge via the
    // extra step height, character floor offset or a nearby stair.
    constexpr bool Safe(double Top,double Launch,bool Guard)
    {
        return Top+(Guard?GuardHeight-Overlap:0.)>Launch+MaxRise+Step+Clearance;
    }

    bool VerifyBytes(int Map,int Hulls)
    {
        if (Map==1) return true; // Ship uses JSON instead of an FCO5 stream.
        std::string Hex;
        if (!(std::cin>>Hex) || Hex.size()!=2*(4+36*std::size_t(Hulls))) return false;
        const auto Digit=[](char C){return C>='0' && C<='9' ? C-'0' : C>='a' && C<='f' ? C-'a'+10 : -1;};
        std::vector<unsigned char> Bytes(Hex.size()/2);
        for (std::size_t I=0;I<Bytes.size();++I)
        {
            const int A=Digit(Hex[I*2]),B=Digit(Hex[I*2+1]);
            if (A<0 || B<0) return false;
            Bytes[I]=static_cast<unsigned char>(16*A+B);
        }
        const int Size=int(Bytes.size());
        if (!FrontierTerrain::MatchesSurvey(Map,Bytes.data(),Size)) return false;
        Bytes.back()^=1;
        return !FrontierTerrain::MatchesSurvey(Map,Bytes.data(),Size);
    }

    int AuditMaps()
    {
        for (int Position=1;Position<=FrontierMissions::Count;++Position)
        {
            const int Map=FrontierMissions::Id(Position);
            int Id=0,Count=0,Stations=0;
            if (!(std::cin>>Id>>Count>>Stations) || Id!=Map || Count<1 || Stations<0) return 1;
            if (!VerifyBytes(Map,Count))
            {
                std::cerr<<"stale terrain or missing signature on map "<<Map<<"\n";
                return 1;
            }
            std::vector<double> Elevations(Stations);
            for (auto& V : Elevations) std::cin>>V;
            std::vector<FBox> Boxes(Count);
            std::vector<FLaunch> Launch;
            std::vector<FBox> Deck;
            int Terrain=0,Low=0,FixedLow=0,Guards=0,Slopes=0,Supports=0,Natural=0;
            int Tall=0,Raised=0,Exposed=0,DeckTests=0,Links=0,NewGuards=0,DeckCrossings=0;
            for (auto& B:Boxes)
            {
                if (!(std::cin>>B.X>>B.Y>>B.Z>>B.HalfX>>B.HalfY>>B.Height>>B.Top>>B.Floor>>B.Ground>>B.Pitch))
                    return 1;
                const auto Tag=FrontierTerrain::Lookup(Map,B.X,B.Y,B.Z,B.Ground);
                B.Kind=Surface(Tag,B.Top,B.Floor,B.Pitch,B.Height);
                if (B.Kind==ESurface::RaisedDeck || (Map==1 && B.Kind==ESurface::Ground && B.Top>1.))
                    Deck.push_back(B);
                if (B.Kind==ESurface::LowObstacle || B.Kind==ESurface::Ground || B.Kind==ESurface::RaisedDeck)
                    Launch.push_back({B.X,B.Y,B.HalfX,B.HalfY,B.Top});
            }
            for (const auto& S:Shields)
                if (S.Map==Map)
                    Launch.push_back({double(S.X),double(S.Y),(Map==1?S.W:S.D)*.5,(Map==1?S.D:S.W)*.5,double(S.Z+S.H)});
            for (const auto& P:Props)
                if (P.Map==Map && P.Kind>=0)
                {
                    const auto& Spec=FrontierWeather::Specs[P.Kind];
                    if (NeedsGuard(Spec.Height,0)) continue;
                    // The circumscribed rectangle is conservative for any yaw.
                    const double R=.5*std::hypot(Spec.Length,Spec.Width);
                    Launch.push_back({double(P.X),double(P.Y),R,R,double(P.Z+Spec.Height)});
                }
            // A legal ascent via a ramp or a jump of exactly 3 m from
            // a crate should remain possible. A player coming from below
            // must not leap right across an entire raised walkway.
            for (const auto& D:Deck)
            {
                if (D.Pitch || D.Kind!=ESurface::RaisedDeck) continue;
                assert(D.Top-D.Floor>MaxRise+Step+Clearance);
                for (const auto& L:Launch)
                {
                    if (L.Top>D.Floor+CoverHeight+.01) continue;
                    const double X=std::max(0.,std::abs(D.X-L.X)-D.HalfX-L.HalfX);
                    const double Y=std::max(0.,std::abs(D.Y-L.Y)-D.HalfY-L.HalfY);
                    if (std::hypot(X,Y)>JumpReach) continue;
                    const double Rise=D.Top-L.Top-Step-Clearance;
                    const double Duration=FFrontierMotion::JumpSeconds*std::sqrt(std::max(0.,1.-Rise/MaxRise));
                    assert(Duration*575.*1.35<2.*std::min(D.HalfX,D.HalfY));
                    ++DeckCrossings;
                }
            }
            for (const auto& B:Boxes)
            {
                if (B.Kind==ESurface::Ground || B.Kind==ESurface::RaisedDeck) { ++Terrain; continue; }
                if (B.Kind==ESurface::LowObstacle) { ++Low; continue; }
                const bool Column=B.Kind==ESurface::DeckSupport && std::any_of(Deck.begin(),Deck.end(),[&](const FBox& D)
                {
                    return D.Kind==ESurface::RaisedDeck && !D.Pitch &&
                           SupportsDeck(B.Top,D.Z-.5*D.Height,B.X-D.X,B.Y-D.Y,D.HalfX,D.HalfY);
                });
                if (Column) { ++Supports; continue; }
                const bool TallWall=B.Height>MaxRise || B.Top-B.Floor>MaxRise;
                if (TallWall) ++Tall;
                bool Guard=B.Top-B.Floor<NaturalWall;
                if (!Guard && ReachableFromSlope(B.Top,B.X,B.HalfX,Stations,[&](int I){return Elevations[I];}))
                {
                    ++Slopes;
                    Guard=true;
                }
                if (!Guard && std::any_of(Deck.begin(),Deck.end(),[&](const FBox& D)
                {
                    return ReachableFromDeck(B.Top,D.Top,std::abs(B.X-D.X)-B.HalfX-D.HalfX,
                                              std::abs(B.Y-D.Y)-B.HalfY-D.HalfY);
                }))
                {
                    ++Raised;
                    Guard=true;
                }
                if (B.Top-B.Floor<=CoverHeight+.01) ++FixedLow;
                if (Guard) ++Guards; else ++Natural;
                // Compare to the former 6 m station window, for reporting
                // only. Additional guards do not imply demonstrated exploits.
                if (Guard && B.Top-B.Floor>=NaturalWall)
                {
                    bool Previous=false;
                    const int First=std::max(0,int((B.X-B.HalfX-600.)/50.));
                    const int Last=std::min(Stations-1,int((B.X+B.HalfX+600.)/50.)+1);
                    for (int I=First;I<=Last;++I) Previous|=B.Top-Elevations[I]<NaturalWall;
                    if (!Previous) ++NewGuards;
                }

                double Highest=B.Floor;
                for (const auto& L:Launch)
                {
                    const double X=std::max(0.,std::abs(B.X-L.X)-B.HalfX-L.HalfX);
                    const double Y=std::max(0.,std::abs(B.Y-L.Y)-B.HalfY-L.HalfY);
                    if (std::hypot(X,Y)>JumpReach) continue;
                    ++Links;
                    Highest=std::max(Highest,L.Top);
                    if (Map>=12 && L.Top>400.) ++DeckTests;
                }
                if (TallWall && !Safe(B.Top,Highest,false)) ++Exposed;
                if (!Safe(B.Top,Highest,Guard))
                {
                    std::cerr<<"unsafe barrier map="<<Map<<" xyz="<<B.X<<","<<B.Y<<","<<B.Z
                             <<" top="<<B.Top<<" launch="<<Highest<<" guard="<<Guard<<"\n";
                    return 2;
                }
            }
            std::cout << Map << " " << Terrain << " " << Low << " " << FixedLow << " " << Guards
                      << " " << Slopes << " " << Supports << " " << Natural << " " << Tall << " "
                      << Raised << " " << Exposed << " " << DeckTests << " " << Links << " "
                      << NewGuards << " " << DeckCrossings << "\n";
        }
        return 0;
    }
}

int main(int argc,char** argv)
{
    if (argc==2 && std::string(argv[1])=="--survey") return AuditMaps();
    using namespace FrontierMissions;
    static_assert(Count==20 && Last==21 && Retired==16);
    constexpr int VoyagePages[]={33,36,38,35,39};
    assert(Id(0)==0 && Id(Count+1)==0 && Next(Last)==1 && Prev(1)==Last);
    assert(Next(15)==17 && Prev(17)==15 && BossPage(Retired)==41);
    for (int Map=-2;Map<=23;++Map)
    {
        const bool New=Map>=17 && Map<=21,Active=(Map>=1 && Map<=15) || New;
        assert(Playable(Map)==Active && Voyage(Map)==New);
        assert(Resolve(true,Map,false)==1);
        assert(Resolve(false,Map,false)==(Active && Map>=2 ? Map : 15));
        assert((Resolve(false,Map,true)==16)==(Map==16));
        assert(FromSave(Map)==(Map==16 ? 15 : Map));
        assert(Ordinal(Map)==(Active ? Map-int(New) : 0));
        if (Active)
        {
            assert(Id(Ordinal(Map))==Map && Playable(Next(Map)) && Playable(Prev(Map)));
            assert(Next(Prev(Map))==Map && Prev(Next(Map))==Map);
            assert(BossPage(Map)==(New ? VoyagePages[Map-17] : Map+25));
        }
        assert(LandingYaw(Map,true)==0);
        const int Opening=(Map==3 || Map==6 || Map==9) ? 1 : (Map==5 || Map==10) ? -1 : 0;
        assert(LandingYaw(Map,false)==50*Opening);
    }

    using namespace FrontierTraversal;
    using S=ESurface;
    // Unauthorised low props stay fixed. Height caps apply to stale tags as
    // well, regardless of origin and of the local floor under a high platform.
    for (const auto& Entry:FrontierTerrain::VoyageEntries)
    {
        assert(Voyage(Entry.Map));
        assert(FrontierTerrain::Lookup(Entry.Map,Entry.X,Entry.Y,Entry.Z)==Entry.Kind);
    }
    const unsigned char Example[4]={};
    for (int Map:{-1,0,1,16,22})
        assert(!FrontierTerrain::MatchesSurvey(Map,Example,4));
    assert(!FrontierTerrain::MatchesSurvey(17,nullptr,4) && !FrontierTerrain::MatchesSurvey(21,Example,3));
    assert(FrontierTerrain::Lookup(16,123,456,789,true)==S::Fixed);
    assert(FrontierTerrain::Lookup(1,2780,0,45)==S::Ground);
    assert(FrontierTerrain::Lookup(1,3076,0,55)==S::Fixed);
    assert(FrontierTerrain::Lookup(11,42.01,3000,54)==S::Fixed);
    assert(FrontierTerrain::Lookup(12,2500,0,437.5,true)==S::RaisedDeck);
    assert(FrontierTerrain::Lookup(12,1730,-245,210)==S::DeckSupport);
    for (double Floor : {-50.,0.,145.,450.,720.})
    {
        assert(Surface(S::Fixed,Floor+1,Floor,false,1)==S::Fixed);
        assert(Surface(S::LowObstacle,Floor+150,Floor,false,150)==S::LowObstacle);
        assert(Surface(S::LowObstacle,Floor+150.02,Floor,false,150)==S::Fixed);
        assert(Surface(S::LowObstacle,Floor+100,Floor,true,100)==S::Fixed);
        assert(Surface(S::Ground,Floor+300.,Floor,false,300.)==S::Ground);
        assert(Surface(S::RaisedDeck,Floor+450.,Floor,false,25.)==S::RaisedDeck);
        for (auto Tag : {S::Fixed,S::Ground,S::LowObstacle,S::RaisedDeck})
            for (double Height : {300.0001,301.,500.,720.})
                for (bool Slope : {true,false})
                    assert(Surface(Tag,Floor+30.,Floor,Slope,Height)==S::Fixed);
        assert(!NeedsGuard(Floor+150.,Floor));
        assert(!NeedsGuard(Floor+300.,Floor,true));
        assert(NeedsGuard(Floor+300.01,Floor,true));
        assert(!NeedsGuard(Floor+600.,Floor));
        for (int I=0;I<5;++I)
            assert(NeedsGuard(Floor+FrontierWeather::Specs[I].Height,Floor)==(I==0 || I==1 || I==4));
        for (double Height : {194.,270.,292.,300.,486.57})
            assert(NeedsGuard(Floor+Height,Floor));
    }

    assert(ReachableFromSlope(600.,1500.,100.,64,[](int I){return I==10?270.:0.;}));
    assert(!ReachableFromSlope(600.,1500.,100.,64,[](int I){return I==9?270.:0.;}));
    assert(ReachableFromDeck(600.,450.,-900.,900.));
    assert(ReachableFromDeck(949.99,450.,540.,720.));
    assert(!ReachableFromDeck(950.,450.,540.,720.));
    assert(!ReachableFromDeck(600.,450.,540.,720.01));
    assert(SupportsDeck(420.,425.,-770.,245.,900.,270.));
    assert(!SupportsDeck(420.,425.,-770.,275.,900.,270.));
    assert(!SupportsDeck(300.,425.,-770.,245.,900.,270.));
    // Negative controls prove the envelope check catches a removed guard
    // and a platform launch that looked safe from ground level.
    assert(Safe(600.,0.,false));
    assert(!Safe(600.,450.,false));
    assert(Safe(600.,450.,true));
    assert(!Safe(301.,0.,false));
    assert(!Safe(420.,150.,false));
    assert(Safe(420.,150.,true));

    int Cases=0;
    for (int Rate : {15,20,30,60,90,120,144})
    for (double Launch : {0.,135.,150.,450.,720.})
    {
        FFrontierMotion Motion;
        FFrontierMotion::FInput Input;
        Input.bJump=true;
        double Peak=0;
        for (int Frame=0;Frame<=Rate*1.1;++Frame)
        {
            Input.bGrounded=Frame==0;
            const auto State=Motion.Step(1.f/Rate,Input);
            assert(State.bJump==(Frame==0));
            const double T=double(Frame)/Rate;
            const double Feet=Launch+FFrontierMotion::BallisticHeight(T);
            Peak=std::max(Peak,Feet);
            assert(Feet<=Launch+MaxRise+.001);
            // Fastest base speed plus the full 35% sprint, down to Z=0.
            if (Feet>=0.) assert(T*575.*1.35+Radius*2<JumpReach);
            ++Cases;
        }
        assert(Peak>=Launch+MaxRise-3.);
    }
    std::printf("PASS: missions 1-15 and 17-21, retired save and QA routing, walkable decks, stale tags, five prop types, %d ballistic samples\n",Cases);
}
