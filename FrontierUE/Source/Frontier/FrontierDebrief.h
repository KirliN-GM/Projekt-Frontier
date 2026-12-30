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

    // A card represents one newly granted copy, not a match by model or grade.
    // A render-only preview has no binding and cannot modify a career.
    enum class EFit : uint8 { Ready, Worn, WrongClass, TooEarly, Full, Unavailable };
    struct FOffer
    {
        EFit State=EFit::Unavailable;
        int32 Index=INDEX_NONE;
        int32 Transfer=MIN_int32; // delivery swap: nonnegative item, -1..-6 material stack
    };
    int32 Page=0, FailedCard=INDEX_NONE;
    void BindLoot(const UFrontierCareer& Career,int32 Role,int32 First,bool Append=false);
    FOffer Offer(const UFrontierCareer& Career,int32 Role,int32 Card) const;
    bool EquipLatest(TObjectPtr<UFrontierCareer>& Profile,int32 Role,int32 Card);
    bool Equip(UFrontierCareer& Career,int32 Role,int32 Card);

    FString Clock() const
    {
        const int32 T=FMath::Max(0,FMath::FloorToInt(ActiveSeconds));
        if(T>=3600) return FString::Printf(TEXT("%d:%02d:%02d"),T/3600,(T/60)%60,T%60);
        return FString::Printf(TEXT("%02d:%02d"),T/60,T%60);
    }

    void Snapshot(const TArray<FFrontierItem>& Inventory,int32 First)
    {
        ResetGear();
        if(Inventory.IsValidIndex(First))
            Gear.Append(Inventory.GetData()+First,Inventory.Num()-First);
    }
private:
    FGuid GearOwner;
    int32 GearRole=INDEX_NONE;
    TArray<int32> ItemIndices;
    mutable int64 StorageRevision=-1;
    mutable int32 FreeByMoving=MIN_int32;
    mutable bool bRoom=false;
    void ResetGear()
    {
        Gear.Reset();
        ItemIndices.Reset();
        GearOwner.Invalidate();
        GearRole=FailedCard=INDEX_NONE;
        StorageRevision=-1;
        Page=0;
    }
};
