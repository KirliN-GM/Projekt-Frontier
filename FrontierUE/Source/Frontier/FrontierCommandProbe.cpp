#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierCareer.h"
#include "Camera/CameraComponent.h"
#include "Components/ChildActorComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include <limits>

void AFrontierPilot::DriveArena(FFrontierIntent& Input) const
{
    const bool Evac=Shared->bShip?Shared->Patrol.Mission.Cleared(4):Shared->Duel.HP<=0;
    const FVector Goal=Evac?(Shared->bShip?FVector(FrontierShip::EvacNorth,FrontierShip::EvacEast,0):Campaign.Exit):
        (Shared->bShip?Shared->Patrol.Guards.Last().Location:BossPosition());
    const FVector Delta=Goal-Feet();
    const double Distance=Delta.Size2D();
    Input.DirectAim=true;
    Input.Yaw=Delta.GetSafeNormal2D().Rotation().Yaw;
    Input.Forward=Evac?(Distance>80.?1.f:0.f):Distance>1280.?1.f:Distance<590.?-.6f:0.f;
    Input.Right=!Evac && Distance<1660.?((FrameIndex/84)%2?.68f:-.68f):0.f;
    Input.Fire=!Evac;
    Input.Power=!Evac && RoleIndex!=4 && PilotGear->PowerCooldown<=0 && PilotGear->PowerLeft<=0;
}

// The cooked Windows client initially spawns a local player. Remove it before
// advancing the first mission frame. Assert absence throughout both flights,
// console puzzles, respawn, boss combat and extraction, not just at startup.
bool AFrontierPilot::VerifyNoController()
{
    auto* Instance=GetGameInstance();
    if (auto* PC=Cast<APlayerController>(GetController()))
    {
        auto* Player=PC->GetLocalPlayer();
        PC->UnPossess();
        if (Player) Instance->RemoveLocalPlayer(Player);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_HEADLESS detached map=%d controllers=%d players=%d render=%d"),
            Shared->MapId,GetWorld()->GetNumPlayerControllers(),Instance->GetNumLocalPlayers(),int32(FApp::CanEverRender()));
    }
    if (GetController() || GetWorld()->GetNumPlayerControllers()!=0 || Instance->GetNumLocalPlayers()!=0 ||
        HasMissionView() || View->IsActive() || Suit->GetChildActor() || MusicPlayer || RadioVoice ||
        !Audio.IsEmpty() || !Joints.IsEmpty() || !FParse::Param(FCommandLine::Get(),TEXT("nullrhi")) ||
        !FParse::Param(FCommandLine::Get(),TEXT("NoSound")))
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_HEADLESS FAIL unexpected controller, render or audio dependency"));
        FPlatformMisc::RequestExit(false);
        return false;
    }
    return true;
}

// Real pilot, weapon, health, physics and a volatile career. Re-delivery is
// attempted both while queued and after consumption, with altered payloads.
void AFrontierPilot::ProbeCommands()
{
    if (FrameIndex++<4) return; // settle the capsule
    bool OK=RoleIndex==1 && !CoopSize() && !HasMissionView() && !GetController();
    TGuardValue<bool> PermitTestInventory(bCheckRun,false);
    for (int32 I=0;I<128 && (Career->Kits(0)<2 || Career->Kits(1)<2 || Career->Kits(2)<2);++I)
        if (!Career->RecordEvacuation(RoleIndex,0,0,Shared->MapId)) break;
    const float Max=Campaign.Classes[RoleIndex].HP;
    const float Dt=1.f/30.f;
    const int32 AmmoBefore=PilotGear->Ammo;
    const int32 ShotsBefore=Shared->Debrief.Shots;
    const auto Before=Shared->Debrief.ActiveSeconds;
    auto Request=NextMissionCommand();
    FFrontierMotion::FStep Frame;
    for (int32 Slot=0;Slot<3;++Slot)
    {
        PilotGear->Life=Max*.1f;
        const int32 Stock=Career->Kits(Slot);
        const auto Rev=Career->CurrentRevision();
        auto Order=NextMissionCommand();
        Order.Input.Slot=Slot;
        if (!Slot)
        {
            Order.Input.Fire=true;
            Order.Input.Forward=1;
            Order.Input.Power=true;
            Request=Order;
        }
        OK &= SubmitMissionCommand(Order) && !SubmitMissionCommand(Order);
        auto Changed=Order;
        Changed.Input.Slot=(Slot+1)%3;
        OK &= !SubmitMissionCommand(Changed);
        SimulateMission(Dt,PilotGear->Commands.Take(),Frame);
        if (!Slot) OK &= Frame.X*Frame.X+Frame.Y*Frame.Y>.99f && PilotGear->PowerCooldown>0.f;
        OK &= !SubmitMissionCommand(Order) && !SubmitMissionCommand(Changed) && Stock>=2 &&
            Career->Kits(Slot)==Stock-1 && Career->CurrentRevision()==Rev+1 &&
            FMath::IsNearlyEqual(PilotGear->Life,Max*(Slot==2?.9f:.6f),.01f);
    }
    // An empty frame advances the world but cannot repeat a pressed action.
    SimulateMission(Dt,PilotGear->Commands.Take(),Frame);
    OK &= !SubmitMissionCommand(Request) && !PilotGear->Commands.Waiting() && PilotGear->Ammo==AmmoBefore-1 &&
        Shared->Debrief.Shots==ShotsBefore+1 && FMath::IsNearlyZero(Frame.X) && FMath::IsNearlyZero(Frame.Y) &&
        FMath::IsNearlyEqual(Shared->Debrief.ActiveSeconds-Before,4.f*Dt,.0001f);
    auto Bad=NextMissionCommand();
    Bad.Input.Slot=3; OK &= !SubmitMissionCommand(Bad);
    Bad.Input.Slot=INDEX_NONE; Bad.Input.Forward=7; OK &= !SubmitMissionCommand(Bad);
    Bad=NextMissionCommand(); Bad.Stream=FGuid::NewGuid(); OK &= !SubmitMissionCommand(Bad);
    OK &= !SubmitConsole(EFrontierConsoleAction::Open,9000) && Shared->Patrol.Panel<0 && !SubmitRetry();
    // Opening the co-op overlay must keep the dodge cooldown moving.
    FFrontierMotion::FInput Roll;
    Roll.bDodge=true;
    OK &= PilotGear->PilotMotion.Step(Dt,Roll).bStartedRoll;
    const float Cooldown=PilotGear->PilotMotion.Remaining();
    const float Time=Shared->Debrief.ActiveSeconds;
    AimPitch=12.f;
    CrewStatus(Dt);
    OK &= PilotGear->PilotMotion.Remaining()<Cooldown && Shared->Debrief.ActiveSeconds>Time && AimPitch==12.f &&
        Shared->Debrief.Shots==ShotsBefore+1;
    if (OK)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMMAND PASS controllers=0 shots=1 move=1 power=1 kits=1,1,1 idle=1 status=1"));
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMMAND FAIL ammo=%d shots=%d life=%.2f"),AmmoBefore-PilotGear->Ammo,Shared->Debrief.Shots-ShotsBefore,PilotGear->Life);
    }
    FPlatformMisc::RequestExit(false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCommandTest,"Frontier.Data.CommandStream",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierCommandTest::RunTest(const FString&)
{
    FFrontierCommandStream A,B;
    A.Begin(); B.Begin();
    auto First=A.Next();
    First.Input.Fire=true;
    TestFalse(TEXT("Wrong pilot"),B.Accept(First));
    TestTrue(TEXT("One frame"),A.Accept(First));
    TestFalse(TEXT("No overwrite or double tick"),A.Accept(A.Next()));
    TestTrue(TEXT("Consume exactly once"),A.Take().Fire && !A.Take().Fire);
    First.Input.Slot=1;
    TestFalse(TEXT("Same id with new payload"),A.Accept(First));
    auto Next=A.Next();
    Next.Sequence+=2;
    TestTrue(TEXT("Missing samples do not block the next"),A.Accept(Next));
    A.Discard();
    TestFalse(TEXT("Expired sample"),A.Accept(Next));
    --Next.Sequence;
    TestFalse(TEXT("Delayed sample"),A.Accept(Next));
    auto Invalid=A.Next();
    Invalid.Input.YawDelta=std::numeric_limits<double>::quiet_NaN();
    TestFalse(TEXT("Not finite"),A.Accept(Invalid));
    Invalid=A.Next();
    Invalid.Sequence+=5000;
    TestFalse(TEXT("Bad jump cannot poison the cursor"),A.Accept(Invalid));
    for (const auto Action:{EFrontierOrder::Terminal,EFrontierOrder::Retry})
    {
        auto Event=A.Next(); Event.Kind=Action;
        TestTrue(TEXT("Discrete event"),A.Accept(Event) && !A.Accept(Event) && !A.Waiting());
    }
    auto Old=A.Next(); A.Begin();
    TestFalse(TEXT("Previous seat or mission"),A.Accept(Old));
    TestTrue(TEXT("Released frame"),A.Accept(A.Next()) && A.Take().Slot==INDEX_NONE);
    return !HasAnyErrors();
}
#endif
