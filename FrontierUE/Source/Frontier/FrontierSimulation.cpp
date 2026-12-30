#include "FrontierGame.h"
#include "FrontierWeaponClock.h"
#include "FrontierCareer.h"
#include "FrontierFlight.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

bool AFrontierPilot::HasMissionAuthority() const
{
    return IsInGameThread() && HasAuthority() && GetNetMode()!=NM_Client &&
        IsValid(Shared.Get()) && Shared->HasAuthority() && Shared->GetWorld()==GetWorld() &&
        !IsCrewProxy() && Shared->Director.Get()==this && Shared->Pilots[0].Get()==this &&
        !Shared->bFinal && !Shared->bCleared;
}

bool AFrontierPilot::IsMissionRoleValid() const
{
    if (!Shared || CrewSlot!=0 || !Campaign.Classes.IsValidIndex(RoleIndex) ||
        !BaseClasses.IsValidIndex(RoleIndex) || RoleIndex<0 || RoleIndex>=6 ||
        Shared->Crew.Count<0 || Shared->Crew.Count>3) return false;
    const auto& Seat=Shared->Crew.Seat[0];
    const auto* Person=Shared->Member(Seat.Id);
    if (!Person || Seat.Id!=1 || Seat.Id!=ActiveAccount() || Person->ClassIndex!=RoleIndex || Seat.Role!=RoleIndex ||
        Person->GetWorld()!=GetWorld() || !Person->HasAuthority() || !Career ||
        !Person->BoundProfile.IsValid() || Person->BoundProfile!=Career->OwnerId() ||
        Person->Recipient.Get()!=Career.Get()) return false;
    if (!CoopSize()) return Seat.Id==1;
    return NetworkDesk && RoleIndex==Shared->Crew.OwnerRole && Shared->Crew.Room>0 && NetworkDesk->Directory.RoomOf(Seat.Id)==Shared->Crew.Room &&
        NetworkDesk->Directory.Member(Seat.Id).Role==RoleIndex;
}

// Sender comes exclusively from the controlling server seat. No account,
// loadout, position, delta time, target, impact or damage travels in Order.
bool AFrontierMode::AdmitOrder(AFrontierMemberState& Sender,AFrontierPilot& Pilot,const FFrontierCommand& Order)
{
    if (!IsInGameThread() || !HasAuthority() || GetNetMode()==NM_Client || GetWorld()!=Pilot.GetWorld() ||
        GetWorld()->GetAuthGameMode()!=this || !Pilot.HasMissionAuthority() || !Pilot.IsMissionRoleValid() ||
        Pilot.Shared->Member(Pilot.ActiveAccount())!=&Sender || !Pilot.CanAcceptInput()) return false;
    if (Order.Kind==EFrontierOrder::Frame && (!Order.Input.Valid() ||
        (Order.Input.DirectAim && Order.Input.MouseLook) || Order.Choice!=INDEX_NONE)) return false;
    if (!Pilot.AdmitValidatedOrder(Order)) return false;
    if (Order.Kind==EFrontierOrder::Frame)
    {
        Pilot.PilotGear->AdmittedMember=&Sender;
        Pilot.PilotGear->AdmittedRole=Pilot.RoleIndex;
    }
    return true;
}

FFrontierIntent AFrontierPilot::ConsumeOrder()
{
    auto& Kit=*PilotGear;
    const bool Accept=Kit.Commands.Waiting() && CanAcceptInput() && PilotGear->Life>0 &&
        Shared->Patrol.Panel<0 && Kit.AdmittedRole==RoleIndex && Kit.AdmittedMember.IsValid() &&
        Kit.AdmittedMember.Get()==Shared->Member(ActiveAccount());
    const auto Input=Kit.Commands.Take();
    Kit.AdmittedRole=INDEX_NONE;
    Kit.AdmittedMember.Reset();
    if (Accept) return Input;
    FFrontierIntent Idle;
    Idle.AllowPitch=true;
    return Idle;
}

bool AFrontierPilot::CanAcceptInput() const
{
    if (HasMissionView())
    {
        const auto* PC=Cast<APlayerController>(GetController());
        if (!PC || !PC->IsLocalController() || PC->GetPawn()!=this || PC!=GetWorld()->GetFirstPlayerController())
            return false;
    }
    return bReady && HasMissionAuthority() && IsMissionRoleValid() && !Shared->Shuttle && !Range.Active() && !Deck.bTravel &&
        !Deck.bOpen && !Deck.bPaused && !Shared->Crew.Status && !Shared->Crew.Lost && !Shared->Crew.Spectating &&
        (!CoopSize() || (!NetworkDesk->Directory.Grace(1) && NetworkDesk->Directory.CanAct(ActiveAccount())));
}

bool AFrontierPilot::SubmitMissionCommand(const FFrontierCommand& Order)
{
    if (!HasMissionAuthority()) return false;
    auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
    auto* Sender=Shared->Member(ActiveAccount());
    return Mode && Sender && Mode->AdmitOrder(*Sender,*this,Order);
}

bool AFrontierPilot::AdmitValidatedOrder(const FFrontierCommand& Order)
{
    if (Order.Kind==EFrontierOrder::Retry)
    {
        if (Shared->Survival.Active) return false; // Restart requires a new run identity.
        bool Manual=!CoopSize();
#if WITH_DEV_AUTOMATION_TESTS
        Manual|=bCheckRun && Shared->Crew.Drill;
#endif
        if (!Manual || PilotGear->Life>0 || !PilotGear->Commands.Accept(Order)) return false;
        Retry();
        return true;
    }
    if (PilotGear->Life<=0 || (Order.Kind==EFrontierOrder::Frame && Shared->Patrol.Panel>=0) ||
        !PilotGear->Commands.Accept(Order)) return false;
    // Consume a valid sequence before performing an action, even when the
    // requested console is out of reach or the requested slot is empty.
    if (Order.Kind==EFrontierOrder::Terminal)
        return ApplyConsole(Order.Action,Order.Choice);
    return true;
}

bool AFrontierPilot::SendCommand(const FFrontierCommand& Order)
{
    const bool Accepted=SubmitMissionCommand(Order);
#if WITH_DEV_AUTOMATION_TESTS
    if (bReplayCommands)
    {
        if (SubmitMissionCommand(Order))
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMMAND FAIL accepted duplicate"));
        ++ReplayChecks;
        if (Order.Kind==EFrontierOrder::Terminal) ++ReplayPanels;
    }
#endif
    return Accepted;
}

bool AFrontierPilot::SubmitConsole(EFrontierConsoleAction Action,int32 Choice)
{
    auto Order=NextMissionCommand();
    Order.Kind=EFrontierOrder::Terminal;
    Order.Action=Action;
    Order.Choice=Choice;
    return SendCommand(Order);
}

bool AFrontierPilot::SubmitRetry()
{
    auto Order=NextMissionCommand();
    Order.Kind=EFrontierOrder::Retry;
    return SendCommand(Order);
}

// Shared by human, route, idle and externally driven pilots. Neither a view
// nor a controller is consulted here. World time, never packet count, is dt.
void AFrontierPilot::SimulateMission(float Seconds,const FFrontierIntent& OrderInput,FFrontierMotion::FStep& Step,bool Passive)
{
    FFrontierIntent Idle;
    Idle.AllowPitch=true;
    const auto& Input=Passive?Idle:OrderInput;
    if (!HasMissionAuthority() || !IsMissionRoleValid() || !(Seconds>0.f && Seconds<=.5f) ||
        !(PilotGear->Life>0.f) || !Input.Valid()) return;
    if (!Passive && !CanAcceptInput()) return;
    Shared->Debrief.ActiveSeconds+=Seconds;
    AidFeedback=FMath::Max(0.f,AidFeedback-Seconds);
    if (Input.Slot!=INDEX_NONE) UseFirstAid(Input.Slot);
    if (!Input.Dodge && !Input.Power && Input.Switch) SwitchWeapon();
    // Dodge and rush block firing but the magazine timer runs through both.
    if (Input.Reload && !Input.Switch && IsWeaponReady())
    {
        const auto& Weapon=Campaign.Classes[RoleIndex];
        FrontierWeaponClock::StartReload(Weapon.Capacity,PilotGear->Ammo,Weapon.Reload,PilotGear->Reload);
    }
    if (Input.DirectAim && !PilotGear->PilotMotion.Dodging())
    {
        SetActorRotation(FRotator(0,Input.Yaw,0));
        AimPitch=Input.Pitch;
    }
    if (Passive)
    {
        // A status overlay must not cancel an action already accepted.
        // A disconnected pilot, unlike a pilot viewing status, stays idle.
        if (CoopSize() && NetworkDesk && (NetworkDesk->Directory.Grace(1) ||
            !NetworkDesk->Directory.CanAct(ActiveAccount())))
        {
            PilotGear->PilotMotion.Stop();
            if (IsRushing()) ClearPower();
        }
        StopJumping();
    }
    auto Controls=Input.Motion(GetActorForwardVector(),GetCharacterMovement()->IsMovingOnGround());
    Flash -= Seconds;
    Hurt -= Seconds;
    CueDelay -= Seconds;
    if (IsRushing()) Controls.bJump=Controls.bDodge=false;
    Step = PilotGear->PilotMotion.Step(Seconds,Controls);
    if (Step.TurnDegrees != 0)
        AddActorWorldRotation(FRotator(0,Step.TurnDegrees,0));
    const FVector Direction(Step.X,Step.Y,0);
    Shared->WorldFx.Tick(*this,Seconds);
    if (PilotGear->Life<=0) { RecoverEnemies(0.f); return; }
    LogTimer+=Seconds;
    if (LogTimer>=12.f)
    {
        if (CanRecordCareer()) bCareerWriteError|=!Career->FlushLog();
        LogTimer=0;
    }
    UpdatePower(Seconds,Input.Power,Direction,Controls.bGrounded && !Step.bJumpStep && !Step.bRollStep);
    const bool bRushStep=IsRushing();
    if (bRushStep)
    {
        StopJumping();
        AdvanceRush(Seconds);
    }
    else if (Step.bRollStep)
    {
        if (Step.bStartedRoll) PlayCue(TEXT("Roll"));
        auto* Movement = GetCharacterMovement();
        Movement->Velocity.X = Movement->Velocity.Y = 0;
        if (Step.RollCm > 0)
        {
            FHitResult Hit;
            AddActorWorldOffset(Direction * Step.RollCm,true,&Hit);
            if (Hit.IsValidBlockingHit()) PilotGear->PilotMotion.BlockRoll();
        }
    }
    else if (!Passive)
    {
        AddMovementInput(Direction,Direction.Size(),true);
        if (Step.bJump) Jump();
        else StopJumping();
    }
    if (Input.MouseLook && !PilotGear->PilotMotion.Dodging())
    {
        AddActorWorldRotation(FRotator(0,Input.YawDelta,0));
        AimPitch+=Input.PitchDelta;
    }
    AimPitch=FrontierFlight::Pitch(AimPitch,Input.StickPitch,Input.PitchKey,
        Input.ResetPitch,Input.AllowPitch,Seconds);
    const bool Looking=Controls.bLookHeld || Controls.Turn!=0 || Input.PitchKey!=0 || Input.MouseLook;
    const bool Automatic=Input.Assist && !Input.Fire && !bRushStep && !Step.bRollStep &&
        AcquireTarget(Seconds,Looking,Input.Priority,Input.AllowPitch);
    if (!Automatic) AutoTarget=INDEX_NONE;
    if (!Shared->bShip && !Passive) Advance(bRushStep?0.f:Seconds);
    Shoot(Seconds,(Input.Fire || Automatic) && !bRushStep && !Step.bRollStep,Automatic);
    if (!Shared->bShip)
    {
        Shared->Field.Tick(*this,Seconds);
        if (PilotGear->Life>0 && !Shared->Survival.Active) UpdateDuel(Seconds);
    }
    else Shared->Patrol.Tick(*this,Seconds);
    RecoverEnemies(Seconds);
    if (CoopStage()>Shared->CapturedStage && !Shared->bFinal)
    {
        TArray<uint8> Snapshot;
        if (Shared->CaptureObjects(Snapshot))
        {
            Shared->CheckpointObjects=MoveTemp(Snapshot);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_OBJECTS map=%d stage=%d bytes=%d"),
                Shared->MapId,CoopStage(),Shared->CheckpointObjects.Num());
        }
        else
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_OBJECTS FAIL map=%d stage=%d"),Shared->MapId,CoopStage());
        Shared->CapturedStage=CoopStage();
    }
}

FVector AFrontierPilot::MuzzleLocation() const
{
    const FVector Pivot(0,0,123);
    const FVector Local=Pivot+FRotator(AimPitch,0,0).RotateVector(Campaign.Classes[RoleIndex].Muzzle-Pivot);
    return GetActorTransform().TransformPosition(Local-FVector(0,0,98));
}
