#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierRewards.h"
#include "FrontierFlight.h"
#include "FrontierColony.h"
#include "FrontierMenuSave.h"
#include "FrontierMobile.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ChildActorComponent.h"
#include "Camera/CameraComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#endif

void AFrontierPilot::Tick(float Seconds)
{
    Super::Tick(Seconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!bReady || !PC || !PC->IsLocalController() || Seconds <= 0) return;
    if(NetworkDesk) NetworkDesk->Pump();
#if WITH_DEV_AUTOMATION_TESTS
    VerifyCrew();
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
    MixMusic();
    TickVoice();
    if (FrontierMobile::Enabled() && Preferences->bAdaptiveResolution && !GIsEditor &&
        !FApp::IsBenchmarking() && !bCheckRun && FApp::CanEverRender())
    {
        if(Deck.bOpen || Shuttle || bCleared || Life<=0 || Patrol.Panel!=INDEX_NONE || Range.Active())
        {
            if(SceneScale.Current!=SceneScale.Ceiling) SetSceneScale(SceneScale.Ceiling);
            SceneScale.Reset(SceneScale.Ceiling);
        }
        else
        {
            int32 Target=FrontierMobile::ActiveFPS(Preferences->FrameRate,Preferences->BatteryMode);
            if(GEngine && GEngine->GetMaxFPS()>0.f) Target=FMath::Min(Target,FMath::RoundToInt(GEngine->GetMaxFPS()));
            TrackFrameTime(FApp::GetDeltaTime(),Target);
        }
    }
    SmoothedFPS=FMath::FInterpTo(SmoothedFPS,1.f/Seconds,Seconds,4.f);
    if (!Deck.bOpen || (Deck.Page!=FrontierDeck::EPage::Profile && Deck.Page!=FrontierDeck::EPage::Stash &&
        Deck.Page!=FrontierDeck::EPage::Classes && Deck.Page!=FrontierDeck::EPage::Weapons &&
        Deck.Page!=FrontierDeck::EPage::Home))
        SuitRig.ClosePreview();
    if (Shuttle) { Fly(*PC,Seconds); return; }
    if (Range.Active()) { Range.Tick(*this,*PC,Seconds); return; }
    if (CoopSize() && !bCleared && CrewStep(*PC,Seconds)) return;
#if WITH_DEV_AUTOMATION_TESTS
    const bool WalkRoute=bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute"));
    // HandleDeck skips key release processing in test worlds.
    if (WalkRoute && Patrol.Panel<0) Deck.bSuppressFire=false;
#endif
    if (!IsRushing() && (bShip ? Patrol.HandleConsole(*this,*PC,Seconds)
        : !Deck.bOpen && !bCleared && Life>0 && Field.Console(*this,*PC,Seconds)))
    {
        if(CoopSize())
        {
            CrewStatus(Seconds);
            if(Life<=0)
            {
                Patrol.Panel=INDEX_NONE;
                Patrol.Offered=INDEX_NONE;
                GetCharacterMovement()->SetComponentTickEnabled(true);
            }
        }
        return;
    }
    if (HandleDeck(*PC)) return;
#if WITH_DEV_AUTOMATION_TESTS
    const bool TestArena=bCheckRun && bCheckpoint && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat"));
    if ((TestArena || WalkRoute) && Life<=0 && !bCleared)
    {
        if (Deaths>=(WalkRoute?100:40)) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT retry limit")); FPlatformMisc::RequestExit(false); return; }
        const auto Integrity=[&]() { return bShip?Patrol.Guards.Last().HP.Life+Patrol.Guards.Last().HP.Armor:Duel.HP+Duel.Armor; };
        const float Prev=Integrity();
        const bool WasArena=bCheckpoint;
        Retry();
        if (WalkRoute && TestRoute)
        {
            TestRoute->Restart();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE respawn map=%d count=%d arena=%d pos=%s"),MapId,Deaths,int32(WasArena),*Feet().ToCompactString());
        }
        if (Life<=0 || bCheckpoint!=WasArena || (WasArena && Integrity()!=Prev))
        { UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT invalid retry map=%d"),MapId); }
        else if (!WalkRoute) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT recovered map=%d count=%d boss=%.2f"),MapId,Deaths,Prev); }
        return;
    }
#endif
    if (Life <= 0 || bCleared)
    {
        if (bCleared) OutcomeAge+=Seconds;
        else WorldFx.Fall(*this,Seconds);
        int32 W=0,H=0;
        PC->GetViewportSize(W,H);
        const float Scale=FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f));
        auto OnResult=[&](float X,float Y)
        {
            return FMath::Abs(X-W*.5f)<=250*Scale && FMath::Abs(Y-H*.5f-FrontierRewards::Center(bCleared)*Scale)<=28*Scale;
        };
        bool Submit=PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Enter);
        float X=0,Y=0;
        bool Down=false;
        if (PC->WasInputKeyJustPressed(EKeys::TouchKeys[0]))
        {
            PC->GetInputTouchState(ETouchIndex::Touch1,X,Y,Down);
            Submit|=Down && OnResult(X,Y);
        }
        if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC->GetMousePosition(X,Y))
            Submit|=OnResult(X,Y);
        if (Submit)
        {
            if (bCleared && FrontierRewards::Skip(bChest,OutcomeAge))
            {
                OutcomeAge=FrontierRewards::RevealTime;
                return;
            }
            if (bCleared) UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/RedArsenal"),true,FString::Printf(TEXT("Pilot=%d"),RoleIndex));
            else { Deck.bSuppressFire=true; Retry(); }
        }
        return;
    }
    // A held key can be reported as a new press when travel replaces the controller.
    if (bWaitForMapRelease)
    {
        if (GetWorld()->GetTimeSeconds()>.25f && !PC->IsInputKeyDown(EKeys::M))
            bWaitForMapRelease = false;
    }
    else if (!CoopSize() && (bShip || MapId==FrontierMissions::Last || bCheckRun) && PC->WasInputKeyJustPressed(EKeys::M))
    {
        const FName NextMap = bShip ? TEXT("/Game/Maps/RedArsenal") : TEXT("/Game/Maps/MapOne");
        UGameplayStatics::OpenLevel(this,NextMap,true,FString::Printf(TEXT("Pilot=%d?Mission=%d?WaitForRelease?Launch"),
            RoleIndex,bShip ? FrontierMissions::Last : 1));
        return;
    }
    Debrief.ActiveSeconds+=Seconds;
    const FKey Keys[] = { EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six };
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
    if (!CoopSize() && !bShip && !bCheckpoint && PC->WasInputKeyJustPressed(EKeys::B))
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
        FrontierTouch::FLayout Layout(Width,Height,Preferences);
        Layout.WeaponKey=SecondaryIndex!=INDEX_NONE;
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
        Pads.Read(Layout,Sample,bSwap,Controls,bFire,bPower,bSwapPressed,bMenuPressed,bCameraPressed,bSettingsPressed,false);
        if (bMenuPressed || bSettingsPressed)
        {
            OpenPause(bSettingsPressed);
            return;
        }
    }
    else Pads.Clear();
#if WITH_DEV_AUTOMATION_TESTS
    if (WalkRoute) DriveRoute(Controls,bFire,bPower);
    else if (TestArena)
    {
        // Use the ordinary character motor, weapon, armour, magazine and incoming attacks.
        // Steering and aim are assisted. Checks never write to career slots.
        const bool Evac=bShip?Patrol.Mission.Cleared(4):Duel.HP<=0;
        const FVector Goal=Evac?(bShip?FVector(FrontierShip::EvacNorth,FrontierShip::EvacEast,0):Campaign.Exit):
                                (bShip?Patrol.Guards.Last().Location:BossPosition());
        const auto Delta=Goal-Feet();
        const auto Aim=Delta.GetSafeNormal2D();
        const auto Distance=Delta.Size2D();
        SetActorRotation(FRotator(0.,Aim.Rotation().Yaw,0.));
        Controls.FacingX=Aim.X;
        Controls.FacingY=Aim.Y;
        const bool Strafe=!Evac && Distance<1660.;
        Controls.Forward=Evac?(Distance>80.?1.f:0.f):Distance>1280.?1.f:Distance<590.?-.6f:0.f;
        Controls.Right=Strafe?((FrameIndex/84)%2?.68f:-.68f):0.f;
        bFire=!Evac;
        bPower=!Evac && RoleIndex!=4 && PowerCooldown<=0 && PowerLeft<=0;
    }
#endif
    if (bCameraPressed) CycleCamera();
    if (bSwapPressed)
    {
        Pads.Clear();
        bSwap=!bSwap;
        SaveChoices();
        Controls.bMoveHeld=Controls.bLookHeld=false;
        bFire=PC->IsInputKeyDown(EKeys::SpaceBar);
    }
    if (Deck.bSuppressFire) bFire=false;
    AidFeedback=FMath::Max(0.f,AidFeedback-Seconds);
    if(!Deck.bSuppressFire)
    {
        int32 Pocket=Width>0 && Height>0?Pads.AidPressed:INDEX_NONE;
        const FKey QuickKeys[]={EKeys::Seven,EKeys::Eight,EKeys::Nine};
        for(int32 I=0;I<3 && Pocket==INDEX_NONE;++I)
            if(PC->WasInputKeyJustPressed(QuickKeys[I])) Pocket=I;
        if(Pocket!=INDEX_NONE) UseFirstAid(Pocket);
    }
#if WITH_DEV_AUTOMATION_TESTS
    // Optional real trigger / ability test. The normal camera probe stays
    // neutral. Run each family once, preserving the actual cooldown and ammo.
    if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierVisual")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierFXProbe")) && FrameIndex<61)
    {
        bFire=FrameIndex==19 || FrameIndex==39 || FrameIndex==55;
        bPower=FrameIndex==12;
    }
#endif
    if (!Controls.bDodge && !bPower && (Pads.WeaponPressed || PC->WasInputKeyJustPressed(EKeys::X))) SwitchWeapon();
    if (PC->WasInputKeyJustPressed(EKeys::R) && Reload<=0 && Ammo<Campaign.Classes[RoleIndex].Capacity)
        Reload=FMath::Max(.01f,Campaign.Classes[RoleIndex].Reload);
    Flash -= Seconds;
    Hurt -= Seconds;
    CueDelay -= Seconds;
    if (IsRushing()) Controls.bJump=Controls.bDodge=false;
    const auto Frame = PilotMotion.Step(Seconds,Controls);
    if (Frame.TurnDegrees != 0)
        AddActorWorldRotation(FRotator(0,Frame.TurnDegrees,0));
    const FVector Direction(Frame.X,Frame.Y,0);
    UpdateRadio(Seconds);
    WorldFx.Tick(*this,Seconds);
    if (Life<=0) return;
    LogTimer+=Seconds;
    if (LogTimer>=12.f)
    {
        if (CanRecordCareer()) bCareerWriteError|=!Career->FlushLog();
        LogTimer=0;
    }
    UpdatePower(Seconds,bPower,Direction,Controls.bGrounded && !Frame.bJumpStep && !Frame.bRollStep);
    const bool bRushStep=IsRushing();
    if (bRushStep)
    {
        StopJumping();
        AdvanceRush(Seconds);
    }
    else if (Frame.bRollStep)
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
    // Stick ownership swaps with the horizontal look axis. Top-down always stays horizontal.
    const float Vertical=Controls.bLookHeld ? -Pads.LookY : 0.f;
    float KeyPitch=float(PC->IsInputKeyDown(EKeys::Up))-float(PC->IsInputKeyDown(EKeys::Down));
    if (Preferences->ViewMode!=0 && PC->IsInputKeyDown(EKeys::RightMouseButton))
    {
        float MouseX=0,MouseY=0;
        PC->GetInputMouseDelta(MouseX,MouseY);
        if (!PilotMotion.Dodging())
        {
            AddActorWorldRotation(FRotator(0,.19f*MouseX,0));
            AimPitch+=MouseY*.16f;
        }
    }
    AimPitch=FrontierFlight::Pitch(AimPitch,Vertical,KeyPitch,PC->WasInputKeyJustPressed(EKeys::Home),
                                   Preferences->ViewMode!=0,Seconds);
    // Holding FIRE temporarily takes the ray back from the magnet, even
    // when an enemy is close to the crate being aimed at.
    const bool bAutomatic = !bFire && !bRushStep && !Frame.bRollStep && !Deck.bSuppressFire &&
        AutoAim(Seconds,Controls.bLookHeld || Controls.Turn!=0 || KeyPitch!=0 ||
            (Preferences->ViewMode!=0 && PC->IsInputKeyDown(EKeys::RightMouseButton)));
    if (!bAutomatic) AutoTarget=INDEX_NONE; // Rush, roll and UI can bypass acquisition.
    FollowFloor(Seconds,Width,Height);
    if (!bShip) Advance(bRushStep?0.f:Seconds);
    Shoot(Seconds,(bFire || bAutomatic) && !bRushStep,bAutomatic && !bFire);
    if (!bShip)
    {
        Field.Tick(*this,Seconds);
        if (Life>0) UpdateDuel(Seconds);
    }
    else Patrol.Tick(*this,Seconds);
    if (!Shuttle)
    {
        UpdatePose(Seconds,Frame);
        if (RoleIndex==4) RushEffects(Seconds);
    }
    WorldFx.Present(*this);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) InspectFrame();
#endif
}

void AFrontierPilot::CycleCamera()
{
    Preferences->ViewMode=(Preferences->ViewMode+1)%3;
    if (!Preferences->ViewMode) AimPitch=0;
    SaveChoices();
}

void AFrontierPilot::FollowFloor(float Seconds, int32 Width, int32 Height)
{
    const bool Grounded=GetCharacterMovement()->IsMovingOnGround();
    const float Z=PilotMotion.CameraZ(Feet().Z,Grounded,Seconds);
    const float Aspect=Width>0 && Height>0 ? float(Width)/Height : 16.f/9.f;
    const int32 Mode=Preferences->ViewMode;
    UpdateCeiling(Mode!=0 && Campaign.Maps[MapId-1].bIndoor);
    if (MapId>=2 && MapId<=15) FFrontierColony::Cutaway(*GetWorld(),Feet(),Mode==0);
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
        const FRotator Elevation(AimPitch,0,0);
        const FVector Offset=Elevation.RotateVector(FVector(-305,88,53));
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
        const FRotator Look=(FVector(0,0,25)+Elevation.Vector()*1300.-Local).Rotation();
        View->SetRelativeLocationAndRotation(Local,Look);
        const float HalfAngle=FMath::DegreesToRadians(Eyes?33.f:30.f);
        View->SetFieldOfView(2.f*FMath::RadiansToDegrees(FMath::Atan(Aspect*FMath::Tan(HalfAngle))));
        AimEnd=TraceAim();
    }
    bEyes=Mode==2 || (Mode==1 && bCloseCamera);
    // Keep cloak visibility independent. A freshly spawned class can change the set of parts.
    SuitRig.SetView(*this);
}

FVector AFrontierPilot::MuzzleLocation() const
{
    const FVector Pivot(0,0,123);
    const FVector Local=Pivot+FRotator(AimPitch,0,0).RotateVector(Campaign.Classes[RoleIndex].Muzzle-Pivot);
    return GetActorTransform().TransformPosition(Local-FVector(0,0,98));
}
