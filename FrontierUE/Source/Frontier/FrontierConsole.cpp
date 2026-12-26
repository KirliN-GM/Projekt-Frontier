#include "FrontierConsole.h"

#include "FrontierGame.h"
#include "GameFramework/CharacterMovementComponent.h"

bool FFrontierField::QueryConsole(AFrontierPilot& P,int32& Id,int32& Code) const
{
    if (P.bCheckpoint || P.MapId<1 || P.MapId>int32(UE_ARRAY_COUNT(FrontierEncounters::Circuits))) return false;
    const FVector Here=P.Feet();
    const auto Nearby=[&](const FVector& Point)
    {
        return FVector::Dist2D(Here,Point)<=250. && FMath::Abs(Here.Z-Point.Z)<=115.;
    };
    const auto& Main=FrontierEncounters::Circuits[P.MapId-1];
    const auto& Side=FrontierEncounters::SideCodes[P.MapId-1];
    Id=P.JobIndex;
    if (P.Campaign.Jobs.IsValidIndex(Id) && Id<int32(UE_ARRAY_COUNT(Main)) && Main[Id] &&
        Nearby(P.Campaign.Jobs[Id].Point))
    {
        Code=Main[Id];
    }
    else if (Optional.IsValidIndex(Progress) && Progress<int32(UE_ARRAY_COUNT(Side)) && Nearby(Optional[Progress]))
    {
        Id=100+Progress;
        Code=Side[Progress];
    }
    else return false;
    return Code!=0 && Code>=-3 && Code<=4 && !P.Patrol.Solved(Id);
}

bool AFrontierPilot::QueryConsole(int32& Id,int32& Code)
{
    if (!bReady || Life<=0 || bCleared || Shuttle || Range.Active() || IsRushing() ||
        PilotMotion.Dodging() || !GetCharacterMovement()->IsMovingOnGround()) return false;
    if (!bShip) return Field.QueryConsole(*this,Id,Code);
    Id=Patrol.Nearby(*this);
    if (Id<0 || !Patrol.Mission.Open(Id==1?0:1)) return false;
    const int32 Variant=Patrol.Mission.Variant;
    Code=Id==0?1:Variant==0?0:Variant==1?-1:1;
    return true;
}

void AFrontierPilot::CloseConsole(bool bSuccess)
{
    if (Patrol.Panel<0) return;
    if (bSuccess)
    {
        if (bShip) Patrol.FinishObjective(*this,Patrol.Panel==1);
        else Patrol.Finished.Add(Patrol.Panel);
    }
    Patrol.Panel=INDEX_NONE;
    Patrol.Offered=INDEX_NONE;
    Patrol.SolvedTime=0.f;
    GetCharacterMovement()->SetComponentTickEnabled(true);
}

bool AFrontierPilot::AdvanceConsole(float Seconds)
{
    if (Patrol.Panel<0 || Patrol.SolvedTime<=0.f) return false;
    Patrol.SolvedTime-=Seconds;
    if (Patrol.SolvedTime<=0.f) CloseConsole(true);
    return true;
}

bool AFrontierPilot::ApplyConsole(EFrontierConsoleAction Action,int32 Choice)
{
    using EAction=EFrontierConsoleAction;
    if (!bReady || Life<=0 || bCleared || Shuttle || Range.Active() || IsRushing()) return false;
    if (Action==EAction::Open)
    {
        // Never trust a cached HUD offer or a puzzle code supplied by a client.
        int32 Id=INDEX_NONE,Code=0;
        if (Patrol.Panel>=0 || !QueryConsole(Id,Code) || Choice!=Id) return false;
        GetCharacterMovement()->StopMovementImmediately();
        PilotMotion.Stop();
        if (bShip && Code==0)
        {
            Patrol.FinishObjective(*this,true);
            return true;
        }
        GetCharacterMovement()->SetComponentTickEnabled(false);
        Patrol.Panel=Id;
        Patrol.PanelCode=Code;
        Patrol.Selection=0;
        Patrol.SolvedTime=0.f;
        if (Code>0) Patrol.Circuit.Open(Code);
        else Patrol.Receiver.Open(-Code);
        return true;
    }
    if (Patrol.Panel<0 || Patrol.SolvedTime>0.f || (Action!=EAction::Pick && Choice!=INDEX_NONE)) return false;
    if (Action==EAction::Cancel)
    {
        CloseConsole(false);
        return true;
    }
    const bool Radio=Patrol.PanelCode<0;
    if (Action==EAction::Hint) Choice=Radio?Patrol.Receiver.Assist():Patrol.Circuit.Next;
    else if (Action!=EAction::Pick) return false;
    // Both operations validate bounds before they can change the board.
    if (!(Radio?Patrol.Receiver.Step(Choice):Patrol.Circuit.Turn(Choice))) return false;
    Patrol.Selection=Choice;
    if ((Radio?Patrol.Receiver.Error():Patrol.Circuit.Optimal)==0) Patrol.SolvedTime=Radio?.5f:.42f;
    return true;
}
