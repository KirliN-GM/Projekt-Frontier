#pragma once
#include "FrontierMissions.h"
#include "FrontierEncounterRules.h"
#include "FrontierRangeRules.h"

// Stage gates are authored relative to the campaign's centimetre coordinates.
// Each trio occupies existing, surveyed posts. Slots are ordered from the exit
// back towards the spawn. The epic holds the rear line behind both elites.
namespace FrontierCoopStages
{
    constexpr int Count=3;
    constexpr int Members=3;
    constexpr int Size(int Players) { return Players>=1 && Players<=3 ? Players:1; }
    constexpr float Scale(int Players,bool Captain=false)
    {
        // Enemy durability only. Counts used for targeting remain integral.
        const float Durability=Players==3 ? 1.70f : Players==2 ? 1.40f : 1.f;
        return Durability*(Captain && Players>0 ? 1.25f:1.f);
    }
    constexpr int Boundary(int Map,int Stage)
    {
        if (Map<2 || !FrontierMissions::Playable(Map) || Stage<1 || Stage>Count) return 0;
        if (Map==2) return Stage==1?6800:Stage==2?14000:20700;
        const int Sectors=FrontierEncounters::Finals[Map-1].Sectors-1;
        return 5000*((Sectors*Stage+1)/Count);
    }
    constexpr int SpeciesFor(int Map,int Stage,int Slot)
    {
        if(Map==1) return Slot==0 ? (Stage==2?19:22) : Slot==1?21:24;
        if(Map==2) return Slot==0 ? (Stage==1?7:4) : Slot==1?6:14;
        const auto& Roster=FrontierEncounters::Mix[Map-3];
        return Slot==0?Roster[6+(Stage-1)%2]:Roster[3+Slot];
    }
    // Post indices stay stable even when two soldiers share an X coordinate.
    // Call Include in the authored order, prior to modifying the selected IDs.
    struct FLine
    {
        int Post[Members]={-1,-1,-1};
        double Forward[Members]={};
        constexpr void Include(int Index,double X,int Limit)
        {
            if (Index<0 || X<=0 || X>=Limit-145) return;
            for (int I=0;I<Members;++I)
            {
                if (X<=Forward[I]) continue;
                const int Old=Post[I];
                const double Previous=Forward[I];
                Post[I]=Index;
                Forward[I]=X;
                if (Old<0) return;
                X=Previous;
                Index=Old;
            }
        }
        constexpr bool Complete() const { return Post[Members-1]>=0; }
    };
    constexpr int ShipSlot(int Index)
    {
        const auto& Post=FrontierRangeRules::Posts[Index];
        if (Post.Sector<1 || Post.Sector>3) return -1;
        // The last three placements in the crew, data and reactor rooms.
        int Slot=0;
        constexpr int Total=sizeof(FrontierRangeRules::Posts)/sizeof(FrontierRangeRules::FPost);
        for (int I=Index+1;I<Total;++I)
            if (FrontierRangeRules::Posts[I].Sector==Post.Sector) ++Slot;
        return Slot<Members?Slot:-1;
    }
    constexpr int ShipEntry(int Completed) { return Completed==0?0:Completed+1; }
    constexpr int ShipDepth(int Sector)
    {
        constexpr int Entry[]={0,3300,7500,12100,17100};
        return Entry[Sector];
    }
}
