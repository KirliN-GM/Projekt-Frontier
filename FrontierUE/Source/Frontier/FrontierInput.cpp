#include "FrontierGame.h"
#include "FrontierMissions.h"
#include "FrontierPlayerController.h"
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

bool AFrontierPilot::PrepareLocalFrame(float Seconds)
{
#if WITH_DEV_AUTOMATION_TESTS
    VerifyCrew();
    if (bMenuProbe)
    {
        static const bool Audit=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchAudit"));
        if (Audit)
        {
            if (!AuditTouch()) return false;
        }
        else InspectDeck();
    }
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
        return false;
    }
#endif
    MixMusic();
    TickVoice();
    if (FrontierMobile::Enabled() && Preferences->bAdaptiveResolution && !GIsEditor &&
        !FApp::IsBenchmarking() && !bCheckRun && FApp::CanEverRender())
    {
        if(Deck.bOpen || Shared->Shuttle || Shared->bCleared || PilotGear->Life<=0 || Shared->Patrol.Panel!=INDEX_NONE || Range.Active())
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
    return true;
}

int32 AFrontierPilot::NextDestination() const
{
    if(!Shared->bFinal || !FrontierMissions::Playable(Shared->MapId) || bPractice || bCheckRun ||
       !IsMissionRoleValid() || (!Shared->Crew.Lost && (!bChest || OutcomeFirst<0 ||
       Shared->Debrief.Claim!=FrontierPersonalLoot::EClaim::Granted))) return 0;
    const int32 Current=Shared->MapId;
    const int32 Next=FrontierMissions::Next(Current);
    if(CoopSize())
    {
        // The next instance has already claimed the lobby when OpenLevel
        // is queued. Keep this final frame's actions stable until travel.
        if(Deck.bTravel) return Shared->Crew.Lost?Current:Next;
        const auto& Rules=NetworkDesk->Directory;
        const auto Room=Rules.Room(Shared->Crew.Room);
        if(Room.Host!=1 || !Room.bFinished || Room.Id!=NetworkDesk->LaunchRoom || Rules.Ban(1)) return 0;
        for(const auto& M:Room.Members)
            if(M.bIdle && Rules.RoomOf(M.Id)==Room.Id) return 0;
        return Shared->Crew.Lost?Current:Next;
    }
    if(!Career->SoloStats(Current)) return 0;
    const int32 Destination=FrontierRewards::CampaignAfter(Current);
    return Career->SoloUnlocked(Destination)?Destination:0;
}

void AFrontierPilot::ResultTap(float X,float Y,bool Back)
{
    if(Deck.bTravel || (!Shared->bCleared && !Shared->Crew.Lost)) return;
    if(Shared->bCleared && FrontierRewards::Skip(bChest && OutcomeFirst>=0,OutcomeAge))
    {
        if(Back || FrontierRewards::FButton{0,0,FrontierRewards::Center(true),500,56}.Hit(X,Y))
            OutcomeAge=FrontierRewards::RevealTime;
        return;
    }
    if(!Back && !bShowCrewMaps && Shared->bCleared && !Shared->Crew.Lost && bChest &&
        OutcomeFirst>=0 && !bPractice && !bCheckRun && IsMissionRoleValid())
    {
        auto& Result=Shared->Debrief;
        const int32 Row=FrontierRewards::EquipAt(FrontierRewards::ELayout::Mission,Result.Gear.Num(),X,Y);
        if(Row!=INDEX_NONE)
        {
            if(Result.Equip(*Career,RoleIndex,Row)) PlayCue(TEXT("Uplink"));
            return;
        }
    }
    const int32 Destination=NextDestination();
    const int32 Action=Back?(bShowCrewMaps?FrontierRewards::Close:FrontierRewards::Menu):
        FrontierRewards::Choice(CoopSize()>0,Shared->Crew.Lost,Destination>0,bShowCrewMaps,X,Y);
    if(Action==FrontierRewards::None) return;
    if(Action==FrontierRewards::Change || Action==FrontierRewards::Close)
    {
        bShowCrewMaps=Action==FrontierRewards::Change;
        return;
    }
    if(CoopSize())
    {
        if(Action==FrontierRewards::Menu) CrewExit(false);
        else if(Destination) StartCrewMap(Action>0?Action:Action==FrontierRewards::Again?Shared->MapId:Destination,true);
        return;
    }
    // Both routes remember the next unlocked mission. The final mission
    // stays selected for replay, without wrapping campaign progress to 01.
    if(Destination && Preferences && Preferences->Map!=Destination)
    {
        const int32 Previous=Preferences->Map;
        Preferences->Map=Destination;
        if (!Preferences->Write()) Preferences->Map=Previous;
    }
    Deck.bTravel=true;
    if(Action==FrontierRewards::Proceed && Destination)
        UGameplayStatics::OpenLevel(this,Destination==1?FName(TEXT("/Game/Maps/MapOne")):FName(TEXT("/Game/Maps/RedArsenal")),
            true,FString::Printf(TEXT("Pilot=%d?Mission=%d?Launch"),RoleIndex,Destination));
    else UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true,FString::Printf(TEXT("Pilot=%d"),RoleIndex));
}

void AFrontierPilot::ReadResult(APlayerController* PC,float Seconds)
{
    if(Deck.bTravel) return;
    if (Shared->bCleared) OutcomeAge+=Seconds;
    else if (PC && !Shared->Crew.Lost) Shared->WorldFx.Fall(*this,Seconds);
    if (!PC) return;
    int32 W=0,H=0;
    const FFrontierSurface InputSurface(*PC,W,H);
    const float Scale=FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f));
    if (Shared->Survival.Active)
    {
        float TouchX=0,TouchY=0;
        const bool Back=PC->WasInputKeyJustPressed(EKeys::Android_Back) || PC->WasInputKeyJustPressed(EKeys::Escape);
        if (!Back && !InputSurface.Tap(TouchX,TouchY)) return;
        const float DX=(TouchX-W*.5f)/Scale,DY=(TouchY-H*.5f)/Scale;
        auto& Result=Shared->Debrief;
        if (!Back && !Result.Gear.IsEmpty() && PilotGear->Life<=0 && !bCheckRun && IsMissionRoleValid())
        {
            using namespace FrontierRewards;
            const int32 First=Result.Page*CardsPerPage;
            const int32 Row=EquipAt(ELayout::Survival,Result.Gear.Num()-First,DX,DY);
            if(Row!=INDEX_NONE)
            {
                if(Result.Equip(*Career,RoleIndex,First+Row)) PlayCue(TEXT("Uplink"));
                return;
            }
            if (Turn(-1).Hit(DX,DY) && Result.Page>0) { --Result.Page; return; }
            if (Turn(1).Hit(DX,DY) && First+CardsPerPage<Result.Gear.Num()) { ++Result.Page; return; }
        }
        const int32 Choice=Back?1:FFrontierSurvival::ResultChoice(DX,DY);
        if (!Choice) return;
        Deck.bTravel=true;
        const FString Args=FString::Printf(TEXT("Pilot=%d"),RoleIndex);
        UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true,
            Choice==2?Args+TEXT("?Mission=19?Launch?Survival=1"):Args);
        return;
    }
    const bool Submit=PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Enter);
    float X=0,Y=0;
    const bool Tap=InputSurface.Tap(X,Y);
    X=(X-W*.5f)/Scale;
    Y=(Y-H*.5f)/Scale;
    if(Shared->bCleared || Shared->Crew.Lost)
    {
        const bool Back=Submit || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Android_Back);
        if(Tap || Back) ResultTap(X,Y,Back);
        return;
    }
    if (Submit || (Tap && FrontierRewards::FButton{0,0,FrontierRewards::Center(false),500,56}.Hit(X,Y)))
        { Deck.bSuppressFire=true; SubmitRetry(); }
}

// Only this adapter samples hardware, bindings and the local display.
bool AFrontierPilot::ReadLocalInput(APlayerController* PC,FFrontierIntent& Input)
{
    // A held key can be reported as a new press when travel replaces the controller.
    if (bWaitForMapRelease)
    {
        if (GetWorld()->GetTimeSeconds()>.25f && !PC->IsInputKeyDown(EKeys::M))
            bWaitForMapRelease = false;
    }
    else if (!Shared->Survival.Active && !CoopSize() && PC->WasInputKeyJustPressed(EKeys::M) &&
        (bCheckRun || Shared->MapId==FrontierMissions::Last ||
            (Shared->bShip && Career && Career->SoloUnlocked(FrontierMissions::Last))))
    {
        const FName NextMap = Shared->bShip ? TEXT("/Game/Maps/RedArsenal") : TEXT("/Game/Maps/MapOne");
        UGameplayStatics::OpenLevel(this,NextMap,true,FString::Printf(TEXT("Pilot=%d?Mission=%d?WaitForRelease?Launch"),
            RoleIndex,Shared->bShip ? FrontierMissions::Last : 1));
        return false;
    }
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
    if (!bReady) return false;
    bool bCameraPressed=PC->WasInputKeyJustPressed(EKeys::V);
#if !UE_BUILD_SHIPPING
    // QA shortcut to the arena without simulating a completed map or granting rewards.
    if (!Shared->Survival.Active && !CoopSize() && !Shared->bShip && !Shared->bCheckpoint && PC->WasInputKeyJustPressed(EKeys::B))
    {
        bPractice = true;
        Shared->JobIndex = Campaign.Jobs.Num();
        Shared->bCheckpoint = true;
        Objective->SetVisibility(false);
        Retry();
    }
#endif
    FFrontierMotion::FInput Controls;
    Controls.Forward = float(PC->IsInputKeyDown(EKeys::W)) - float(PC->IsInputKeyDown(EKeys::S));
    Controls.Right = float(PC->IsInputKeyDown(EKeys::D)) - float(PC->IsInputKeyDown(EKeys::A));
    Controls.Turn = float(PC->IsInputKeyDown(EKeys::E)) - float(PC->IsInputKeyDown(EKeys::Q));
    bool bFire = PC->IsInputKeyDown(EKeys::SpaceBar);
    bool bPower = PC->WasInputKeyJustPressed(EKeys::C);
    Controls.bJump = PC->WasInputKeyJustPressed(EKeys::F);
    Controls.bDodge = PC->WasInputKeyJustPressed(EKeys::LeftShift);
    int32 Width = 0, Height = 0;
    const FFrontierSurface InputSurface(*PC,Width,Height);
    if (Width>0 && Height>0)
    {
        FrontierTouch::FLayout Layout(Width,Height,Preferences);
        Layout.WeaponKey=PilotGear->SecondaryIndex!=INDEX_NONE;
        FrontierTouch::FSample Sample;
        bool bTouchDown=false;
        for (int32 Finger=0;Finger<FrontierTouch::FSample::Fingers;++Finger)
        {
            auto& T=Sample.Contacts[Finger];
            float X=0,Y=0;
            T.New=InputSurface.Contact(Finger,X,Y,T.Down);
            T.Point={X,Y};
            bTouchDown |= T.Down || T.New;
        }
        // Some touch screens also submit a synthetic mouse press.
        float MX=0,MY=0;
        if (!bTouchDown && InputSurface.Pointer(MX,MY))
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
        Pads.Read(Layout,Sample,bSwap,Controls,bFire,bPower,bMenuPressed,bCameraPressed,bSettingsPressed,false);
#if WITH_DEV_AUTOMATION_TESTS
        if (TouchAudit) AuditTouchControl();
#endif
        if (bMenuPressed || bSettingsPressed)
        {
            OpenPause(bSettingsPressed);
            return false;
        }
    }
    else Pads.Clear();
    if (bCameraPressed) CycleCamera();
    if (Deck.bSuppressFire) bFire=false;
    if(!Deck.bSuppressFire)
    {
        int32 Pocket=Width>0 && Height>0?Pads.AidPressed:INDEX_NONE;
        const FKey QuickKeys[]={EKeys::Seven,EKeys::Eight,EKeys::Nine};
        for(int32 I=0;I<3 && Pocket==INDEX_NONE;++I)
            if(PC->WasInputKeyJustPressed(QuickKeys[I])) Pocket=I;
        Input.Slot=Pocket;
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
    Input.ReadAxes(Controls);
    Input.Fire=bFire;
    Input.Power=bPower;
    Input.Switch=Pads.WeaponPressed || PC->WasInputKeyJustPressed(EKeys::X);
    Input.Reload=!Deck.bSuppressFire && (Pads.ReloadPressed || PC->WasInputKeyJustPressed(EKeys::R));
    Input.StickPitch=Controls.bLookHeld ? -Pads.LookY : 0.f;
    Input.PitchKey=float(PC->IsInputKeyDown(EKeys::Up))-float(PC->IsInputKeyDown(EKeys::Down));
    Input.ResetPitch=PC->WasInputKeyJustPressed(EKeys::Home);
    Input.AllowPitch=Preferences->ViewMode!=0;
    Input.Assist=Preferences->bAutoAim && !Deck.bSuppressFire && !bCheckRun;
    Input.Priority=Preferences->AimPriority;
#if WITH_DEV_AUTOMATION_TESTS
    if (bStickProbe || (bMenuProbe && !FParse::Param(FCommandLine::Get(),TEXT("FrontierShowLock"))))
        Input.Assist=false;
#endif
    Input.MouseLook=Input.AllowPitch && PC->IsInputKeyDown(EKeys::RightMouseButton);
    if (Input.MouseLook)
    {
        float X=0,Y=0;
        PC->GetInputMouseDelta(X,Y);
        Input.YawDelta=FMath::Clamp(.19f*X,-180.f,180.f);
        Input.PitchDelta=FMath::Clamp(.09f*Y,-24.f,24.f);
    }
    return true;
}

void AFrontierPilot::PresentMission(APlayerController& PC,float Seconds,const FFrontierMotion::FStep& Step)
{
    int32 Width=0,Height=0;
    PC.GetViewportSize(Width,Height);
    if (!Shared->Shuttle) FollowFloor(Seconds,Width,Height);
    if (Shared->bShip) Shared->Patrol.Present(*this,Seconds);
    else Shared->Field.Present(*this);
    if (!Shared->Shuttle)
    {
        UpdatePose(Seconds,Step);
        if (RoleIndex==4) RushEffects(Seconds);
    }
    Shared->WorldFx.Present(*this);
}

void AFrontierPilot::CycleCamera()
{
    Preferences->ViewMode=(Preferences->ViewMode+1)%3;
    if (!Preferences->ViewMode) AimPitch=0;
    SaveChoices();
}

void AFrontierPilot::ObserverView(float Seconds)
{
    // Keep the original pawn, controller and view target. Only its camera
    // moves. Use the same roof and FOV rules as the tactical camera.
    auto* PC=Cast<APlayerController>(GetController());
    if (!PC || !View || !Shared->Crew.Spectating) return;
    int32 Width=0,Height=0;
    PC->GetViewportSize(Width,Height);
    // A disconnected pilot can still be hit, but is never a camera target.
    const int32 Watched=Shared->Crew.Watching;
    const bool Available=Watched>0 && Watched<Shared->Crew.Count && NetworkDesk && CoopAllyAlive(Watched) &&
        NetworkDesk->Directory.CanAct(Shared->Crew.Seat[Watched].Id);
    const FVector Focus=Available ? CoopAllyFeet(Watched) : Feet();
    const float HeightCm=Preferences->TopCameraCm;
    const FVector Desired=Focus+FVector(-FFrontierMotion::TacticalBack(HeightCm),0,HeightCm);
    const FVector Current=View->GetComponentLocation();
    const FVector Eye=(Current.Z<Focus.Z+600. || FVector::DistSquared(Current,Desired)>FMath::Square(2000.))?
        Desired:FMath::VInterpTo(Current,Desired,Seconds,10.f);
    UpdateCeiling(false);
    if (Shared->MapId>=2 && FrontierMissions::Playable(Shared->MapId)) FFrontierColony::Cutaway(*GetWorld(),Focus,true);
    View->SetWorldLocationAndRotation(Eye,(Focus+FVector(0,0,85)-Eye).Rotation());
    View->SetFieldOfView(FFrontierMotion::HorizontalFov(Width>0 && Height>0?float(Width)/Height:16.f/9.f));
    bEyes=bCloseCamera=false;
}

void AFrontierPilot::FollowFloor(float Seconds, int32 Width, int32 Height)
{
    const bool Grounded=GetCharacterMovement()->IsMovingOnGround();
    const float Z=PilotGear->PilotMotion.CameraZ(Feet().Z,Grounded,Seconds);
    const float Aspect=Width>0 && Height>0 ? float(Width)/Height : 16.f/9.f;
    const int32 Mode=Preferences->ViewMode;
    if (Shared->MapId>=2 && FrontierMissions::Playable(Shared->MapId)) FFrontierColony::Cutaway(*GetWorld(),Feet(),Mode==0);
    if (Mode==0)
    {
        const float HeightCm=Preferences->TopCameraCm;
        const double Ground=Z-FFrontierMotion::CameraHeightCm;
        View->SetRelativeLocationAndRotation(FVector(-FFrontierMotion::TacticalBack(HeightCm),0,Ground+HeightCm-GetActorLocation().Z),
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
    }
    // All three cameras project the same hit, including a manual shot in AUTO.
    RefreshAim();
    UpdateCeiling(Mode!=0);
    bEyes=Mode==2 || (Mode==1 && bCloseCamera);
    // Keep cloak visibility independent. A freshly spawned class can change the set of parts.
    SuitRig.SetView(*this);
}
