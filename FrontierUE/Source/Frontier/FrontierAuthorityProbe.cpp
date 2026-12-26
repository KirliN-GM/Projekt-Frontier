#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierHit.h"
#include "FrontierWeaponClock.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include <limits>

// This isolated process always terminates after the exercise. All commands use
// the same GameMode path as normal missions, with no controller or local save.
void AFrontierPilot::ProbeAuthority()
{
    if (++FrameIndex<6) return;
    if (!GetCharacterMovement()->IsMovingOnGround() && FrameIndex<90) return;
    int32 Checks=0,Errors=0;
    const auto Check=[&](bool OK,const TCHAR* Label)
    {
        ++Checks;
        if (!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUTHORITY FAIL map=%d role=%d check=%s"),Shared->MapId,RoleIndex,Label);
            ++Errors;
        }
    };
    ON_SCOPE_EXIT { FPlatformMisc::RequestExit(false); };
    auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
    auto* Sender=Shared->Member(ActiveAccount());
    Check(!GetController() && !HasMissionView() && Mode && Sender && CanAcceptInput() &&
        IsWeaponReady() && GetCharacterMovement()->IsMovingOnGround(),TEXT("initial authority"));
    if (Errors) return;
    Check(FFrontierHit::Verify(*this),TEXT("aim cover explosion and ragdoll"));
    Check(ProbeSupportAuthority(),TEXT("support"));
    const auto Start=NextMissionCommand();
    const auto Attempt=[&](FFrontierCommand C){ return Mode->AdmitOrder(*Sender,*this,C); };
    auto Invalid=Start;
    Invalid.Input.Fire=true;
    Invalid.Input.Forward=1.1f;
    Check(!Attempt(Invalid),TEXT("movement"));
    Invalid=Start;
    Invalid.Input.Yaw=std::numeric_limits<double>::quiet_NaN();
    Check(!Attempt(Invalid),TEXT("invalid aim"));
    Invalid=Start;
    Invalid.Input.Pitch=56;
    Check(!Attempt(Invalid),TEXT("pitch"));
    Invalid=Start;
    Invalid.Input.MouseLook=Invalid.Input.DirectAim=true;
    Check(!Attempt(Invalid),TEXT("ambiguous pose"));
    Invalid=Start;
    Invalid.Input.Slot=3;
    Check(!Attempt(Invalid),TEXT("kit slot"));
    Invalid=Start;
    Invalid.Sequence+=4097;
    Check(!Attempt(Invalid),TEXT("sequence window"));
    Invalid=Start;
    Invalid.Stream=FGuid::NewGuid();
    Check(!Attempt(Invalid),TEXT("different stream"));
    Invalid=Start;
    Invalid.Kind=EFrontierOrder(255);
    Check(!Attempt(Invalid),TEXT("unknown event"));
    if (CoopSize()>1)
    {
        auto* Other=Shared->Member(Shared->Crew.Seat[1].Id);
        auto* Guest=Shared->Pilots[1].Get();
        Check(Other && Guest && !Mode->AdmitOrder(*Other,*this,Start) &&
              !Mode->AdmitOrder(*Sender,*Guest,Guest->NextMissionCommand()) &&
              !Guest->SubmitMissionCommand(Guest->NextMissionCommand()),TEXT("foreign seat"));
    }
    const auto Reject=[&](const TCHAR* Label){
        const int32 Count=Shared->Debrief.Shots, Ammo=PilotGear->Ammo;
        const bool Admitted=Attempt(Start);
        Shoot(.1f,true,false);
        Check(!Admitted && Count==Shared->Debrief.Shots && Ammo==PilotGear->Ammo,Label);
    };
    { TGuardValue<bool> Final(Shared->bFinal,true); Reject(TEXT("mission ended")); }
    { TGuardValue<bool> Paused(Deck.bPaused,true); Reject(TEXT("menu")); }
    { TGuardValue<float> Dead(PilotGear->Life,0.f); Reject(TEXT("dead")); }
    { TGuardValue<int32> RoleGuard(Sender->ClassIndex,(RoleIndex+1)%6); Reject(TEXT("role mismatch")); }
    Check(NextMissionCommand().Sequence==Start.Sequence,TEXT("rejected commands do not steal sequence"));
    auto& Spec=Campaign.Classes[RoleIndex];
    const auto RefuseWeapon=[&](const TCHAR* Label){
        const int32 Count=Shared->Debrief.Shots, Ammo=PilotGear->Ammo;
        Shoot(.1f,true,false);
        Check(!IsWeaponReady() && Count==Shared->Debrief.Shots && PilotGear->Ammo==Ammo,Label);
    };
    { TGuardValue<FString> Other(Spec.Weapon,Campaign.Classes[(RoleIndex+1)%6].Weapon); RefuseWeapon(TEXT("wrong weapon")); }
    { TGuardValue<float> RangeGuard(Spec.Range,Spec.Range+1.f); RefuseWeapon(TEXT("forged range")); }
    { TGuardValue<float> SpeedGuard(Spec.Rate,Spec.Rate*2); RefuseWeapon(TEXT("forged rate")); }
    { TGuardValue<float> HitGuard(Spec.Hit,Spec.Hit*2); RefuseWeapon(TEXT("forged damage")); }
    { TGuardValue<int32> Extra(PilotGear->Ammo,Spec.Capacity+1); RefuseWeapon(TEXT("forged ammo")); }
    auto Press=NextMissionCommand();
    Press.Input.Fire=Press.Input.Reload=true;
    Check(Attempt(Press),TEXT("admitted"));
    bool Blocked=true;
    for (int32 I=0;I<128;++I)
    {
        auto Changed=Press;
        Changed.Input.Power=true;
        Changed.Sequence+=I;
        Blocked &= !Attempt(Changed);
    }
    Check(Blocked,TEXT("one pending input"));
    {
        TGuardValue<int32> Stale(Sender->ClassIndex,(RoleIndex+1)%6);
        const auto Sample=ConsumeOrder();
        Check(!Sample.Fire && !Sample.Reload,TEXT("revalidate before execution"));
    }
    Check(!Attempt(Press) && !PilotGear->Commands.Waiting(),TEXT("no postponed shot"));
    const float Dt=1.f/60.f;
    FFrontierMotion::FStep Step;
    auto Order=NextMissionCommand();
    Order.Input.Forward=Order.Input.Right=1;
    Order.Input.DirectAim=true;
    Order.Input.Yaw=42;
    Order.Input.Fire=true;
    Check(Attempt(Order),TEXT("normal fire"));
    const int32 Ammo=PilotGear->Ammo, Fired=Shared->Debrief.Shots;
    const float Before=Shared->Debrief.ActiveSeconds;
    SimulateMission(Dt,ConsumeOrder(),Step);
    Check(PilotGear->Ammo==Ammo-1 && Shared->Debrief.Shots==Fired+1,TEXT("one accepted trigger"));
    Check(FMath::IsNearlyEqual(GetActorRotation().Yaw,42.,.01) &&
        FMath::IsNearlyEqual(Step.X*Step.X+Step.Y*Step.Y,1.f,.001f),TEXT("server direction and speed"));
    Check(!Attempt(Order) && !ConsumeOrder().Fire,TEXT("duplicate after consumption"));
    Shoot(.00001f,true,false);
    Check(Shared->Debrief.Shots==Fired+1 && PilotGear->Ammo==Ammo-1,TEXT("cadence"));
    Check(FMath::IsNearlyEqual(Shared->Debrief.ActiveSeconds-Before,Dt,.001f),TEXT("clock independent of input count"));
    Order=NextMissionCommand();
    Order.Input.Reload=true;
    Check(Attempt(Order),TEXT("reload request"));
    SimulateMission(Dt,ConsumeOrder(),Step);
    Check(PilotGear->Reload>0,TEXT("reload start"));
    Shoot(.01f,true,false);
    Check(PilotGear->Ammo==Ammo-1 && Shared->Debrief.Shots==Fired+1,TEXT("reload blocks fire"));
    PilotGear->Reload=0;
    Order=NextMissionCommand();
    Order.Input.Jump=Order.Input.Dodge=true;
    Check(Attempt(Order),TEXT("jump request"));
    SimulateMission(Dt,ConsumeOrder(),Step);
    Check(Step.bJump && !Step.bStartedRoll,TEXT("grounded jump priority"));
    SimulateMission(Dt,Order.Input,Step);
    Check(!Step.bJump && !Step.bStartedRoll,TEXT("no double jump or roll"));
    StopJumping();
    PilotGear->PilotMotion.Stop();
    Order=NextMissionCommand();
    Order.Input.Dodge=true;
    Check(Attempt(Order),TEXT("roll request"));
    SimulateMission(Dt,ConsumeOrder(),Step);
    Check(Step.bStartedRoll && PilotGear->PilotMotion.Remaining()>7.9f,TEXT("start cooldown"));
    SimulateMission(Dt,Order.Input,Step);
    Check(!Step.bStartedRoll && Step.bRollStep,TEXT("no double roll"));
    const auto Facing=GetActorRotation();
    SimulateMission(Dt,Press.Input,Step,true);
    Check(Step.bRollStep && Facing.Equals(GetActorRotation(),.001) && !PilotGear->Reload &&
        Shared->Debrief.Shots==Fired+1,TEXT("passive ignores requests"));
    // Use the real weapon, shot trace and magazine. The lane above the map
    // keeps AI and cover from changing between runs. Starting on the last
    // cartridge guarantees that even the largest magazine has to reload.
    const auto Original=GetActorTransform();
    SetActorLocation(Original.GetLocation()+FVector(0,0,50000.),false,nullptr,ETeleportType::TeleportPhysics);
    PilotGear->PilotMotion=FFrontierMotion{};
    PilotGear->PowerLeft=0;
    AimPitch=0;
    int32 ExpectedShots=0,ExpectedAmmo=0;
    float ExpectedDelay=0,ExpectedReload=0;
    for (const int32 Hz:{15,30,60,120})
    {
        PilotGear->Ammo=1;
        PilotGear->GunDelay=PilotGear->Reload=0;
        const int32 Begin=Shared->Debrief.Shots;
        for (int32 Frame=0;Frame<Hz*10;++Frame)
            Shoot(1.f/Hz,true,false);
        const int32 Count=Shared->Debrief.Shots-Begin;
        if (Hz==15)
        {
            ExpectedShots=Count;
            ExpectedAmmo=PilotGear->Ammo;
            ExpectedDelay=PilotGear->GunDelay;
            ExpectedReload=PilotGear->Reload;
        }
        Check(Count>1 && Count==ExpectedShots && PilotGear->Ammo==ExpectedAmmo &&
            FMath::IsNearlyEqual(PilotGear->GunDelay,ExpectedDelay,.001f) &&
            FMath::IsNearlyEqual(PilotGear->Reload,ExpectedReload,.001f),TEXT("live burst and reload at four frame rates"));
    }
    SetActorTransform(Original,false,nullptr,ETeleportType::TeleportPhysics);
    if (!Errors)
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_AUTHORITY PASS map=%d role=%d seats=%d checks=%d flood=128 rates=4 rounds=%d"),
            Shared->MapId,RoleIndex,CoopSize(),Checks,ExpectedShots);
}
#endif
