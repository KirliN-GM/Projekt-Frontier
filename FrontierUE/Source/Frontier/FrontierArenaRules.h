#pragma once
#include "FrontierArenas.h"

namespace FrontierArena
{
    enum EMode : uint8 { Random, Flags, Centre, Sites, Deathmatch };
    constexpr int32 Duration=180, SectorGoal=90, FlagGoal=3;
    constexpr double CaptureRadius=185., FlagRadius=115.;
    inline const TCHAR* Title(int32 Mode,bool EN)
    {
        switch(Mode)
        {
        case Flags:return EN?TEXT("CAPTURE THE FLAG"):TEXT("ZDOBĄDŹ FLAGĘ");
        case Centre:return EN?TEXT("HOLD THE SECTOR"):TEXT("UTRZYMAJ SEKTOR");
        case Sites:return EN?TEXT("CONTROL A / B / C"):TEXT("PUNKTY A / B / C");
        case Deathmatch:return TEXT("DEATHMATCH");
        default:return EN?TEXT("RANDOM"):TEXT("LOSOWY");
        }
    }

    inline int32 DrawMap(int32 Previous)
    {
        if(Previous<1 || Previous>FrontierArenas::Count) return FMath::RandRange(1,FrontierArenas::Count);
        const int32 Pick=FMath::RandRange(1,FrontierArenas::Count-1);
        return Pick>=Previous?Pick+1:Pick;
    }
    inline int32 DrawMode(int32 Pick)
    {
        return Pick>=Flags && Pick<=Deathmatch?Pick:FMath::RandRange(int32(Flags),int32(Deathmatch));
    }
    struct FParty
    {
        int32 Pick=Random,Last=0,Size=0,Roles[10]={};
        FGuid Owner,Allies[5];
        int32 QAVisits=0; FGuid QARun;
        bool Roll(const FGuid& Pilot,int32 Count,int32 Role,int32 Classes)
        {
            if(!Pilot.IsValid() || (Count!=1 && Count!=3 && Count!=5) || Role<0 || Role>=Classes) return false;
            const bool Keep=Owner==Pilot && Count==Size;
            Size=Count; Owner=Pilot; Last=DrawMap(Last);
            Allies[0]=Pilot; Roles[0]=Role;
            for(int32 I=1;I<Count*2;++I)
            {
                if(!(I%2) && Keep) continue;
                if(!(I%2)) Allies[I/2]=FGuid::NewGuid();
                Roles[I]=FMath::RandRange(0,Classes-1);
            }
            return true;
        }
    };
    // A seat ticket stays inside its game instance and is never part of a URL.
    struct FReturn
    {
        FGuid Owner,Ticket,Run;
        int32 Port=0,Count=0,Role=0,Map=0,Seat=-1,Pick=0;
        bool Versus=false;
        double Until=0;
        bool Valid(const FGuid& Profile) const
        {
            return Owner==Profile && Owner.IsValid() && Ticket.IsValid() && Run.IsValid() &&
                Seat>=0 && Seat<Count && Port>=1024 && Port<=65535 && FPlatformTime::Seconds()<Until;
        }
    };
    // Small transport payload. No player may submit a score, position or flag change.
    struct FBoard
    {
        uint8 Id=0,Mode=0,Pick=0,Time=Duration;
        uint8 Score[2]={},Bursts=0;
        int8 Carrier[2]={-1,-1},Owner[3]={-1,-1,-1},Progress[3]={};
        uint8 Contested=0;
        bool Valid(int32 Count) const
        {
            if(Id<1 || Id>FrontierArenas::Count || Mode<Flags || Mode>Deathmatch || Pick>Deathmatch ||
               (Pick && Mode!=Pick) || Time>Duration || Bursts>15 || Contested>7) return false;
            for(int32 I=0;I<2;++I)
                if(Carrier[I]<-1 || Carrier[I]>=Count || (Carrier[I]>=0 && (Mode!=Flags || Carrier[I]%2==I))) return false;
            for(int32 I=0;I<3;++I)
                if(Owner[I]<-1 || Owner[I]>1 || Progress[I]<-100 || Progress[I]>100) return false;
            return true;
        }
    };
    static_assert(sizeof(FBoard)==16);
    struct FMatch
    {
        FrontierArenas::FLayout Layout;
        FrontierArenas::FScene Scene;
        float Barrels[4]={32,32,32,32};
        float Capture[3]={},Held[2]={};
        FVector Via[10]={};
        double Replan[10]={};
        template<class Row>
        int32 Tick(FBoard& B,const Row* Players,int32 Count,float Dt,double Elapsed)
        {
            B.Time=uint8(FMath::Clamp(FMath::CeilToInt(Duration-Elapsed),0,Duration));
            const auto Alive=[&](int32 I){return I>=0 && I<Count && Players[I].HP>0 && Players[I].Online && Players[I].Lives;};
            const auto Near=[&](int32 I,FVector Spot,double Radius)
            {
                if(!Alive(I)) return false;
                const auto Here=Players[I].At();
                const FVector H(0,0,95);
                return FVector::DistSquared(Here,Spot)<=Radius*Radius && Layout.Clear(Here+H,Spot+H);
            };
            if(B.Mode==Flags)
            {
                // A dropped flag returns home. If both are away neither side can bank a point.
                for(int32 T=0;T<2;++T)
                    if(!Alive(B.Carrier[T])) B.Carrier[T]=-1;
                for(int32 T=0;T<2;++T)
                {
                    if(B.Carrier[T]>=0) continue;
                    for(int32 I=1-T;I<Count;I+=2)
                        if(Near(I,Layout.Flag(T),FlagRadius)) { B.Carrier[T]=int8(I); break; }
                }
                for(int32 T=0;T<2;++T)
                    if(B.Carrier[T]<0 && Near(B.Carrier[1-T],Layout.Flag(T),FlagRadius))
                    {
                        B.Carrier[1-T]=-1;
                        if(++B.Score[T]>=FlagGoal) return T;
                    }
            }
            else if(B.Mode==Centre || B.Mode==Sites)
            {
                B.Contested=0;
                B.Score[0]=B.Score[1]=0;
                for(int32 J=0;J<3;++J)
                {
                    if(B.Mode==Centre && J!=1) continue;
                    int32 Mask=0;
                    for(int32 I=0;I<Count;++I)
                        if(Near(I,Layout.Point(J),CaptureRadius)) Mask|=1<<(I%2);
                    if(Mask==3) B.Contested|=1u<<J;
                    else if(Mask)
                    {
                        const int32 T=Mask-1;
                        float& Value=Capture[J];
                        Value=FMath::Clamp(Value+(T?-1.f:1.f)*Dt/2.5f,-1.f,1.f);
                        if((B.Owner[J]==0 && Value<=0) || (B.Owner[J]==1 && Value>=0)) B.Owner[J]=-1;
                        if(FMath::Abs(Value)>=1.f) B.Owner[J]=int8(T);
                        B.Progress[J]=int8(FMath::RoundToInt(100.f*Value));
                    }
                    const int32 Side=B.Owner[J];
                    if(Side<0) continue;
                    if(Mask!=3) Held[Side]+=Dt;
                    if(B.Mode==Sites) ++B.Score[Side];
                }
                if(B.Mode==Centre)
                    for(int32 T=0;T<2;++T)
                    {
                        B.Score[T]=uint8(FMath::FloorToInt(Held[T]));
                        if(B.Score[T]>=SectorGoal) return T;
                    }
            }
            if(B.Time) return -1;
            if(B.Score[0]!=B.Score[1]) return B.Score[0]>B.Score[1]?0:1;
            if(B.Mode==Sites && FMath::Abs(Held[0]-Held[1])>.01f) return Held[0]>Held[1]?0:1;
            return 2;
        }
    };
}
