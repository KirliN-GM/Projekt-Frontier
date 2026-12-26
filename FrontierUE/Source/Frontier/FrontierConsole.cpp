#include "FrontierConsole.h"

#include "FrontierGame.h"
#include "GameFramework/CharacterMovementComponent.h"

bool FFrontierField::QueryConsole(AFrontierPilot& P,int32& Id,int32& Code) const
{
    if (P.Shared->bCheckpoint || P.Shared->MapId<1 || P.Shared->MapId>int32(UE_ARRAY_COUNT(FrontierEncounters::Circuits))) return false;
    const FVector Here=P.Feet();
    const auto Nearby=[&](const FVector& Point)
    {
        return FVector::Dist2D(Here,Point)<=250. && FMath::Abs(Here.Z-Point.Z)<=115.;
    };
    const auto& Main=FrontierEncounters::Circuits[P.Shared->MapId-1];
    const auto& Side=FrontierEncounters::SideCodes[P.Shared->MapId-1];
    Id=P.Shared->JobIndex;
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
    return Code!=0 && Code>=-3 && Code<=4 && !P.Shared->Patrol.Solved(Id);
}

bool AFrontierPilot::QueryConsole(int32& Id,int32& Code)
{
    if (!bReady || PilotGear->Life<=0 || Shared->bCleared || Shared->Shuttle || Range.Active() || IsRushing() ||
        PilotGear->PilotMotion.Dodging() || !GetCharacterMovement()->IsMovingOnGround()) return false;
    if (!Shared->bShip) return Shared->Field.QueryConsole(*this,Id,Code);
    Id=Shared->Patrol.Nearby(*this);
    if (Id<0 || !Shared->Patrol.Mission.Open(Id==1?0:1)) return false;
    const int32 Variant=Shared->Patrol.Mission.Variant;
    Code=Id==0?1:Variant==0?0:Variant==1?-1:1;
    return true;
}

void AFrontierPilot::CloseConsole(bool bSuccess)
{
    if (Shared->Patrol.Panel<0) return;
    if (bSuccess)
    {
        if (Shared->bShip) Shared->Patrol.FinishObjective(*this,Shared->Patrol.Panel==1);
        else Shared->Patrol.Finished.Add(Shared->Patrol.Panel);
    }
    Shared->Patrol.Panel=INDEX_NONE;
    Shared->Patrol.Offered=INDEX_NONE;
    Shared->Patrol.SolvedTime=0.f;
    GetCharacterMovement()->SetComponentTickEnabled(true);
}

bool AFrontierPilot::AdvanceConsole(float Seconds)
{
    if (Shared->Patrol.Panel<0 || Shared->Patrol.SolvedTime<=0.f) return false;
    Shared->Patrol.SolvedTime-=Seconds;
    if (Shared->Patrol.SolvedTime<=0.f) CloseConsole(true);
    return true;
}

bool AFrontierPilot::ApplyConsole(EFrontierConsoleAction Action,int32 Choice)
{
    using EAction=EFrontierConsoleAction;
    if (!bReady || PilotGear->Life<=0 || Shared->bCleared || Shared->Shuttle || Range.Active() || IsRushing()) return false;
    if (Action==EAction::Open)
    {
        // Never trust a cached HUD offer or a puzzle code supplied by a client.
        int32 Id=INDEX_NONE,Code=0;
        if (Shared->Patrol.Panel>=0 || !QueryConsole(Id,Code) || Choice!=Id) return false;
        GetCharacterMovement()->StopMovementImmediately();
        PilotGear->PilotMotion.Stop();
        if (Shared->bShip && Code==0)
        {
            Shared->Patrol.FinishObjective(*this,true);
            return true;
        }
        GetCharacterMovement()->SetComponentTickEnabled(false);
        Shared->Patrol.Panel=Id;
        Shared->Patrol.PanelCode=Code;
        Shared->Patrol.Selection=0;
        Shared->Patrol.SolvedTime=0.f;
        if (Code>0) Shared->Patrol.Circuit.Open(Code);
        else Shared->Patrol.Receiver.Open(-Code);
        return true;
    }
    if (Shared->Patrol.Panel<0 || Shared->Patrol.SolvedTime>0.f || (Action!=EAction::Pick && Choice!=INDEX_NONE)) return false;
    if (Action==EAction::Cancel)
    {
        CloseConsole(false);
        return true;
    }
    const bool Radio=Shared->Patrol.PanelCode<0;
    if (Action==EAction::Hint) Choice=Radio?Shared->Patrol.Receiver.Assist():Shared->Patrol.Circuit.Next;
    else if (Action!=EAction::Pick) return false;
    // Both operations validate bounds before they can change the board.
    if (!(Radio?Shared->Patrol.Receiver.Step(Choice):Shared->Patrol.Circuit.Turn(Choice))) return false;
    Shared->Patrol.Selection=Choice;
    if ((Radio?Shared->Patrol.Receiver.Error():Shared->Patrol.Circuit.Optimal)==0) Shared->Patrol.SolvedTime=Radio?.5f:.42f;
    return true;
}
