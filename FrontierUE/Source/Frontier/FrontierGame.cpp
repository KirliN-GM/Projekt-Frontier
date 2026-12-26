#include "FrontierGame.h"
#include "FrontierScatter.h"
#include "FrontierGate.h"
#include "FrontierAim.h"
#include "FrontierReticle.h"
#include "FrontierBalance.h"
#include "FrontierCoopStages.h"
#include "FrontierFlight.h"
#include "FrontierColony.h"
#include "FrontierMenuSave.h"
#include "FrontierCareer.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/ChildActorComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float HalfHeight = 98.f;
    constexpr float FrontierInteractionRange = 250.f;


}

AFrontierMode::AFrontierMode()
{
    DefaultPawnClass = AFrontierPilot::StaticClass();
    HUDClass = AFrontierHUD::StaticClass();
    GameStateClass = AFrontierMissionState::StaticClass();
    PlayerStateClass = AFrontierMemberState::StaticClass();
}

AFrontierPilot::AFrontierPilot()
{
    PrimaryActorTick.bCanEverTick = true;
    PilotGear = CreateDefaultSubobject<UFrontierPilotKit>(TEXT("PilotKit"));
    GetCapsuleComponent()->InitCapsuleSize(48.f, HalfHeight);
    bUseControllerRotationYaw = false;
    auto* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = false;
    Move->MaxStepHeight = 42.f;
    Move->SetWalkableFloorAngle(46.f);
    Move->GravityScale = FFrontierMotion::GravityScale;
    Move->JumpZVelocity = FFrontierMotion::JumpSpeedCm; // 3 m in a 0.7 s flight.
    Move->AirControl = .8f;
    Move->MaxAcceleration = 7200.f;
    Move->BrakingDecelerationWalking = 7800.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = Box.Object;
    Surface = Material.Object;

    Suit = CreateDefaultSubobject<UChildActorComponent>(TEXT("PilotArmor"));
    Suit->SetupAttachment(GetRootComponent());
    Suit->SetRelativeLocation(FVector(0,0,-HalfHeight));
    View = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDown"));
    View->SetupAttachment(GetRootComponent());
    View->SetRelativeLocation(FVector(-FFrontierMotion::CameraBackCm,0,FFrontierMotion::CameraHeightCm-HalfHeight));
    View->SetRelativeRotation(FRotator(FFrontierMotion::CameraPitch,0,0));
    View->FieldOfView = FFrontierMotion::HorizontalFov(16.f/9.f);
}

void AFrontierPilot::Tint(UStaticMeshComponent* Part, FColor Color)
{
    auto* Mat = UMaterialInstanceDynamic::Create(Surface, Part);
    Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Color));
    Part->SetMaterial(0, Mat);
}

UStaticMeshComponent* AFrontierPilot::Marker(FName Label, FColor Color, FVector Size)
{
    // Free-standing meshes have no parent transform. The pawn owns their lifetime.
    auto* Part = NewObject<UStaticMeshComponent>(this, Label);
    Part->SetStaticMesh(Cube);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetWorldScale3D(Size);
    Part->SetCastShadow(false);
    Tint(Part,Color);
    Part->RegisterComponent();
    return Part;
}

void AFrontierPilot::BeginPlay()
{
    Super::BeginPlay();
    if (!JoinWorld()) return;
    PilotGear->Commands.Begin();
    bMissionView=GetNetMode()!=NM_DedicatedServer && FApp::CanEverRender();
#if WITH_DEV_AUTOMATION_TESTS
    bNoLocalPlayer=FParse::Param(FCommandLine::Get(),TEXT("FrontierVerify")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierHeadless"));
    bReplayCommands=bNoLocalPlayer && FParse::Param(FCommandLine::Get(),TEXT("FrontierReplayCommands"));
    if (bNoLocalPlayer) bMissionView=false;
#endif
    GetCharacterMovement()->bRunPhysicsWithNoController=true;
    if (!HasMissionView()) View->Deactivate();
    if (!Cube || (HasMissionView() && !Surface) || !Campaign.Load(LoadError))
    {
        if (LoadError.IsEmpty()) LoadError = TEXT("Brak siatki lub materiału podstawowego");
        UE_LOG(LogTemp, Error, TEXT("Frontier: %s"), *LoadError);
        return;
    }
    // RedArsenal.umap hosts the runtime colonies. Its baked layout is only
    // available to an explicit verification run with ?Mission=16.
    Campaign.Boxes.Empty();
    Shared->bShip = UGameplayStatics::GetCurrentLevelName(this,true) == TEXT("MapOne");
    const FString RequestedMap=GetWorld()->URL.GetOption(TEXT("Mission="),TEXT(""));
#if WITH_DEV_AUTOMATION_TESTS
    bCheckRun = FParse::Param(FCommandLine::Get(),TEXT("FrontierVerify"));
#endif
    Shared->MapId=FrontierMissions::Resolve(Shared->bShip,FCString::Atoi(*RequestedMap),bCheckRun);
    bool FreshSettings = bCheckRun || !HasMissionView();
#if WITH_DEV_AUTOMATION_TESTS
    bMenuProbe = !bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierMenuTest"))
        && FParse::Param(FCommandLine::Get(),TEXT("DeckFlow"));
    bStickProbe = FParse::Param(FCommandLine::Get(),TEXT("FrontierStickTest"));
    FreshSettings |= bMenuProbe || bStickProbe || FParse::Param(FCommandLine::Get(),TEXT("FrontierLobbyTest"));
#endif
    Preferences = FreshSettings ? NewObject<UFrontierMenuSave>() : UFrontierMenuSave::Read();
    if (Shared->MapId>1 && Shared->MapId<=FrontierMissions::Last && !FFrontierColony::Build(*GetWorld(),Shared->MapId,Campaign,LoadError,Preferences->bEnglish,HasMissionView()))
    {
        if (LoadError.IsEmpty()) LoadError=TEXT("Nie udało się odtworzyć sektora");
        UE_LOG(LogTemp,Error,TEXT("Frontier: %s"),*LoadError);
        return;
    }
    Career = HasMissionView() ? UFrontierCareer::Read() : UFrontierCareer::NewSimulatedProfile();
    BaseClasses = Campaign.Classes;
    RefreshLoadouts();
    RoleIndex = Preferences->Role;
    bSwap = Preferences->bSwap;
    bWaitForMapRelease = GetWorld()->URL.HasOption(TEXT("WaitForRelease"));
    const FString Requested = FString(GetWorld()->URL.GetOption(TEXT("Pilot="),TEXT("")));
    if (!Requested.IsEmpty() && Requested.IsNumeric()) RoleIndex = FMath::Clamp(FCString::Atoi(*Requested),0,Campaign.Classes.Num()-1);
    SetupCoop();
    if (!RegisterTeam()) { LoadError=TEXT("Cannot bind squad to mission"); return; }
    if (HasMissionView()) for (const TCHAR* Name : {TEXT("Arrival"), TEXT("Liftoff"), TEXT("Metal0"), TEXT("Metal1"), TEXT("Gate"), TEXT("Pulse"), TEXT("Hurt"),
                              TEXT("Roll"), TEXT("OrbCast"), TEXT("SpinUp"), TEXT("Hit"), TEXT("Uplink"), TEXT("Cleared"), TEXT("open_box"),
                              TEXT("Warning"), TEXT("Wave"), TEXT("OrbBurst"), TEXT("Medic"), TEXT("Surge"), TEXT("Vent")})
    {
        FString Path = FString::Printf(TEXT("/Game/Frontier/Audio/%s.%s"),Name,Name);
        if (auto* Wave = LoadObject<USoundBase>(nullptr,*Path)) Audio.Add(FName(Name),Wave);
    }
    if (Shared->bShip)
    {
        FFrontierColony::ProtectShip(*GetWorld());
        Campaign.Spawn = Feet();
        Campaign.Jobs.Empty();
        bReady = true;
        Choose(RoleIndex);
        Shared->Patrol.Start(*this);
#if WITH_DEV_AUTOMATION_TESTS
        if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierIdentityTest"))) VerifyObjectState();
        if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierAutoAimTest")))
        {
            // The ship has a separate sector gate, hit volume and damage path.
            // Only the probe guard is targetable. Restore the patrol before play.
            auto Watch=MoveTemp(Shared->Patrol.Guards);
            auto& Dummy=Shared->Patrol.Guards.AddDefaulted_GetRef();
            Dummy.Post=FrontierRangeRules::Posts[0];
            Dummy.Post.Sector=SectorIndex();
            Dummy.HP={100000.f,0.f};
            const FRotator Original=GetActorRotation();
            TGuardValue<bool> Verification(bCheckRun,false);
            TGuardValue<bool> Enabled(Preferences->bAutoAim,true);
            TGuardValue<int32> Rounds(PilotGear->Ammo,3);
            TGuardValue<float> Delay(PilotGear->GunDelay,0.f);
            TGuardValue<float> Pitch(AimPitch,0.f);
            TGuardValue<int32> Camera(Preferences->ViewMode,0);
            bool Found=false;
            for (int32 I=0;I<16 && !Found;++I)
            {
                Dummy.Location=Feet()+FRotator(0.,22.5*I,0.).Vector()*380.;
                SetActorRotation(FRotator(0.,22.5*I-4.,0.));
                AutoAim(.016f,false);
                Found=AutoTarget==0;
            }
            bool OK=Found;
            const FRotator Facing=GetActorRotation();
            SetActorRotation(Facing+FRotator(0.,180.,0.));
            OK &= !AutoAim(.016f,false) && AutoTarget==INDEX_NONE;
            SetActorRotation(Facing);
            for (int32 Mode=0;Mode<3 && OK;++Mode)
            {
                Preferences->ViewMode=Mode;
                const bool Aligned=AutoAim(1.f/60.f,false);
                OK &= GetActorRotation().Equals(Facing) && AimPitch==0.f;
                const float Before=Dummy.HP.Life;
                PilotGear->Ammo=3;
                PilotGear->GunDelay=0;
                Shoot(1.f/60.f,Aligned,true);
                OK &= Aligned && PilotGear->Ammo==2 && Dummy.HP.Life<Before;
                ++Dummy.Post.Sector;
                OK &= !AutoShotClear() && !AutoAim(.016f,false);
                --Dummy.Post.Sector;
            }
            Shared->Patrol.Guards=MoveTemp(Watch);
            AutoTarget=INDEX_NONE;
            SetActorRotation(Original);
            if (OK) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_AUTO_AIM PASS map=1 role=%d"),RoleIndex); }
            else { UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUTO_AIM FAIL map=1 role=%d visible=%d"),RoleIndex,int32(Found)); }
        }
#endif
        if (HasMissionView()) SetupDeck();
#if WITH_DEV_AUTOMATION_TESTS
        if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRescueTest"))) Shared->WorldFx.VerifyRescue(*this);
#endif
        if (bCheckRun || !HasMissionView()) BeginFlight(false);
        return;
    }
    // Character movement ignores components owned by its own pawn.
    auto* Door = GetWorld()->SpawnActor<AStaticMeshActor>(
        Campaign.Gate + FVector(0,0,250), FRotator::ZeroRotator);
    if (!Door) { LoadError = TEXT("Nie udało się utworzyć bramy"); return; }
    Shared->Gate = Door->GetStaticMeshComponent();
    Shared->Gate->SetMobility(EComponentMobility::Movable);
    Shared->Gate->SetStaticMesh(Cube);
    Shared->Gate->SetWorldScale3D(FVector(.48,48,5));
    if (HasMissionView()) Tint(Shared->Gate,FColor(173,32,35));
    Shared->Gate->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    FrontierGate::Install(*Shared->Gate);
    if (HasMissionView()) Objective = Marker(TEXT("JobBeacon"), FColor(43,255,194), FVector(.44,.44,1.3));
    if (HasMissionView() && Shared->MapId==16) Commander.Build(*this,Cube.Get(),Surface.Get());
    Shared->Field.Start(*this);
    if(!LoadError.IsEmpty()) return;
    bReady = true;
    Retry();
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierIdentityTest"))) VerifyObjectState();
    if (bReady && bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierAutoAimTest")))
        Shared->Field.VerifyAutoAim(*this);
    if (bReady && bCheckRun && Shared->MapId==16 && FParse::Param(FCommandLine::Get(),TEXT("FrontierAutoBalance")))
        VerifyAutoBalance();
#endif
    if (HasMissionView()) SetupDeck();
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRescueTest"))) Shared->WorldFx.VerifyRescue(*this);
#endif
    if (bCheckRun || !HasMissionView()) BeginFlight(false);
}

void AFrontierPilot::PlayCue(FName Cue)
{
    if (HasMissionView()) PendingSounds.Add(Cue);
}

void AFrontierPilot::FlushSounds()
{
    if (PendingSounds.IsEmpty()) return;
    if (HasMissionView() && Preferences && !Preferences->bMuted && Preferences->EffectsLevel>0)
        for (const FName Cue:PendingSounds)
            if (const auto* Sound=Audio.Find(Cue))
                UGameplayStatics::PlaySound2D(this,Sound->Get(),.0055f*Preferences->EffectsLevel);
    PendingSounds.Reset();
}

FVector AFrontierPilot::Feet() const
{
    return GetActorLocation() - FVector(0,0,HalfHeight);
}

FVector AFrontierPilot::BossPosition() const
{
    return FVector(Shared->Duel.Z*100, Shared->Duel.X*100, 0);
}

void AFrontierPilot::RefreshLoadouts()
{
    SuitRig.ClosePreview();
    Campaign.Classes=BaseClasses;
    for (int32 Id=0;Id<Campaign.Classes.Num();++Id)
        Career->ApplyLoadout(Id,Campaign.Classes[Id]);
}

void AFrontierPilot::SwitchWeapon()
{
    if (PilotGear->SecondaryIndex==INDEX_NONE || !PilotGear->Magazines.Switch(PilotGear->Ammo,PilotGear->Life<=0 || Shared->bCleared || Deck.bOpen ||
        PilotGear->PilotMotion.Dodging() || IsRushing() || PilotGear->GunDelay>0 || PilotGear->Reload>0)) return;
    Swap(PilotGear->Holstered,Campaign.Classes[RoleIndex]);
    PilotGear->GunDelay=.32f;
    Flash=0;
    if (HasMissionView())
    {
        SuitRig.ClosePreview();
        SuitRig.Build(*this);
    }
    PlayCue(TEXT("Uplink"));
}

void AFrontierPilot::Choose(int32 Index)
{
    AutoTarget=INDEX_NONE;
    ClearPower();
    // In-mission weapon switches never alter the saved primary or recharge a magazine.
    if (PilotGear->Magazines.Second) Swap(PilotGear->Holstered,Campaign.Classes[RoleIndex]);
    PilotGear->Magazines={};
    PilotGear->SecondaryIndex=Career->SecondaryAt(Index);
    if (PilotGear->SecondaryIndex!=INDEX_NONE)
    {
        PilotGear->Holstered=BaseClasses[Index];
        if (Career->PreviewLoadout(Index,PilotGear->SecondaryIndex,PilotGear->Holstered)) PilotGear->Magazines.Other=PilotGear->Holstered.Capacity;
        else PilotGear->SecondaryIndex=INDEX_NONE;
    }
    RoleIndex = Index;
    if (auto* Member=Shared->Member(ActiveAccount())) Member->ClassIndex=Index;
    PilotGear->Reload = PilotGear->GunDelay = Flash = 0;
    const auto& Pilot = Campaign.Classes[Index];
    PilotGear->Life = Pilot.HP;
    PilotGear->Ammo = Pilot.Capacity;
    GetCharacterMovement()->MaxWalkSpeed = Pilot.Speed * 100;
    if (!HasMissionView()) return;
    UClass* Rig = FFrontierRig::ModelClass(Index);
    const AActor* PreviousModel = Suit->GetChildActor();
    Joints.Reset();
    if (Rig) Suit->SetChildActorClass(Rig);
    AActor* ModelActor = Suit->GetChildActor();
    if (!Rig || !ModelActor)
    {
        LoadError = FString::Printf(TEXT("Nie można wczytać pancerza klasy %s"),*Pilot.Name);
        bReady = false;
        UE_LOG(LogTemp,Error,TEXT("%s"),*LoadError);
        return;
    }
    TInlineComponentArray<UStaticMeshComponent*> Pieces(ModelActor);
    for (UStaticMeshComponent* Piece : Pieces)
    {
        if (Piece->ComponentTags.Num()) Joints.Add(Piece->ComponentTags[0],Piece);
    }
    // On respawn the actor can be reused. Never bind to a mid-stride or death pose.
    if (PreviousModel != ModelActor || JointRest.IsEmpty())
    {
        JointRest.Reset();
        for (const auto& Entry : Joints)
            JointRest.Add(Entry.Key,Entry.Value->GetRelativeLocation());
    }
    Gait = FFrontierGait{};
    BarrelAngle = BreathPhase = 0;
    Suit->SetRelativeLocationAndRotation(FVector(0,0,-HalfHeight),FRotator::ZeroRotator);
    for (const auto& Entry : Joints)
        Entry.Value->SetRelativeLocationAndRotation(JointRest.FindRef(Entry.Key),FRotator::ZeroRotator);
    SuitRig.Build(*this);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_PILOT map=%d class=%d weapon=%s parts=%d"),Shared->MapId,RoleIndex,*Pilot.Weapon,Joints.Num());
}

bool AFrontierPilot::CanRecordCareer() const
{
    return Career && !bPractice && !bCheckRun && !CoopSize() && FrontierMissions::Playable(Shared->MapId);
}

void AFrontierPilot::Retry()
{
    Shared->WorldFx.ResetFeedback(*this);
    AimPitch=0;
    if (Shared->bShip) { Shared->Patrol.Retry(*this); return; }
    Pads.Clear();
    // A personal respawn cannot rewind the other pilots' fight.
    const bool Rejoin=CoopSize()>1 && Shared->Updates>0 && PilotGear->Life<=0;
    if (!Rejoin)
    {
        const auto& Arena = Campaign.Maps[Shared->MapId-1];
        // A retry resumes this encounter. Fresh deployments and practice still reset.
        const bool ResumeBoss=Shared->bCheckpoint && PilotGear->Life<=0 && Shared->Duel.MaxHP>0;
        const float RemainingLife=Shared->Duel.HP, RemainingPlate=Shared->Duel.Armor;
        const float Durability=FrontierCoopStages::Scale(CoopSize());
        Shared->Duel.Reset(Arena.HP*Durability,Arena.Armor*Durability);
        if (ResumeBoss)
        {
            Shared->Duel.HP=FMath::Clamp(RemainingLife,0.f,Shared->Duel.MaxHP);
            Shared->Duel.Armor=FMath::Clamp(RemainingPlate,0.f,Shared->Duel.MaxArmor);
        }
        Shared->Duel.X = Campaign.Boss.Y * .01f;
        Shared->Duel.Z = Campaign.Boss.X * .01f;
        if (HasMissionView() && Shared->MapId==16) Commander.Update(BossPosition(),FVector(-100,0,0),Shared->Duel);
        Shared->Field.Retry(*this);
    }
    PilotGear->PowerCooldown = 0;
    PilotGear->PilotMotion.Stop();
    PilotGear->GunDelay = PilotGear->Reload = Flash = Hurt = Hold = CueDelay = 0;
    Choose(RoleIndex);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    const FVector Origin = Shared->bCheckpoint ? Campaign.Gate + FVector(500,0,0) : CoopStage()>0 ? Shared->Crew.Checkpoint : Campaign.Spawn;
    const FRotator Entry(0,FrontierMissions::LandingYaw(Shared->MapId,Shared->bCheckpoint),0);
    SetActorLocationAndRotation(Origin + FVector(0,0,100),Entry,false,nullptr,ETeleportType::TeleportPhysics);
    if (!Rejoin) Advance(0);
}

void AFrontierPilot::Advance(float Seconds)
{
    if (Campaign.Jobs.IsValidIndex(Shared->JobIndex))
    {
        const auto& Job = Campaign.Jobs[Shared->JobIndex];
        Shared->Field.PresentObjective(*this,Job.Point,false);
        const FVector Delta = Job.Point - Feet();
        const bool Device=Shared->MapId<=3 && Shared->JobIndex==0;
        if (Device && Shared->Field.Breakable>0) return;
        if (!Device && (Delta.Size2D() > FrontierInteractionRange || FMath::Abs(Delta.Z) > 115))
        {
            Hold = 0;
            return;
        }
        const int32 Code=FrontierEncounters::Circuits[Shared->MapId-1][Shared->JobIndex];
        if (Code && !Shared->Patrol.Solved(Shared->JobIndex)) return;
        Hold += Seconds;
        if (!Code && !Device && Hold < Job.Hold) return;
        Hold = 0;
        Shared->CompleteGoal(ActiveAccount(),Shared->JobIndex);
        ++Shared->JobIndex;
        if (CanRecordCareer()) bCareerWriteError |= !Career->RecordObjective(RoleIndex);
        PlayCue(TEXT("Uplink"));
        if (Shared->JobIndex < Campaign.Jobs.Num()) return;
        FrontierGate::Open(*Shared->Gate,true);
        Shared->Gate->SetVisibility(false);
        if (Objective) Objective->SetVisibility(false);
        PlayCue(TEXT("Gate"));
    }
    if (CoopSize() && CoopStage()<3) return;
    if (!Shared->bCheckpoint && Shared->JobIndex==Campaign.Jobs.Num() && Feet().X > Campaign.Gate.X + 145)
    {
        Shared->bCheckpoint = true;
        if(CoopSize()) Shared->Crew.Checkpoint=Campaign.Gate+FVector(500,0,0);
        Shared->Gate->SetVisibility(true);
        FrontierGate::Open(*Shared->Gate,false);
    }
    Shared->Duel.bActive = Shared->bCheckpoint && Shared->Duel.HP > 0;
}

FVector AFrontierPilot::FiringDirection() const
{
    if (AutoTarget!=INDEX_NONE) return AssistRay;
    return FRotator(AimPitch,GetActorRotation().Yaw,0).Vector();
}

FVector AFrontierPilot::TraceAim() const
{
    return TraceShot(FiringDirection());
}

FVector AFrontierPilot::TraceShot(const FVector& Ray,UPrimitiveComponent** First) const
{
    if(First) *First=nullptr;
    const FVector Origin=GetActorLocation()+FVector(0,0,25);
    const FVector End=Origin+Ray*(100.f*Campaign.Classes[RoleIndex].Range);
    FHitResult Result;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierFire),false,this);
    if (GetWorld()->LineTraceSingleByChannel(Result,Origin,MuzzleLocation(),ECC_Visibility,Params)
        || GetWorld()->LineTraceSingleByChannel(Result,Origin,End,ECC_Visibility,Params))
    {
        if(First) *First=Result.GetComponent();
        return Result.ImpactPoint;
    }
    return End;
}

bool AFrontierPilot::AutoAim(float Seconds,bool bManualLook)
{
    if (!Preferences || !Preferences->bAutoAim || !bReady || bCheckRun ||
        Deck.bOpen || Deck.bPaused || Deck.bSuppressFire || Shared->Shuttle || Range.Active() ||
        Shared->Patrol.Panel!=INDEX_NONE || PilotGear->Life<=0 || Shared->bCleared || IsRushing() || PilotGear->PilotMotion.Dodging() ||
        Seconds<=0 || !Campaign.Classes.IsValidIndex(RoleIndex)) { AutoTarget=INDEX_NONE; return false; }
#if WITH_DEV_AUTOMATION_TESTS
    if (bStickProbe || (bMenuProbe && !FParse::Param(FCommandLine::Get(),TEXT("FrontierShowLock")))) return false;
#endif
    return AcquireTarget(Seconds,bManualLook,Preferences->AimPriority,Preferences->ViewMode!=0);
}

bool AFrontierPilot::AcquireTarget(float Seconds,bool bManualLook,int32 Priority,bool AllowPitch)
{
    FrontierAim::FSelection Pick(AutoTarget,Priority);
    AutoTarget=INDEX_NONE;
    if (PilotGear->Life<=0 || Shared->bCleared || IsRushing() || PilotGear->PilotMotion.Dodging()) return false;
    const auto& Kit=Campaign.Classes[RoleIndex];
    const double Reach=Kit.Range*100.;
    const FVector Origin=GetActorLocation()+FVector(0,0,25);
    const FVector Forward=GetActorForwardVector();
    const int32 Sector=Shared->bShip ? SectorIndex() : INDEX_NONE;
    const int32 Count=Shared->bShip ? Shared->Patrol.Guards.Num() : Shared->Field.Agents.Num();
    auto Body=[&](int32 Id){ return Shared->bShip ? Shared->Patrol.AimTarget(Id,Sector) : Shared->Field.AimTarget(*this,Id); };
    const FCollisionQueryParams Sight(SCENE_QUERY_STAT(FrontierAutoAim),false,this);
    const FVector Muzzle=MuzzleLocation();
    const double Elevation=FrontierAim::AssistAngle(bManualLook);
    auto Evaluate=[&](int32 Id)
    {
        const auto Target=Body(Id);
        if (Target.Height<=0. || FVector::DistSquared2D(Target.Base,Origin)>FMath::Square(Reach+Target.Radius)) return;
        // Aim at the torso from the weapon's physical centre line, including
        // in top-down view. Use the same height and radius as the damage ray.
        const FVector Delta=Target.Base+FVector(0,0,.57*Target.Height)-Origin;
        if (Delta.SizeSquared2D()<.01) return;
        const double Facing=FVector::DotProduct(Delta.GetSafeNormal2D(),Forward);
        if (!FrontierAim::InCone(Facing,bManualLook)) return;
        FRotator Look=Delta.Rotation();
        // Top-down has no pitch input. Other views assist only as far as
        // the pitch window allows, with the hit volume deciding contact.
        if (AllowPitch)
            Look.Pitch=FMath::Clamp(Look.Pitch,AimPitch-Elevation,AimPitch+Elevation);
        Look.Pitch=FMath::Clamp(Look.Pitch,-50.,55.);
        const FVector Ray=Look.Vector();
        const double Contact=Target.Contact(Origin,Ray,Reach);
        const bool Chosen=Pick.Consider(Id,true,Contact,Reach,Facing,[&]()
        {
            // These analytical hit volumes aren't world colliders. Don't lock
            // a vulnerable enemy behind one that will absorb the shot.
            if (Id!=FrontierAim::Boss)
            {
                for (int32 I=0;I<Count;++I)
                    if (I!=Id && Body(I).InFrontOf(Origin,Ray,Contact)) return false;
                if (!Shared->bShip && Id>=0 && Shared->Field.Breakable>0 && Body(FrontierAim::Device).InFrontOf(Origin,Ray,Contact))
                    return false;
            }
            const FVector Point=Origin+Ray*Contact;
            // The real muzzle follows the player; never predict a rotated barrel.
            auto Blocked=[&](const FVector& From,const FVector& To)
            {
                return GetWorld()->LineTraceTestByChannel(From,To,ECC_Visibility,Sight);
            };
            return !Blocked(Origin,Point) && !Blocked(Origin,Muzzle) && !Blocked(Muzzle,Point);
        },Target.LifeFraction,Target.Threat);
        if (Chosen) AssistRay=Ray;
    };
    if (!Shared->bShip && Shared->bCheckpoint) Evaluate(FrontierAim::Boss);
    else
    {
        // Usually the existing target wins, avoiding extra visibility traces.
        if (Pick.Old>=0 && Pick.Old<Count) Evaluate(Pick.Old);
        for (int32 I=0;I<Count;++I) if (I!=Pick.Old) Evaluate(I);
        if (!Shared->bShip && Pick.Target==INDEX_NONE) Evaluate(FrontierAim::Device);
    }
    AutoTarget=Pick.Target;
    return AutoTarget!=INDEX_NONE;
}

FrontierAim::TTarget<FVector> AFrontierPilot::CurrentAutoTarget() const
{
    return Shared->bShip ? Shared->Patrol.AimTarget(AutoTarget,SectorIndex()) : Shared->Field.AimTarget(*this,AutoTarget);
}

void AFrontierHUD::DrawAutoTarget(const AFrontierPilot& Pilot,float Scale)
{
    if (Pilot.AutoTarget==INDEX_NONE || !Pilot.Preferences || !Pilot.Preferences->bAutoAim ||
        Pilot.PilotGear->Life<=0 || Pilot.Shared->bCleared || Pilot.Deck.bOpen || Pilot.Deck.bPaused ||
        Pilot.Deck.bSuppressFire || Pilot.Shared->Shuttle || Pilot.Range.Active() || Pilot.IsRushing() ||
        Pilot.PilotGear->PilotMotion.Dodging() || !Pilot.View) return;
    const auto Target=Pilot.CurrentAutoTarget();
    if (Target.Height<=0.) return;
    // In the overhead camera AimEnd is only refreshed when a round is fired.
    // Check alignment against the current pose even while reloading.
    const FVector Origin=Pilot.GetActorLocation()+FVector(0,0,25);
    const bool Locked=Target.Contact(Origin,Pilot.FiringDirection(),Pilot.Campaign.Classes[Pilot.RoleIndex].Range*100.)>=0.;
    FrontierReticle::Draw(*this,Target.Base+FVector(0,0,.57*Target.Height),Pilot.View->GetRightVector(),
        Target.Radius,.48*Target.Height,Scale,Locked);
}

bool AFrontierPilot::AutoShotClear() const
{
    // Re-read health and mission state for every round. A long frame can
    // contain several shots, or a checkpoint can close between aim and fire.
    if (AutoTarget==INDEX_NONE || PilotGear->Life<=0 || Shared->bCleared || Shared->Shuttle || Range.Active() ||
        Shared->Patrol.Panel!=INDEX_NONE || IsRushing() || PilotGear->PilotMotion.Dodging()) return false;
    const auto Target=CurrentAutoTarget();
    if (Target.Height<=0.) return false;
    const FVector Origin=GetActorLocation()+FVector(0,0,25);
    const FVector Ray=FiringDirection();
    const double Limit=FVector::DotProduct(AimEnd-Origin,Ray);
    return FVector::PointsAreNear(AimEnd,Origin+Ray*Limit,.5) && Target.Contact(Origin,Ray,Limit)>=0.;
}

void AFrontierPilot::Shoot(float Seconds, bool bFire, bool bAutomatic)
{
    const FFrontierClass& Kit = Campaign.Classes[RoleIndex];
    const float Rate=Kit.Rate*FrontierBalance::WeaponSpeed(RoleIndex,PilotGear->PowerLeft>0);
    const float Damage=Kit.Hit*FrontierBalance::WeaponDamage(RoleIndex,PilotGear->PowerLeft>0);
    PilotGear->GunDelay = bFire && PilotGear->GunDelay == 0 ? 0.f : PilotGear->GunDelay - Seconds;
    if (PilotGear->Reload > 0)
    {
        PilotGear->GunDelay = 0;
        PilotGear->Reload = FMath::Max(0.f, PilotGear->Reload - Seconds);
        if (PilotGear->Reload <= 0) PilotGear->Ammo = Kit.Capacity;
        return;
    }
    if (!bFire || PilotGear->PilotMotion.Dodging())
    {
        PilotGear->GunDelay = FMath::Max(0.f,PilotGear->GunDelay);
        return;
    }
    PilotGear->GunDelay = FMath::Max(-.125f,PilotGear->GunDelay);
    while (PilotGear->GunDelay <= 0 && PilotGear->Ammo > 0)
    {
        if (bAutomatic)
        {
            AimEnd=TraceAim();
            if (!AutoShotClear()) { PilotGear->GunDelay=0; break; }
        }
        PilotGear->GunDelay += 1.f / Rate;
        ++Shared->Debrief.Shots;
        // The entire shell is one accepted trigger. The rig consumes this
        // event once in UpdatePose even when the centre pellet hits cover.
        Gait.Fired = true;
        --PilotGear->Ammo;
        if (PilotGear->Ammo <= 0) PilotGear->Reload = FMath::Max(.01f,Kit.Reload);
        // Keep the aim aligned to the centre line and check the short path to the muzzle.
        const FVector Origin = GetActorLocation() + FVector(0,0,25);
        const FVector Axis=FiringDirection();
        const bool Scatter=RoleIndex==5;
        const FFrontierScatter Pattern(Axis,Shared->Debrief.Shots,Scatter);
        // Keep a central pellet on the reticle. Six outer rays test cover independently.
        // Debit a shell and kick the weapon just once. The full pattern sums to one hit.
        const int32 Count=Scatter?FrontierBalance::Pellets:1;
        for(int32 N=0;N<Count;++N)
        {
            const FVector Ray=Pattern.Ray(N);
            UPrimitiveComponent* First=nullptr;
            const FVector Solid=TraceShot(Ray,&First);
            FVector End=Solid;
            const double Limit=FVector::DotProduct(End-Origin,Ray);
            if (Scatter && (Limit<=0. || !FVector::PointsAreNear(End,Origin+Ray*Limit,.5)))
            {
                if(!N) ShotEnd=End;
                continue;
            }
            float Part=Scatter ? Damage*FrontierBalance::Payload(N) : Damage;
            bool CombatHit=false;
            if (Shared->bShip) CombatHit=Shared->Patrol.Fire(*this,Origin,End,Part,Ray);
            else if (!Shared->bCheckpoint) CombatHit=Shared->Field.Fire(*this,Origin,End,Part,Ray);
            else if (Shared->Duel.bActive && Shared->Duel.HP>0)
            {
                const FVector Relative=Origin-BossPosition();
                const double HitAt=FrontierFlight::BossHit(Relative.X,Relative.Y,Relative.Z,Ray.X,Ray.Y,Ray.Z,Limit);
                if(HitAt>=0.)
                {
                    CombatHit=true;
                    End=Origin+Ray*HitAt;
                    const float ArmorBefore=Shared->Duel.Armor;
                    Part*=FrontierBalance::Breach(RoleIndex,PilotGear->PowerLeft>0,HitAt);
                    const float Pool=Shared->Duel.HP+Shared->Duel.Armor;
                    Shared->Duel.Hit(Part);
                    CreditDamage(Pool,Shared->Duel.HP+Shared->Duel.Armor,Shared->BossId);
                    Shared->WorldFx.BossHit(*this,End,Ray,Part,ArmorBefore);
                    if (Shared->Duel.HP<=0 && CanRecordCareer()) bCareerWriteError |= !Career->RecordBoss(RoleIndex,Shared->MapId);
                }
            }
            if (!N) ShotEnd=End;
            Shared->WorldFx.Impact(*this,End,Part,!CombatHit && End.Equals(Solid,.001)?First:nullptr,CombatHit);
            if (PilotGear->Life<=0) return;
        }
        Flash = .052f;
        if (CueDelay <= 0) { PlayCue(TEXT("Pulse")); CueDelay = .085f; }
    }
}

void AFrontierPilot::UpdateDuel(float Seconds)
{
    if (Shared->Duel.HP <= 0)
    {
        if (HasMissionView() && Shared->MapId==16) Commander.Hide(Seconds);
        if (Objective) Objective->SetVisibility(true);
        Shared->Field.PresentObjective(*this,Campaign.Exit,true);
        if (FVector::Dist2D(Feet(),Campaign.Exit) <= FrontierInteractionRange)
        {
            SettleMission(Shared->Defeated.Num(),Shared->Field.SideDone());
        }
        return;
    }
    if (Shared->Duel.bActive) Spot(25+Shared->MapId);
    if (!Shared->Duel.bActive || Shared->MapId!=16) return;
    const FVector Here = Feet();
    Shared->Duel.bCloaked = RoleIndex==0 && PilotGear->PowerLeft>0;
    // Keep only the threatened cells until the duel confirms detonation.
    // Barrage replaces the first pattern with an echo during the same Step.
    FFrontierDuel::FTell Cells[9];
    const bool EchoBefore=Shared->Duel.bEcho;
    const int32 Pending=Shared->Duel.TellCount && Shared->Duel.Tells[0].Kind==FFrontierDuel::Circle &&
        Shared->Duel.Remaining<=Seconds+.00001f ? Shared->Duel.TellCount : 0;
    for(int32 I=0;I<Pending;++I)Cells[I]=Shared->Duel.Tells[I];
    Shared->Duel.Step(Seconds,Here.Y*.01f,Here.X*.01f);
    if(Pending && (Shared->Duel.Move==FFrontierDuel::Idle || Shared->Duel.bEcho!=EchoBefore))
        for(int32 I=0;I<Pending;++I)
        {
            const auto& Cell=Cells[I];
            if(Cell.Z>=550 && Cell.Z<620 && FMath::Abs(Cell.X)<21)
                Shared->WorldFx.Explosion(*this,FVector(Cell.Z*100.,Cell.X*100.,92),Cell.Radius*100.f,EchoBefore);
        }
    if (HasMissionView()) Commander.Update(BossPosition(),Here-BossPosition(),Shared->Duel,Seconds);
    if (Shared->Duel.DamageDue > 0 && !Shared->WorldFx.Shielded() && !PilotGear->PilotMotion.Dodging() && !IsRushing())
    {
        const float Incoming=FrontierBalance::BossDamage(Shared->MapId,Shared->Duel.DamageDue)*(1.f-Campaign.Classes[RoleIndex].Armor*.01f);
        const float Before=PilotGear->Life;
        PilotGear->Life -= Incoming*IncomingMultiplier(Incoming);
        Shared->WorldFx.ArmorHit(*this,BossPosition()+FVector(0,0,180),Before-PilotGear->Life);
        Hurt = .28f;
        PlayCue(TEXT("Hurt"));
        if (PilotGear->Life <= 0)
        {
            ++Shared->Deaths;
            Pads.Clear();
            if (CanRecordCareer()) bCareerWriteError |= !Career->RecordDeath(RoleIndex);
            ClearPower();
            PilotGear->PilotMotion.Stop();
            GetCharacterMovement()->DisableMovement();
        }
    }
}
