// Session housekeeping stays on the server. An election changes a display
// number only. No account ever inherits the inputs, profile or pose of another.
#include "FrontierMVP.h"

bool FFrontierLink::Replaceable() const
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(LocalRoster) return false;
#endif
    return Expedition && !World.Started && !World.Route.Gear;
}

bool FFrontierLink::AwaitingReturn() const
{
    for(int32 I=0;I<World.Joined;++I)
        if(!Seats[I].Departed && World.Rows[I].Lives &&
           (Now-Seats[I].Last>.60 || (Headless && !Seats[I].Address) ||
            (ExtractionFrame && Seats[I].Seen<ExtractionFrame))) return true;
    return false;
}

void FFrontierLink::ChooseLeader()
{
    if(!Expedition || Finish) return;
    uint8 Chosen=0;
    int32 Best=-1;
    for(int32 I=0;I<World.Joined;++I)
    {
        const auto& S=Seats[I];
        if(S.Departed || (World.Vacant&(1u<<I))) continue;
        const int32 Priority=(World.Rows[I].Lives>0?1:0)+(Now-S.Last<=.60?2:0);
        if(Priority>Best || (Priority==Best && World.Leader==I+1))
        {
            Chosen=uint8(I+1);
            Best=Priority;
        }
    }
    if(Chosen!=World.Leader)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_A1 LEADER previous=%d current=%d phase=%d stage=%d"),
            int32(World.Leader),int32(Chosen),int32(World.Route.Phase),World.Stage);
        World.Leader=Chosen;
        NextSave=0;
    }
}

void FFrontierLink::Vacate(int32 I)
{
    if(World.Started || I<0 || I>=World.Joined) return;
    // Uncommitted loopback lobby. Keep all other numbers and spawn sites.
    // The vacant slot is filled in place, never compacted into another seat.
    Seats[I]=FSeat{};
    World.Rows[I]=FRow{};
    World.Rows[I].Online=0;
    World.Rows[I].HP=0;
    World.Vacant|=uint8(1u<<I);
    World.Route.ReadyMask&=uint8(~(1u<<I));
    ChooseLeader();
}

bool FFrontierLink::DepartSeat(int32 I)
{
    auto& S=Seats[I];
    auto& R=World.Rows[I];
    if(S.Departed || Finish) return true;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(LocalRoster && !LocalRoster->Depart(I,R.Lives)) { Fail(TEXT("C13 departure not recorded")); return false; }
#endif
    R.Online=0;
    R.HP=0;
    S.Departed=true;
    S.Motion=FVector::ZeroVector;
    S.Fire=S.PendingCast=false;
    S.RushLeft=0;
    if(Expedition)
    {
        if(I==0) ++HostExits;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 EXIT seat=%d lives=%d"),I,R.Lives);
        ChooseLeader();
        NextSave=0;
    }
    return true;
}

void FFrontierLink::CreditStrike(int32 Target,const float* Shares,float Total,float Damage)
{
    if(!Expedition || Target<Max || Target>=Max+Targets || !(Total>0)) return;
    const auto& Foe=World.Rows[Target];
    double& Remaining=Ledger.Remaining[Target-Max];
    const double Pool=double(Foe.HP)+double(Foe.Armor);
    const double After=FMath::Max(0.,Pool-double(Damage));
    const double Credited=FrontierDisengage::Credit(Pool,After,Remaining);
    Remaining=FMath::Min(Remaining,After);
    if(Credited<=0.) return;
    // Split overkill pro rata. Environmental damage consumes the same budget.
    // Regeneration never replenishes an enemy's contribution pool.
    for(int32 I=0;I<World.Count;++I)
        Ledger.Players[I].Damage+=Credited*Shares[I]/Total;
}

void FFrontierLink::CloseLedger()
{
    if(!Expedition || World.MVP || World.Joined>3) return;
    FrontierMVP::FEntry Rows[3];
    for(int32 I=0;I<World.Joined;++I)
    {
        const auto& C=Ledger.Players[I];
        Rows[I]={I+1,C.Damage,C.Goals,C.Support,!Seats[I].Departed || World.Rows[I].Lives==0};
    }
    World.MVP=uint8(FrontierMVP::Select(Rows,World.Joined).Id);
}
