// Standalone C++17 checks. No editor or world is required for these policies.
#include "../Source/Frontier/FrontierMissions.h"
#include "../Source/Frontier/FrontierMotion.h"
#include "../Source/Frontier/FrontierTraversal.h"
#include "../Source/Frontier/FrontierWorldRules.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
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
    for (double Launch : {0.,135.,150.})
    for (double Wall : {194.,270.,292.,300.})
    {
        bool AboveCover=false;
        for (int Frame=0;Frame<=Rate*FFrontierMotion::JumpSeconds;++Frame)
        {
            const double Feet=Launch+FFrontierMotion::JumpHeight(float(Frame)/Rate);
            const double Head=Feet+196.;
            const bool Blocked=Feet<Wall || (NeedsGuard(Wall,0.) &&
                Feet<Wall+GuardHeight-Overlap && Head>Wall-Overlap);
            assert(Blocked);
            AboveCover |= Feet>CoverHeight;
            ++Cases;
        }
        assert(AboveCover);
    }
    std::printf("PASS: missions 1-15, retired save and QA routing, walkable decks, five prop types, %d jump samples\n",Cases);
}
