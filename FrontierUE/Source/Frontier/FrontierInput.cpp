#include "FrontierGame.h"
#include "FrontierMenuSave.h"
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
    if (bStickProbe && Deck.bOpen && !Deck.bTravel)
    {
        using Page=FrontierDeck::EPage;
        const bool Options=StickFrame==264;
        if ((StickFrame!=264 && StickFrame!=274) || !Deck.bPaused ||
            Deck.Page!=(Options?Page::Options:Page::Home) || GetCharacterMovement()->IsComponentTickEnabled() ||
            Deck.Targets.IsEmpty() || Pads.Held(FrontierTouch::EControl::Left))
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_STICKS FAIL pause frame=%d"),StickFrame);
            StickFrame=-1;
            bStickProbe=false;
        }
        else DeckAction(FrontierDeck::EAction::Resume);
        return;
    }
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
    bool bCameraPressed=PC->WasInputKeyJustPressed(EKeys::V);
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
        bool bMenuPressed=false, bSettingsPressed=false;
        Pads.Read(Layout,Sample,bSwap,Controls,bFire,bPower,bSwapPressed,bMenuPressed,bCameraPressed,bSettingsPressed);
        if (bMenuPressed || bSettingsPressed)
        {
            OpenPause(bSettingsPressed);
            return;
        }
    }
    else Pads.Clear();
    if (bCameraPressed) CycleCamera();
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
    UpdatePose(Seconds,Frame);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) InspectFrame();
#endif
}

void AFrontierPilot::CycleCamera()
{
    Preferences->ViewMode=(Preferences->ViewMode+1)%3;
    SaveChoices();
}

void AFrontierPilot::FollowFloor(float Seconds, int32 Width, int32 Height)
{
    const bool Grounded=GetCharacterMovement()->IsMovingOnGround();
    const float Z=PilotMotion.CameraZ(Feet().Z,Grounded,Seconds);
    const float Aspect=Width>0 && Height>0 ? float(Width)/Height : 16.f/9.f;
    const int32 Mode=Preferences->ViewMode;
    UpdateCeiling(Mode!=0);
    if (Mode==0)
    {
        View->SetRelativeLocationAndRotation(FVector(-FFrontierMotion::CameraBackCm,0,Z-GetActorLocation().Z),
                                             FRotator(FFrontierMotion::CameraPitch,0,0));
        View->SetFieldOfView(FFrontierMotion::HorizontalFov(Aspect));
        ShoulderArm=1.f;
        bCloseCamera=false;
    }
    else
    {
        const FVector Eye(0,0,71);
        const FVector Offset(-305,88,53);
        if (Mode==1)
        {
            // Pull in instantly at a wall. Hysteresis prevents rapid first/third person flicker.
            const FTransform Pose=GetActorTransform();
            FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierShoulder),false,this);
            if (Suit->GetChildActor()) Params.AddIgnoredActor(Suit->GetChildActor());
            FHitResult Hit;
            float Allowed=1.f;
            if (GetWorld()->SweepSingleByChannel(Hit,Pose.TransformPosition(Eye),Pose.TransformPosition(Eye+Offset),
                FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(23.f),Params))
                Allowed=FMath::Clamp(float((Hit.Distance-4.f)/Offset.Size()),0.f,1.f);
            ShoulderArm=FMath::Min(Allowed,ShoulderArm+3.8f*Seconds);
            bCloseCamera=ShoulderArm<(bCloseCamera?.38f:.26f);
        }
        const bool Eyes=Mode==2 || bCloseCamera;
        const FVector Local=Eyes ? Eye : Eye+Offset*ShoulderArm;
        const FRotator Look=(FVector(1000,0,25)-Local).Rotation();
        View->SetRelativeLocationAndRotation(Local,Look);
        const float HalfAngle=FMath::DegreesToRadians(Eyes?33.f:30.f);
        View->SetFieldOfView(2.f*FMath::RadiansToDegrees(FMath::Atan(Aspect*FMath::Tan(HalfAngle))));
        AimEnd=TraceAim();
    }
    bEyes=Mode==2 || (Mode==1 && bCloseCamera);
    // Keep cloak visibility independent. A freshly spawned class can change the set of parts.
    for (auto& Pair:Joints)
    {
        const bool Gun=Pair.Key==TEXT("weapon") || Pair.Key==TEXT("rotor");
        const bool Visible=!bEyes || (Gun && !PilotMotion.Dodging());
        if (Pair.Value->IsVisible()!=Visible) Pair.Value->SetVisibility(Visible);
    }
}

FVector AFrontierPilot::MuzzleLocation() const
{
    return Suit->GetComponentTransform().TransformPosition(Campaign.Classes[RoleIndex].Muzzle);
}

FVector AFrontierPilot::VisualMuzzle() const
{
    static const FName Weapon(TEXT("weapon"));
    if (const auto* Gun = Joints.Find(Weapon))
        return (*Gun)->GetComponentTransform().TransformPosition(Campaign.Classes[RoleIndex].Muzzle-JointRest.FindRef(Weapon));
    return MuzzleLocation();
}

void AFrontierPilot::UpdatePose(float Seconds, const FFrontierMotion::FStep& Step)
{
    const bool Rolling = PilotMotion.Dodging();
    const bool Heavy = RoleIndex == 4;
    const auto* Move = GetCharacterMovement();
    const FVector VelocityLocal = GetActorQuat().UnrotateVector(GetVelocity());
    const float TurnRate = FMath::Clamp(Step.TurnDegrees/(Seconds*FFrontierMotion::TurnRate),-1.f,1.f);
    Gait.Advance(Seconds,float(VelocityLocal.X),float(VelocityLocal.Y),float(VelocityLocal.Size2D()),
        Move->MaxWalkSpeed,TurnRate,Move->IsMovingOnGround(),Rolling,Heavy,Reload);

    // Spin over the actual dodge direction, easing the start and the return to standing.
    const float RollT = PilotMotion.Progress();
    const float Tuck = FFrontierGait::Smooth(5.f*FMath::Min(RollT,1.f-RollT));
    FQuat Fold = FRotator(0,0,Life <= 0 ? 88.f : 0.f).Quaternion();
    if (Rolling)
    {
        const FVector Along = GetActorQuat().UnrotateVector(FVector(Step.X,Step.Y,0));
        Fold = FQuat(FVector(-Along.Y,Along.X,0).GetSafeNormal(),2.f*PI*FFrontierGait::Smooth(RollT));
    }
    Suit->SetRelativeLocationAndRotation(Fold.RotateVector(FVector(0,0,-98)),Fold);

    BreathPhase = FMath::Fmod(BreathPhase+Seconds*1.95f,2.f*PI);
    BarrelAngle = FMath::Fmod(BarrelAngle+Seconds*1280.f*Gait.Spin,360.f);
    const float Ground = (1.f-Gait.Air)*(1.f-Tuck);
    const float Walk = FFrontierGait::Smooth(Gait.Speed/.53f)*Ground;
    const float Swing = FMath::Sin(Gait.Phase*2.f*PI);
    const float Pivot = Gait.Turn*(1.f-Gait.Speed)*Ground;
    const float Drive = Gait.Speed*Ground;
    const float Breath = FMath::Sin(BreathPhase)*(1.f-Gait.Speed)*Ground;
    const float Kick = Gait.Recoil*(Heavy ? .48f : 1.f);
    const float Side = Gait.Side*Walk;
    const float Forward = Gait.Forward*Walk;
    const FVector Shift(-1.6f*Gait.Landing,-1.7f*Swing*Walk,
        .55f*Breath-(.7f+2.6f*Swing*Swing)*Drive-5.f*Gait.Landing);
    auto SetJoint = [this](FName Name, const FVector& Position, const FQuat& Rotation)
    {
        if (auto* Joint = Joints.Find(Name)) (*Joint)->SetRelativeLocationAndRotation(Position,Rotation);
    };

    // Each proxy leg is one rigid mesh. Place its lowest boot corner on the floor
    // during contact, then lift along the authored return curve without scaling it.
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Foot = Gait.Foot(Index != 0);
        const float Sign = Index ? 1.f : -1.f;
        const FName Name(Index ? TEXT("legR") : TEXT("legL"));
        const FVector Rest = JointRest.FindRef(Name);
        const float Pitch = Foot.Depth*(Forward < 0.f ? .34f : .43f)*Forward
            + Sign*(5.f*Swing*Pivot-15.f*Gait.Lead*Gait.Air)+23.f*Tuck;
        const float Roll = -.13f*Foot.Depth*Side-Sign*(5.f*FMath::Abs(Side)+2.f*Gait.Air);
        const FQuat Rotation = FRotator(Pitch,0,Roll).Quaternion();
        const FVector Up = Rotation.UnrotateVector(FVector::UpVector);
        const double Sole = Rest.Z*(1.-Up.Z)+6.6*Up.X+Sign*(Heavy ? 3.2 : 2.43)*Up.Y
            -(Heavy ? 18.15 : RoleIndex == 0 ? 17.52 : 17.02)*FMath::Abs(Up.X)
            -(Heavy ? 11.6 : 9.55)*FMath::Abs(Up.Y);
        const float Lift = .19f*Foot.Lift*Walk + 2.7f*FMath::Max(0.f,Sign*Swing)*FMath::Abs(Pivot);
        const double Height = FMath::Lerp(double(Shift.Z),Lift-Sole,double(Ground));
        SetJoint(Name,Rest+FVector(0,Shift.Y,Height),Rotation);
    }

    const FVector Hip = JointRest.FindRef(TEXT("body"));
    const FQuat Torso = FRotator(-7.f*Forward-4.f*Gait.Air-10.f*Gait.Landing-20.f*Tuck+Kick,
        -3.4f*Swing*Forward+3.f*Gait.Turn,4.f*Side+3.f*Gait.Turn+1.6f*Swing*Drive).Quaternion();
    auto Upper = [&](FVector Rest) { return Hip+Shift+Torso.RotateVector(Rest-Hip); };
    SetJoint(TEXT("body"),Hip+Shift,Torso);
    SetJoint(TEXT("head"),Upper(JointRest.FindRef(TEXT("head"))),
        FRotator(.9f*Breath-2.f*Kick-8.f*Tuck,5.f*Gait.Turn,2.f*Side).Quaternion());

    // Both hands, the gun and the rotor share a shoulder pivot. Additional axial
    // rotation on the Cyclone spins only its barrels, even during a reload.
    const FVector Shoulder = .5*(JointRest.FindRef(TEXT("armL"))+JointRest.FindRef(TEXT("armR")));
    const FVector Brace = Upper(Shoulder)+FVector(-2.2f*Kick,0,0);
    const FQuat Aim = FRotator(3.2f*Kick-21.f*Gait.Load-10.f*Tuck-4.f*Gait.Air
        +.6f*Breath-1.6f*Drive*Swing,Gait.Turn,1.8f*Side).Quaternion();
    static const FName Rotor(TEXT("rotor"));
    static const FName Assembly[] = { TEXT("armL"),TEXT("armR"),TEXT("weapon"),Rotor };
    for (FName Name : Assembly)
    {
        if (Name == Rotor && !Heavy) continue;
        // In first person set the gun below eye level on the right, with the rotor
        // following its pivot. The original gun mesh otherwise intersects the camera.
        const FVector GunRest=JointRest.FindRef(TEXT("weapon"));
        const FVector Rest=JointRest.FindRef(Name);
        const FVector Position = bEyes && (Name==TEXT("weapon") || Name==Rotor)
            ? FVector(40-2.2f*Kick,Heavy?34:24,Heavy?146:144)+.5*Shift+Aim.RotateVector(Rest-GunRest)
            : Brace+Aim.RotateVector(Rest-Shoulder);
        SetJoint(Name,Position,Name == Rotor ? Aim*FRotator(0,0,BarrelAngle).Quaternion() : Aim);
    }
}
