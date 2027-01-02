#include "FrontierGame.h"
#include "FrontierMobile.h"
#include "FrontierExposure.h"
#include "FrontierLink.h"
#include "FrontierBotRuns.h"
#include "Engine/GameInstance.h"
#include "FrontierPlayerController.h"
#include "FrontierScatter.h"
#include "FrontierWeaponClock.h"
#include "FrontierHit.h"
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
#include "Misc/CoreDelegates.h"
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
    PlayerControllerClass = AFrontierPlayerController::StaticClass();
    DefaultPawnClass = AFrontierPilot::StaticClass();
    HUDClass = AFrontierHUD::StaticClass();
    GameStateClass = AFrontierMissionState::StaticClass();
    PlayerStateClass = AFrontierMemberState::StaticClass();
}

void AFrontierPlayerController::OnPossess(APawn* Candidate)
{
    if (Candidate)
    {
        const auto* Pilot=Cast<AFrontierPilot>(Candidate);
        if (!Pilot || Pilot->IsCrewProxy() || (AssignedPilot.IsValid() && AssignedPilot.Get()!=Pilot) ||
            (Pilot->GetController() && Pilot->GetController()!=this) ||
            (Pilot->GetPlayerState() && Pilot->GetPlayerState()!=PlayerState)) return;
    }
    Super::OnPossess(Candidate);
    if (Candidate && GetPawn()==Candidate) AssignedPilot=Candidate;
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
    const bool ArenaTravel=GetWorld()->URL.GetOption(TEXT("Arena="),nullptr) && !Shared->bShip && Shared->MapId==2;
    if(!ArenaTravel && HasMissionView() && FrontierMissions::Playable(Shared->MapId) && FrontierMobile::Enabled())
        FFrontierCreature::Prepare(FrontierMissions::BossPage(Shared->MapId));
    Shared->Survival.Active=GetNetMode()==NM_Standalone && Shared->MapId==19 && !Shared->bShip &&
        !GetWorld()->URL.HasOption(TEXT("Crew")) &&
        FString(GetWorld()->URL.GetOption(TEXT("Survival="),TEXT("")))==TEXT("1");
    bool FreshSettings = bCheckRun || !HasMissionView();
#if WITH_DEV_AUTOMATION_TESTS
    bMenuProbe = !bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierMenuTest"))
        && FParse::Param(FCommandLine::Get(),TEXT("DeckFlow"));
#if WITH_EDITOR
    FString ArenaDir;
    if(!ArenaTravel && !bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierArenaMenu")) &&
       FParse::Value(FCommandLine::Get(),TEXT("UserDir="),ArenaDir) &&
       FPaths::GetCleanFilename(ArenaDir).StartsWith(TEXT("ArenaQA")) &&
       FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),ArenaDir))
        bMenuProbe=true;
#endif
    bStickProbe = FParse::Param(FCommandLine::Get(),TEXT("FrontierStickTest"));
    FreshSettings |= bMenuProbe || bStickProbe || FParse::Param(FCommandLine::Get(),TEXT("FrontierLobbyTest"));
#if WITH_EDITOR && PLATFORM_WINDOWS
    if (UFrontierMenuSave::IsNicknameProbe()) FreshSettings=false;
#endif
#endif
    Preferences = FreshSettings ? NewObject<UFrontierMenuSave>() : UFrontierMenuSave::Read();
    // The survey, character rigs and their shadow flags are constructed before SetupDeck.
    if (HasMissionView())
    {
        if (FrontierMobile::Enabled()) ApplyGraphics();
        FrontierExposure::Camera(View->PostProcessSettings,ArenaTravel?0:Shared->MapId);
    }
    if (!ArenaTravel && Shared->MapId>1 && FrontierMissions::Playable(Shared->MapId) && !FFrontierColony::Build(*GetWorld(),Shared->MapId,Campaign,LoadError,Preferences->bEnglish,HasMissionView()))
    {
        if (LoadError.IsEmpty()) LoadError=TEXT("Nie udało się odtworzyć sektora");
        UE_LOG(LogTemp,Error,TEXT("Frontier: %s"),*LoadError);
        return;
    }
    // Future network worlds must never open the local campaign as their account store.
    Career = (HasMissionView() || FFrontierLink::TestClient(*this)) && GetNetMode()==NM_Standalone && !(bCheckRun && (Shared->Survival.Active || FParse::Param(FCommandLine::Get(),TEXT("FrontierDisengageTest")))) ?
        UFrontierCareer::Read() : UFrontierCareer::NewSimulatedProfile();
    if (HasMissionView() && GetNetMode()==NM_Standalone && Career && !Career->IsTransientCareer() && GetGameInstance())
        if (auto* ActiveBots=GetGameInstance()->GetSubsystem<UFrontierBotRuns>()) ActiveBots->Resume(*Career);
    if (!bCheckRun && Career && !Career->IsTransientCareer() && !Career->IsReadOnly() &&
        !Career->EnsureFieldKit()) bCareerWriteError=true;
    BaseClasses = Campaign.Classes;
    RefreshLoadouts();
    RoleIndex = Preferences->Role;
    bSwap = Preferences->bSwap;
    bWaitForMapRelease = GetWorld()->URL.HasOption(TEXT("WaitForRelease"));
    const FString Requested = FString(GetWorld()->URL.GetOption(TEXT("Pilot="),TEXT("")));
    if (!Requested.IsEmpty() && Requested.IsNumeric()) RoleIndex = FMath::Clamp(FCString::Atoi(*Requested),0,Campaign.Classes.Num()-1);
#if WITH_DEV_AUTOMATION_TESTS
    int32 TrialMode=0;
    if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute")) &&
        FParse::Value(FCommandLine::Get(),TEXT("FrontierKitTrial="),TrialMode))
    {
        int32 Tier=Shared->MapId>=8?1:0;
        FParse::Value(FCommandLine::Get(),TEXT("FrontierCampaignKit="),Tier);
        Career=UFrontierCareer::NewSimulatedProfile();
        if (!Career->EquipTrial(RoleIndex,Tier)) { LoadError=TEXT("Invalid route loadout");return; }
        RefreshLoadouts();
        const auto& Approved=Campaign.Classes[RoleIndex];
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRIAL_BUILD map=%d role=%d level=%d weapon=%s hp=%.5f armor=%.5f build=%d"),
            Shared->MapId,RoleIndex,Career->ForRole(RoleIndex).Level,*Approved.Weapon,Approved.HP,Approved.Armor,Approved.TalentMask);
    }
#endif
    if (!Shared->Survival.Active) SetupCoop();
    else if (GetGameInstance()) NetworkDesk=GetGameInstance()->GetSubsystem<UFrontierSession>();
    if (!RegisterTeam()) { LoadError=TEXT("Cannot bind squad to mission"); return; }
    SoloRunId=FGuid::NewGuid();
    FGuid ActiveRun=SoloRunId;
    if (CoopSize() && (!FGuid::Parse(CoopRunId(),ActiveRun) || !ActiveRun.IsValid()))
    {
        LoadError=TEXT("Invalid mission identifier");
        return;
    }
    NextKitOperation=Career->KitActions.FindRef(ActiveRun);
    for (const auto& Member:Shared->Roster)
    {
        Member->Recipient=Member->Contribution.Id==1?Career.Get():NetworkDesk->LocalBotRecipient(Member->Contribution.Id);
        if(!Member->Recipient) { LoadError=TEXT("Cannot bind local crew recipient"); return; }
        Member->BoundProfile=Member->Recipient->OwnerId();
    }
    PrepareGunAudio();
    if (HasMissionView() && !IsCrewProxy() && !bCheckRun)
    {
        BindSpeechLifecycle(true);
        // Store fences any pending mirror even if this callback runs before
        // SuspendMirror. The log flush itself never queues another mirror.
        FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddWeakLambda(this,[this]()
        {
            if (IsInGameThread() && !IsEngineExitRequested() && !IsGarbageCollecting() &&
                ::IsValid(Shared.Get()) && ::IsValid(Career.Get()) && !Career->IsTransientCareer() && CanRecordCareer())
                bCareerWriteError|=!Career->FlushLog();
        });
    }
    if (HasMissionView()) for (const TCHAR* Name : {TEXT("Arrival"), TEXT("Liftoff"), TEXT("Metal0"), TEXT("Metal1"), TEXT("Gate"), TEXT("Pulse"), TEXT("Hurt"),
                              TEXT("Roll"), TEXT("OrbCast"), TEXT("SpinUp"), TEXT("Hit"), TEXT("Uplink"), TEXT("Cleared"), TEXT("open_box"),
                              TEXT("Warning"), TEXT("Wave"), TEXT("OrbBurst"), TEXT("Medic"), TEXT("Surge"), TEXT("Vent")})
    {
        FString Path = FString::Printf(TEXT("/Game/Frontier/Audio/%s.%s"),Name,Name);
        if (auto* Wave = LoadObject<USoundBase>(nullptr,*Path)) Audio.Add(FName(Name),Wave);
    }
    if(ArenaTravel)
    {
        bReady=true;
        Choose(RoleIndex);
        if(!FFrontierLink::Boot(*this))
        {
            bReady=false;
            LoadError=TEXT("Arena session unavailable");
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true);
        }
        return;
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
                RefreshAim();
                const FVector Predicted=AimEnd;
                OK &= AimBody==0 && !AimSurface.IsValid();
                const float Before=Dummy.HP.Life;
                PilotGear->Ammo=3;
                PilotGear->GunDelay=0;
                Shoot(1.f/60.f,Aligned,true);
                OK &= Aligned && PilotGear->Ammo==2 && Dummy.HP.Life<Before &&
                    ShotEnd.Equals(Predicted,.01) && SightPoint().Equals(Predicted,.01);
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
        if (FFrontierLink::Boot(*this)) return;
        if (HasMissionView()) SetupDeck();
#if WITH_DEV_AUTOMATION_TESTS
        if (bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRescueTest"))) Shared->WorldFx.VerifyRescue(*this);
#endif
        if (bCheckRun || !HasMissionView()) BeginFlight(false);
        return;
    }
    if (Shared->Survival.Active)
    {
        Campaign.Spawn=FFrontierSurvival::Centre();
        Campaign.Jobs.Empty();
        Shared->Field.Start(*this);
        if (!LoadError.IsEmpty()) return;
        bReady=true;
        Retry();
        if (HasMissionView() && !bCheckRun) SetupDeck();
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
    if (FFrontierLink::Boot(*this)) return;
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
    FlushReports();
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
    if (!IsWeaponReady() || PilotGear->SecondaryIndex==INDEX_NONE ||
        !FrontierWeaponClock::Valid(RoleIndex,PilotGear->Holstered) ||
        !FrontierWeaponClock::Matches(PilotGear->Holstered,PilotGear->Magazines.Second?PilotGear->Primary:PilotGear->Secondary) ||
        PilotGear->Magazines.Other<=0 || PilotGear->Magazines.Other>PilotGear->Holstered.Capacity ||
        !PilotGear->Magazines.Switch(PilotGear->Ammo,PilotGear->Life<=0 || Shared->bCleared || Deck.bOpen ||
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
    if (!Campaign.Classes.IsValidIndex(Index) || !BaseClasses.IsValidIndex(Index) || !Career) return;
    AutoTarget=INDEX_NONE;
    ClearPower();
    // In-mission weapon switches never alter the saved primary or recharge a magazine.
    if (PilotGear->Magazines.Second) Swap(PilotGear->Holstered,Campaign.Classes[RoleIndex]);
    PilotGear->Magazines={};
    // Both mounts are sealed from the server's own career at deployment.
    // Input can only request a swap, without selecting an item or its stats.
    PilotGear->Primary=BaseClasses[Index];
    Career->ApplyLoadout(Index,PilotGear->Primary);
    Campaign.Classes[Index]=PilotGear->Primary;
    PilotGear->Secondary={};
    PilotGear->SecondaryIndex=Career->SecondaryAt(Index);
    if (PilotGear->SecondaryIndex!=INDEX_NONE)
    {
        PilotGear->Holstered=BaseClasses[Index];
        if (Career->PreviewLoadout(Index,PilotGear->SecondaryIndex,PilotGear->Holstered) &&
            FrontierWeaponClock::Valid(Index,PilotGear->Holstered))
        {
            PilotGear->Secondary=PilotGear->Holstered;
            PilotGear->Magazines.Other=PilotGear->Holstered.Capacity;
        }
        else PilotGear->SecondaryIndex=INDEX_NONE;
    }
    RoleIndex = Index;
    Shared->Field.Pressure=FrontierCampaignPressure::Resolve(Shared->MapId,*Career,Index,CoopSize(),Shared->Survival.Active);
    if (!CoopSize()) Shared->Crew.Seat[0].Role=Index;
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
    const auto* LocalMember=Shared?Shared->Member(1):nullptr;
    return Career && LocalMember && LocalMember->Recipient==Career && LocalMember->BoundProfile==Career->OwnerId() &&
        ActiveAccount()==1 && !bPractice && !bCheckRun && !CoopSize() && !Shared->Survival.Active && FrontierMissions::Playable(Shared->MapId);
}

void AFrontierPilot::Retry()
{
    if (PilotGear->Life<=0) RecoverEnemies(0.f);
    Shared->WorldFx.ResetFeedback(*this);
    AimPitch=0;
    if (Shared->bShip) { Shared->Patrol.Retry(*this); return; }
    Pads.Clear();
    // A personal respawn cannot rewind the other pilots' fight.
    const bool Rejoin=CoopSize()>1 && Shared->Updates>0 && PilotGear->Life<=0;
    if (!Rejoin && !Shared->Survival.Active)
    {
        const auto& Arena = Campaign.Maps[Shared->MapId-1];
        // A living boss resets on a solo wipe. A kill before extraction
        // is permanent, even if a lingering hazard kills the last pilot.
        const bool Defeated=Shared->bCheckpoint && PilotGear->Life<=0 && Shared->Duel.MaxHP>0 && Shared->Duel.HP<=0;
        const float Durability=FrontierCoopStages::Scale(CoopSize());
        Shared->Duel.Reset(Arena.HP*Durability,Arena.Armor*Durability);
        if (Defeated) Shared->Duel.HP=Shared->Duel.Armor=0.f;
        Shared->Duel.X = Campaign.Boss.Y * .01f;
        Shared->Duel.Z = Campaign.Boss.X * .01f;
        if (HasMissionView() && Shared->MapId==16) Commander.Update(BossPosition(),FVector(-100,0,0),Shared->Duel);
        Shared->Field.Retry(*this);
    }
    // A death cannot be used to recharge the class ability against a colossus.
    const bool KeepCooldown=!Shared->Survival.Active && Shared->bCheckpoint && PilotGear->Life<=0 &&
        Shared->Duel.HP>0 && FrontierMilestone::IsMap(Shared->MapId);
    if (!KeepCooldown) PilotGear->PowerCooldown=0;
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
    if (Shared->Survival.Active) return;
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

void AFrontierPilot::RefreshAim()
{
    // Predict the centre pellet with the very same occupied volumes, muzzle
    // clearance, range and tie-breaking as Resolve. Never apply preview damage.
    const auto Contact=FFrontierHit::Trace(*this,*this,FiringDirection());
    AimEnd=Contact.Point;
    AimSurface=Contact.Surface;
    AimBody=Contact.Index;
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
                FHitResult Cover;
                return FFrontierWorld::TraceSight(*GetWorld(),Cover,From,To,Sight);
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
    if (Pilot.AimBody!=Pilot.AutoTarget) return;
    FrontierReticle::Draw(*this,Pilot.SightPoint(),Pilot.View->GetRightVector(),
        Target.Radius,.48*Target.Height,Scale,true);
}

bool AFrontierPilot::AutoShotClear() const
{
    // Re-read health and mission state for every round. A long frame can
    // contain several shots, or a checkpoint can close between aim and fire.
    if (AutoTarget==INDEX_NONE || PilotGear->Life<=0 || Shared->bCleared || Shared->Shuttle || Range.Active() ||
        Shared->Patrol.Panel!=INDEX_NONE || IsRushing() || PilotGear->PilotMotion.Dodging()) return false;
    return AimBody==AutoTarget && CurrentAutoTarget().Height>0.;
}

void AFrontierPilot::Shoot(float Seconds, bool bFire, bool bAutomatic)
{
    if (!IsWeaponReady() || Shared->Debrief.Shots<0 || Shared->Debrief.Shots>MAX_int32-128 ||
        !FMath::IsFinite(PilotGear->PowerLeft)) return;
    const auto& Kit=Campaign.Classes[RoleIndex];
    const float Rate=Kit.Rate*FrontierBalance::WeaponSpeed(RoleIndex,PilotGear->PowerLeft>0);
    const float Damage=Kit.Hit*FrontierBalance::WeaponDamage(RoleIndex,PilotGear->PowerLeft>0);
    if (!bAutomatic) AutoTarget=INDEX_NONE;
    FVector Axis=FVector::ZeroVector;
    const auto Ready=[&]()
    {
        if (!CanAcceptInput() || Shared->Patrol.Panel!=INDEX_NONE ||
            PilotGear->Life<=0 || IsRushing() || PilotGear->PilotMotion.Dodging() ||
            !(AimPitch>=-50.f && AimPitch<=55.f) || (bAutomatic && AutoTarget==INDEX_NONE)) return false;
        // The only possible directions come from the server pose or the
        // server's own assisted target. A client cannot supply an impact.
        Axis=FiringDirection();
        if (Axis.ContainsNaN() || !Axis.IsNormalized()) return false;
        if (!bAutomatic) return true;
        RefreshAim();
        return AutoShotClear();
    };
    const auto Dispatch=[&]()
    {
        // Ammo was debited once. Each pellet then takes its own cover test.
        ++Shared->Debrief.Shots;
        Gait.Fired=true;
        Flash=.052f;
        QueueReport(RoleIndex,Kit,0);
        const bool Scatter=RoleIndex==5;
        const FFrontierScatter Pattern(Axis,Shared->Debrief.Shots,Scatter);
        const int32 Count=Scatter?FrontierBalance::Pellets:1;
        for (int32 N=0;N<Count;++N)
        {
            const FVector Ray=Pattern.Ray(N);
            const float Part=Scatter ? Damage*FrontierBalance::Payload(N) : Damage;
            const FVector End=FFrontierHit::Resolve(*this,*this,Ray,Part);
            if (!N) ShotEnd=End;
            if (PilotGear->Life<=0 || Shared->bFinal || Shared->bCleared) return false;
        }
        return true;
    };
    FrontierWeaponClock::Advance(Seconds,Kit.Capacity,Rate,Kit.Reload,bFire,
        PilotGear->Ammo,PilotGear->GunDelay,PilotGear->Reload,Ready,Dispatch);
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
    if (Shared->Duel.bActive) Spot(FrontierMissions::BossPage(Shared->MapId));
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
