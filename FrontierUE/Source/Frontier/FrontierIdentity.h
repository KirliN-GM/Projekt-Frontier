#pragma once
#include "CoreMinimal.h"

// Mission-local state. Identity is independent of language, pointer, spawn order,
// dynamic transform and the current owner of the match.
namespace FrontierIdentity
{
    inline FString Key(int32 Map,const TCHAR* Kind,const FVector& Origin,int32 Variant=0)
    {
        return FString::Printf(TEXT("%02d/%s/%d/%d/%d/%d"),Map,Kind,Variant,
            int32(FMath::RoundToInt(Origin.X*10.)),int32(FMath::RoundToInt(Origin.Y*10.)),int32(FMath::RoundToInt(Origin.Z*10.)));
    }
}

struct FFrontierObjectState
{
    float X=0,Y=0,Z=0;
    int32 Flags=0;
    FVector At=FVector::ZeroVector;
    bool Valid() const
    {
        return FMath::IsFinite(X) && FMath::IsFinite(Y) && FMath::IsFinite(Z) &&
            !At.ContainsNaN() && At.GetAbsMax()<1000000.;
    }
};

struct FFrontierObjects
{
    bool Add(const FString& Id,const FFrontierObjectState& State)
    {
        if (Id.IsEmpty() || Id.Len()>128 || !State.Valid() || Rows.Contains(Id) || Rows.Num()>=4096)
            return false;
        Rows.Add(Id,State);
        return true;
    }
    const FFrontierObjectState* Find(const FString& Id) const { return Rows.Find(Id); }
    int32 Num() const { return Rows.Num(); }
    bool Encode(int32 Map,int32 Crew,TArray<uint8>& Bytes) const;
    // The local catalog dictates every key and every read size.
    bool Decode(int32 Map,int32 Crew,const TArray<uint8>& Bytes,const FFrontierObjects& Catalog);
private:
    TMap<FString,FFrontierObjectState> Rows;
};
