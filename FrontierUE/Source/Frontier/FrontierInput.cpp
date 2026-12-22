#include "FrontierGame.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ChildActorComponent.h"
#include "Camera/CameraComponent.h"

void AFrontierPilot::Tick(float Seconds)
{
    Super::Tick(Seconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!bReady || !PC || !PC->IsLocalController() || Seconds <= 0) return;
#if WITH_DEV_AUTOMATION_TESTS
    if (bMenuProbe) InspectDeck();
#endif
    if (HandleDeck(*PC)) return;
    if (Life <= 0 || bCleared)
    {
        if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::TouchKeys[0]))
        {
            if (bCleared) UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/RedArsenal"),true,FString::Printf(TEXT("Pilot=%d?Launch"),RoleIndex));
            else Retry();
        }
        return;
    }
    // A held key can be reported as a new press when travel replaces the controller.
    if (bWaitForMapRelease)
    {
        if (GetWorld()->GetTimeSeconds()>.25f && !PC->IsInputKeyDown(EKeys::M))
            bWaitForMapRelease = false;
    }
    else if (PC->WasInputKeyJustPressed(EKeys::M))
    {
        const FName NextMap = bShip ? TEXT("/Game/Maps/RedArsenal") : TEXT("/Game/Maps/MapOne");
        UGameplayStatics::OpenLevel(this,NextMap,true,FString::Printf(TEXT("Pilot=%d?WaitForRelease?Launch"),RoleIndex));
        return;
    }
    const FKey Keys[] = { EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five };
    if (CanChoose())
    {
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Keys)); ++Index)
        {
            if (!PC->WasInputKeyJustPressed(Keys[Index])) continue;
            if (RoleIndex != Index) Choose(Index);
            break;
        }
    }
    if (!bReady) return;
    bool bSwapPressed=PC->WasInputKeyJustPressed(EKeys::Tab);
#if !UE_BUILD_SHIPPING
    // QA shortcut to the arena without simulating a completed map or granting rewards.
    if (!bShip && !bCheckpoint && PC->WasInputKeyJustPressed(EKeys::B))
    {
        bPractice = true;
        JobIndex = Campaign.Jobs.Num();
        bCheckpoint = true;
        Objective->SetVisibility(false);
        Retry();
    }
#endif
    FFrontierMotion::FInput Controls;
    const FVector Facing = GetActorForwardVector();
    Controls.FacingX = Facing.X;
    Controls.FacingY = Facing.Y;
    Controls.bGrounded = GetCharacterMovement()->IsMovingOnGround();
    Controls.Forward = float(PC->IsInputKeyDown(EKeys::W)) - float(PC->IsInputKeyDown(EKeys::S));
    Controls.Right = float(PC->IsInputKeyDown(EKeys::D)) - float(PC->IsInputKeyDown(EKeys::A));
    Controls.Turn = float(PC->IsInputKeyDown(EKeys::E)) - float(PC->IsInputKeyDown(EKeys::Q));
    bool bFire = PC->IsInputKeyDown(EKeys::SpaceBar);
    bool bPower = PC->WasInputKeyJustPressed(EKeys::C);
    Controls.bJump = PC->WasInputKeyJustPressed(EKeys::F);
    Controls.bDodge = PC->WasInputKeyJustPressed(EKeys::LeftShift);
    int32 Width = 0, Height = 0;
    PC->GetViewportSize(Width, Height);
    if (Width>0 && Height>0)
    {
        const FrontierTouch::FLayout Layout(Width,Height);
        FrontierTouch::FSample Sample;
        bool bTouchDown=false;
        for (int32 Finger=0;Finger<FrontierTouch::FSample::Fingers;++Finger)
        {
            auto& T=Sample.Contacts[Finger];
            float X=0,Y=0;
            PC->GetInputTouchState(static_cast<ETouchIndex::Type>(Finger),X,Y,T.Down);
            T.Point={X,Y};
            T.New=PC->WasInputKeyJustPressed(EKeys::TouchKeys[Finger]);
            bTouchDown |= T.Down || T.New;
        }
        // Some touch screens also submit a synthetic mouse press.
        float MX=0,MY=0;
        if (!bTouchDown && PC->GetMousePosition(MX,MY))
        {
            auto& Mouse=Sample.Contacts[FrontierTouch::FSample::Mouse];
            Mouse.Point={MX,MY};
            Mouse.Down=PC->IsInputKeyDown(EKeys::LeftMouseButton);
            Mouse.New=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
        }
        if (Deck.bSuppressFire) Sample=FrontierTouch::FSample{};
#if WITH_DEV_AUTOMATION_TESTS
        if (bStickProbe) InspectSticks(Layout,Sample);
#endif
        bool bMenuPressed=false;
        Pads.Read(Layout,Sample,bSwap,Controls,bFire,bPower,bSwapPressed,bMenuPressed);
        if (bMenuPressed)
        {
            Deck.bPaused=true;
            Deck.Role=RoleIndex;
            Deck.Destination=bShip ? 1 : 16;
            SetDeckOpen(true);
            return;
        }
    }
    else Pads.Clear();
    if (bSwapPressed)
    {
        Pads.Clear();
        bSwap=!bSwap;
        SaveChoices();
        Controls.bMoveHeld=Controls.bLookHeld=false;
        bFire=PC->IsInputKeyDown(EKeys::SpaceBar);
    }
    Flash -= Seconds;
    Hurt -= Seconds;
    CueDelay -= Seconds;
    const auto Frame = PilotMotion.Step(Seconds,Controls);
    if (Frame.TurnDegrees != 0)
        AddActorWorldRotation(FRotator(0,Frame.TurnDegrees,0));
    const FVector Direction(Frame.X,Frame.Y,0);
    if (Frame.bRollStep)
    {
        if (Frame.bStartedRoll) PlayCue(TEXT("Roll"));
        auto* Movement = GetCharacterMovement();
        Movement->Velocity.X = Movement->Velocity.Y = 0;
        if (Frame.RollCm > 0)
        {
            FHitResult Hit;
            AddActorWorldOffset(Direction * Frame.RollCm,true,&Hit);
            if (Hit.IsValidBlockingHit()) PilotMotion.BlockRoll();
        }
    }
    else
    {
        AddMovementInput(Direction,Direction.Size());
        if (Frame.bJump) Jump();
        else StopJumping();
    }
    FollowFloor(Seconds,Width,Height);
    UpdatePower(Seconds,bPower);
    if (!bShip) Advance(Seconds);
    Shoot(Seconds,bFire);
    if (!bShip) UpdateDuel(Seconds);
    UpdatePose(Seconds);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) InspectFrame();
#endif
}

void AFrontierPilot::FollowFloor(float Seconds, int32 Width, int32 Height)
{
    const bool bOnGround = GetCharacterMovement()->IsMovingOnGround();
    const float Z = PilotMotion.CameraZ(Feet().Z,bOnGround,Seconds);
    View->SetRelativeLocation(FVector(-FFrontierMotion::CameraBackCm,0,Z-GetActorLocation().Z));
    if (Width > 0 && Height > 0)
        View->SetFieldOfView(FFrontierMotion::HorizontalFov(float(Width)/Height));
}

FVector AFrontierPilot::MuzzleLocation() const
{
    return Suit->GetComponentTransform().TransformPosition(Campaign.Classes[RoleIndex].Muzzle);
}

void AFrontierPilot::UpdatePose(float Seconds)
{
    const bool bRoll = PilotMotion.Dodging();
    const float Speed = GetVelocity().Size2D();
    const float Walk = (bRoll || !GetCharacterMovement()->IsMovingOnGround()) ?
        0.f : FMath::Clamp(Speed / GetCharacterMovement()->MaxWalkSpeed,0.f,1.f);
    Stride = FMath::Fmod(Stride+Seconds*Speed*.024f,2.f*PI);
    Kick = FMath::Max(0.f,Kick-Seconds*8.f);
    const float StepAngle = FMath::Sin(Stride)*Walk*26.f;
    const float LifeAngle = Life <= 0 ? 88.f : 0.f;
    const float Loading = Reload > 0 ? 22.f : 0.f;
    if (Flash > 0) BarrelAngle = FMath::Fmod(BarrelAngle + Seconds*1280.f,360.f);

    // Every mesh is authored relative to its Unity joint. Roll around the centre of the capsule.
    const FRotator Fold(-360.f*PilotMotion.Progress(),0,LifeAngle);
    Suit->SetRelativeLocationAndRotation(Fold.RotateVector(FVector(0,0,-98)),Fold);
    auto RotateJoint = [this](FName Name, float Pitch, float RollAngle = 0)
    {
        if (auto* Joint = Joints.Find(Name)) (*Joint)->SetRelativeRotation(FRotator(Pitch,0,RollAngle));
    };
    RotateJoint(TEXT("legL"),StepAngle);
    RotateJoint(TEXT("legR"),-StepAngle);
    RotateJoint(TEXT("body"),-Walk*4.f);
    RotateJoint(TEXT("head"),-Kick*3.f);
    RotateJoint(TEXT("armL"),-StepAngle*.14f-Loading);
    RotateJoint(TEXT("armR"),Kick*5.f-Loading);
    RotateJoint(TEXT("weapon"),Kick*3.f-Loading);
    // The Titan rotor and housing have different pivots. Keep both aligned on reload.
    if (auto* Rotor = Joints.Find(TEXT("rotor")))
    {
        if (auto* Gun = Joints.Find(TEXT("weapon")))
        {
            const FVector Pivot = (*Gun)->GetRelativeLocation();
            const FRotator Tilt(Kick*3.f-Loading,0,0);
            (*Rotor)->SetRelativeLocation(Pivot + Tilt.RotateVector(RotorRest-Pivot));
            RotateJoint(TEXT("rotor"),Tilt.Pitch,BarrelAngle);
        }
    }
}
