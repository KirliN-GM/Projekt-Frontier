#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierFlight.h"
#include "GameFramework/CharacterMovementComponent.h"

bool AFrontierPilot::CanAcceptInput() const
{
    return bReady && !bCleared && !Shuttle && !Range.Active() && !Deck.bTravel &&
        !Deck.bOpen && !Deck.bPaused && !Crew.Status && !Crew.Lost &&
        (!CoopSize() || (NetworkDesk && !NetworkDesk->Directory.Grace(1)));
}

bool AFrontierPilot::SubmitMissionCommand(const FFrontierCommand& Order)
{
    if (!IsInGameThread() || !HasAuthority() || !CanAcceptInput()) return false;
    if (Order.Kind==EFrontierOrder::Retry)
    {
        bool Manual=!CoopSize();
#if WITH_DEV_AUTOMATION_TESTS
        Manual|=bCheckRun && Crew.Drill;
#endif
        if (!Manual || Life>0 || !Commands.Accept(Order)) return false;
        Retry();
        return true;
    }
    if (Life<=0 || (Order.Kind==EFrontierOrder::Frame && Patrol.Panel>=0) ||
        !Commands.Accept(Order)) return false;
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
void AFrontierPilot::SimulateMission(float Seconds,const FFrontierIntent& Input,FFrontierMotion::FStep& Step,bool Passive)
{
    Debrief.ActiveSeconds+=Seconds;
    AidFeedback=FMath::Max(0.f,AidFeedback-Seconds);
    if (Input.Slot!=INDEX_NONE) UseFirstAid(Input.Slot);
    if (!Input.Dodge && !Input.Power && Input.Switch) SwitchWeapon();
    if (Input.Reload && Reload<=0 && Ammo<Campaign.Classes[RoleIndex].Capacity)
        Reload=FMath::Max(.01f,Campaign.Classes[RoleIndex].Reload);
    if (Input.DirectAim && !PilotMotion.Dodging())
    {
        SetActorRotation(FRotator(0,Input.Yaw,0));
        AimPitch=Input.Pitch;
    }
    if (Passive)
    {
        PilotMotion.Stop();
        if (IsRushing()) ClearPower();
        StopJumping();
    }
    auto Controls=Input.Motion(GetActorForwardVector(),GetCharacterMovement()->IsMovingOnGround());
    Flash -= Seconds;
    Hurt -= Seconds;
    CueDelay -= Seconds;
    if (IsRushing()) Controls.bJump=Controls.bDodge=false;
    Step = PilotMotion.Step(Seconds,Controls);
    if (Step.TurnDegrees != 0)
        AddActorWorldRotation(FRotator(0,Step.TurnDegrees,0));
    const FVector Direction(Step.X,Step.Y,0);
    WorldFx.Tick(*this,Seconds);
    if (Life<=0) return;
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
            if (Hit.IsValidBlockingHit()) PilotMotion.BlockRoll();
        }
    }
    else if (!Passive)
    {
        AddMovementInput(Direction,Direction.Size(),true);
        if (Step.bJump) Jump();
        else StopJumping();
    }
    if (Input.MouseLook && !PilotMotion.Dodging())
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
    if (!bShip && !Passive) Advance(bRushStep?0.f:Seconds);
    Shoot(Seconds,(Input.Fire || Automatic) && !bRushStep,Automatic);
    if (!bShip)
    {
        Field.Tick(*this,Seconds);
        if (Life>0) UpdateDuel(Seconds);
    }
    else Patrol.Tick(*this,Seconds);
}

FVector AFrontierPilot::MuzzleLocation() const
{
    const FVector Pivot(0,0,123);
    const FVector Local=Pivot+FRotator(AimPitch,0,0).RotateVector(Campaign.Classes[RoleIndex].Muzzle-Pivot);
    return GetActorTransform().TransformPosition(Local-FVector(0,0,98));
}
