#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"

bool AFrontierPilot::VerifyMissionWorld()
{
    const int32 Count=FMath::Max(1,CoopSize());
    bool Valid=Shared==GetWorld()->GetGameState<AFrontierMissionState>() && Shared->Initializations==1 &&
        Shared->Roster.Num()==Count && Shared->Director.Get()==this && !Shared->BeginFrame(*this,GFrameCounter);
    for (int32 I=0;I<Count && Valid;++I)
    {
        auto* Pawn=Shared->Pilots[I].Get();
        auto* Person=Shared->Member(Shared->Crew.Seat[I].Id);
        Valid=Pawn && IsValid(Person) && Person->ClassIndex==Pawn->RoleIndex &&
            Pawn->Shared==Shared && Pawn->CrewSlot==I && Pawn->PilotGear &&
            Pawn->PilotGear->GetOwner()==Pawn && Pawn->ActiveAccount()==Person->Contribution.Id;
        if (I && Valid)
            Valid=Pawn!=this && !Pawn->IsActorTickEnabled() && Pawn->PilotGear!=PilotGear &&
                !Shared->BeginFrame(*Pawn,GFrameCounter+1) && Shared->LastFrame==GFrameCounter;
        for (int32 J=0;J<I && Valid;++J)
            Valid=Shared->Pilots[J].Get()!=Pawn && Shared->Crew.Seat[J].Id!=Person->Contribution.Id;
    }
    if (!Valid)
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_SHARED FAIL map=%d pilots=%d roster=%d builds=%d"),
            Shared->MapId,Count,Shared->Roster.Num(),Shared->Initializations);
        FPlatformMisc::RequestExit(false);
    }
    else if (Shared->Updates==1)
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_SHARED map=%d pilots=%d builds=1 separateKits=1 duplicateFrame=0"),Shared->MapId,Count);
    return Valid;
}

void AFrontierPilot::VerifyMissionResult()
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute"))) return;
    auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
    const bool Flight=FParse::Param(FCommandLine::Get(),TEXT("FrontierFlightTest"));
    const int32 Id=Shared->Winner.Id;
    const auto* Person=Shared->Member(Id);
    if (!Mode || Mode->Resolve(*this,true) || !Shared->bFinal || !Shared->bCleared ||
        !Person || !Person->Contribution.Eligible || Shared->Settlements!=1 ||
        (Flight && (Shared->Departures!=1 || Shared->Landings!=1)) || !VerifyMissionWorld())
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_SHARED FAIL settlement map=%d"),Shared->MapId);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_SHARED PASS map=%d pilots=%d worlds=1 landings=%d exits=%d mvp=%d"),
        Shared->MapId,Shared->Roster.Num(),Shared->Landings,Shared->Departures,Id);
}
#endif
