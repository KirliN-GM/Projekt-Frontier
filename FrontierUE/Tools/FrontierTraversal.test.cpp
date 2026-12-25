// Standalone C++17 checks. No editor or world is required for these policies.
#include "../Source/Frontier/FrontierMissions.h"
#include "../Source/Frontier/FrontierMotion.h"
#include "../Source/Frontier/FrontierTraversal.h"
#include "../Source/Frontier/FrontierWorldRules.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>

// FrontierTraversal.audit.cjs extracts the collision data directly from the
// shipped JSON/FCO5. Evaluate the production header on every single record.
static int AuditMaps()
{
    using namespace FrontierTraversal;
    for (int Map=1;Map<=15;++Map)
    {
        int Id=0,Count=0,Stations=0;
        if (!(std::cin>>Id>>Count>>Stations) || Id!=Map || Count<1 || Stations<0) return 1;
        std::vector<double> Elevations(Stations);
        for (auto& V : Elevations) std::cin>>V;
        int Terrain=0,Low=0,FixedLow=0,Guards=0,Slopes=0,Supports=0,Natural=0;
        for (int Index=0;Index<Count;++Index)
        {
            double Depth,Width,Height,Top,Floor,X,HalfX,DeckBottom,LocalX,LocalY,HalfDepth,HalfWidth;
            bool Ground,Pitch;
            if (!(std::cin>>Depth>>Width>>Height>>Top>>Floor>>X>>HalfX>>Ground>>Pitch>>
                  DeckBottom>>LocalX>>LocalY>>HalfDepth>>HalfWidth)) return 1;
            const auto Kind=Surface(Map,Depth,Width,Height,Top,Floor,Ground,Pitch);
            if (Kind==ESurface::Ground) { ++Terrain; continue; }
            if (Kind==ESurface::LowObstacle) { ++Low; continue; }
            if (Top-Floor>=NaturalWall)
            {
                if (!ReachableFromSlope(Top,X,HalfX,Stations,[&](int I){return Elevations[I];}))
                {
                    ++Natural;
                    continue;
                }
                ++Slopes;
            }
            if (SupportsDeck(Top,DeckBottom,LocalX,LocalY,HalfDepth,HalfWidth))
            {
                ++Supports;
                continue;
            }
            if (Top-Floor<=CoverHeight+.01) ++FixedLow;
            ++Guards;
        }
        std::cout << Map << " " << Terrain << " " << Low << " " << FixedLow << " " << Guards
                  << " " << Slopes << " " << Supports << " " << Natural << "\n";
    }
    return 0;
}

int main(int argc,char** argv)
{
    if (argc==2 && std::string(argv[1])=="--survey") return AuditMaps();
    using namespace FrontierMissions;
    for (int Id=-2;Id<=18;++Id)
    {
        assert(Playable(Id)==(Id>=1 && Id<=15));
        assert(Resolve(true,Id,false)==1);
        assert(Resolve(false,Id,false)==(Id>=2 && Id<=15 ? Id : 15));
        assert((Resolve(false,Id,true)==16)==(Id==16));
        assert(FromSave(Id)==(Id==16 ? 15 : Id));
        assert(LandingYaw(Id,true)==0);
        const int Opening=(Id==3 || Id==6 || Id==9) ? 1 : (Id==5 || Id==10) ? -1 : 0;
        assert(LandingYaw(Id,false)==50*Opening);
    }

    using namespace FrontierTraversal;
    assert(Surface(1,600,1200,90,90,0)==ESurface::Ground);
    assert(Surface(1,1200,2800,14,180,0)==ESurface::Ground);
    assert(Surface(1,15,355,100,100,0)==ESurface::Fixed);
    assert(Surface(1,14,1200,110,110,0)==ESurface::Fixed);
    assert(Surface(4,240,384,292,802,510)==ESurface::Fixed);
    assert(Surface(4,240,384,292,802,510,true)==ESurface::Ground);
    assert(Surface(11,103,104,128,128,0)==ESurface::LowObstacle);
    assert(Surface(12,112,64,119,119,0)==ESurface::Fixed);
    assert(Surface(13,230,356,109,109,0)==ESurface::Fixed);
    assert(Surface(14,558,121,114,114,0)==ESurface::Fixed);
    assert(Surface(15,102,314,130,130,0)==ESurface::LowObstacle);
    assert(Surface(15,580,420,148,148,0)==ESurface::Fixed);
    assert(Surface(15,98,148,144,144,0)==ESurface::Fixed);
    assert(Surface(15,102,314,130,170,0)==ESurface::Fixed);
    assert(Surface(15,102,314,130,580,450)==ESurface::LowObstacle);
    assert(ReachableFromSlope(600.,1200.,100.,64,[](int I){return I==10?270.:0.;}));
    assert(!ReachableFromSlope(600.,1200.,100.,64,[](int I){return I==9?270.:0.;}));
    // Props are consistently traversable irrespective of local elevation.
    for (double Floor : {0.,145.,510.,720.})
    {
        assert(!NeedsGuard(Floor+150.,Floor));
        assert(!NeedsGuard(Floor+450.,Floor,true));
        assert(!NeedsGuard(Floor+600.,Floor));
        for (int I=0;I<5;++I)
            assert(NeedsGuard(Floor+FrontierWeather::Specs[I].Height,Floor)==(I==0 || I==1 || I==4));
        for (double Height : {194.,270.,292.,300.,486.57})
            assert(NeedsGuard(Floor+Height,Floor));
    }
    // Column under a 4.5 m gallery and a nearby unrelated wall.
    assert(SupportsDeck(420.,425.,-770.,245.,900.,270.));
    assert(!SupportsDeck(420.,425.,-770.,275.,900.,270.));
    assert(!SupportsDeck(300.,425.,-770.,245.,900.,270.));

    int Cases=0;
    for (int Rate : {15,30,60,90,120})
    for (double Launch : {0.,135.,150.,450.})
    for (double Wall : {84.,100.,109.,130.,148.,194.,270.,292.,300.,600.})
    {
        bool AboveCover=false;
        for (int Frame=0;Frame<=Rate*FFrontierMotion::JumpSeconds;++Frame)
        {
            const double Feet=Launch+FFrontierMotion::JumpHeight(float(Frame)/Rate);
            const double Head=Feet+196.;
            const bool Blocked=Feet<Wall || (Wall-Launch<NaturalWall &&
                Feet<Wall+GuardHeight-Overlap && Head>Wall-Overlap);
            assert(Blocked);
            AboveCover |= Feet>CoverHeight;
            ++Cases;
        }
        assert(AboveCover);
    }
    std::printf("PASS: missions 1-15, retired save and QA routing, walkable decks, five prop types, %d jump samples\n",Cases);
}
