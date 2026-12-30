#pragma once
#include "FrontierArenas.h"
#include "FrontierRuins.h"
#include "Misc/Crc.h"

// Content compatibility, independent of language, graphics settings or
// memory layout. Never used as an identity credential.
namespace FrontierCatalog
{
    struct FStamp
    {
        uint32 Code=0;
        void Add(int32 N){ Code=FCrc::MemCrc32(&N,sizeof(N),Code); }
        void At(const FVector& V)
        {
            Add(FMath::RoundToInt(V.X*10.)); Add(FMath::RoundToInt(V.Y*10.)); Add(FMath::RoundToInt(V.Z*10.));
        }
        uint32 Result() const { return Code ? Code : 1u; }
    };
    inline uint32 Arena(const FrontierArenas::FLayout& L)
    {
        FStamp S;
        S.Add(L.Number); S.Add(L.Weather);
        for (int32 Team=0;Team<2;++Team)
        {
            S.At(L.Flag(Team));
            for (int32 Seat=0;Seat<5;++Seat) S.At(L.Spawn(Team,Seat));
        }
        for (int32 I=0;I<4;++I) S.At(L.Barrel(I));
        for (int32 I=0;I<3;++I) S.At(L.Point(I));
        S.Add(L.Blocks.Num());
        for (const auto& Block:L.Blocks)
        {
            S.At(Block.Min); S.At(Block.Max); S.Add(Block.Raised); S.Add(Block.AlongY);
            S.Add(FMath::RoundToInt(Block.Ladder*10.));
        }
        S.Add(L.Supply.Num());
        for (const auto& Crate:L.Supply) S.At(Crate);
        S.Add(L.Kind.Num());
        for (const auto Kind:L.Kind) S.Add(Kind);
        return S.Result();
    }
    inline uint32 Campaign(int32 Map,uint32 Props,FVector Origin,FVector Exit,FVector Gate)
    {
        FStamp S{Props};
        S.Add(Map); S.At(Origin); S.At(Exit); S.At(Gate);
        for (const auto& Site:FrontierRuins::Sites)
        {
            if(Site.level!=Map) continue;
            S.Add(Site.district); S.Add(int32(Site.kind)); S.Add(Site.x); S.Add(Site.y); S.Add(Site.z);
            S.Add(Site.yaw); S.Add(Site.scale); S.Add(Site.seed); S.Add(Site.fracture);
            FrontierRuins::Hulls(Site,[&](auto Centre,auto Span,double Angle){
                S.At(FVector(Centre.x,Centre.y,Centre.z)*100.);
                S.At(FVector(Span.x,Span.y,Span.z)*100.);
                S.Add(FMath::RoundToInt(Angle*10.));
            });
        }
        return S.Result();
    }
}
