#pragma once
#include "FrontierCareer.h"

// One mission per world. Death and checkpoint retries must not reset the counters.
struct FFrontierDebrief
{
    double ActiveSeconds=0.;
    int32 Shots=0, Enemies=0, LevelBefore=1;
    int32 Recycled=0, SalvageUnits=0;
    bool bSide=false;
    FrontierPersonalLoot::EClaim Claim=FrontierPersonalLoot::EClaim::Failed;
    TArray<FFrontierItem> Gear;

    FString Clock() const
    {
        const int32 T=FMath::Max(0,FMath::FloorToInt(ActiveSeconds));
        if(T>=3600) return FString::Printf(TEXT("%d:%02d:%02d"),T/3600,(T/60)%60,T%60);
        return FString::Printf(TEXT("%02d:%02d"),T/60,T%60);
    }

    void Snapshot(const TArray<FFrontierItem>& Inventory,int32 First)
    {
        Gear.Reset();
        if(Inventory.IsValidIndex(First))
            Gear.Append(Inventory.GetData()+First,Inventory.Num()-First);
    }
};
