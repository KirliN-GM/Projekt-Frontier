#include "FrontierGame.h"
#include "FrontierBalance.h"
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
}

AFrontierPilot::AFrontierPilot()
{
    PrimaryActorTick.bCanEverTick = true;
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
    if (!Cube || !Surface || !Campaign.Load(LoadError))
    {
        if (LoadError.IsEmpty()) LoadError = TEXT("Brak siatki lub materiału podstawowego");
        UE_LOG(LogTemp, Error, TEXT("Frontier: %s"), *LoadError);
        return;
    }
    // Static geometry is already in RedArsenal.umap. Do not duplicate its colliders.
    Campaign.Boxes.Empty();
    bShip = UGameplayStatics::GetCurrentLevelName(this,true) == TEXT("MapOne");
    const FString RequestedMap=GetWorld()->URL.GetOption(TEXT("Mission="),TEXT("16"));
    MapId=bShip?1:FCString::Atoi(*RequestedMap);
    if (!bShip && (MapId<2 || MapId>16)) MapId=16;
#if WITH_DEV_AUTOMATION_TESTS
    bCheckRun = FParse::Param(FCommandLine::Get(),TEXT("FrontierVerify"));
#endif
    bool FreshSettings = bCheckRun;
#if WITH_DEV_AUTOMATION_TESTS
    bMenuProbe = !bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierMenuTest"))
        && FParse::Param(FCommandLine::Get(),TEXT("DeckFlow"));
    bStickProbe = FParse::Param(FCommandLine::Get(),TEXT("FrontierStickTest"));
    FreshSettings |= bMenuProbe || bStickProbe;
#endif
    Preferences = FreshSettings ? NewObject<UFrontierMenuSave>() : UFrontierMenuSave::Read();
    if (MapId>1 && MapId<16 && !FFrontierColony::Build(*GetWorld(),MapId,Campaign,LoadError,Preferences->bEnglish))
    {
        if (LoadError.IsEmpty()) LoadError=TEXT("Nie udało się odtworzyć sektora");
        UE_LOG(LogTemp,Error,TEXT("Frontier: %s"),*LoadError);
        return;
    }
    Career = UFrontierCareer::Read();
    BaseClasses = Campaign.Classes;
    RefreshLoadouts();
    RoleIndex = Preferences->Role;
    bSwap = Preferences->bSwap;
    bWaitForMapRelease = GetWorld()->URL.HasOption(TEXT("WaitForRelease"));
    const FString Requested = FString(GetWorld()->URL.GetOption(TEXT("Pilot="),TEXT("")));
    if (!Requested.IsEmpty() && Requested.IsNumeric()) RoleIndex = FMath::Clamp(FCString::Atoi(*Requested),0,4);
    for (const TCHAR* Name : {TEXT("Arrival"), TEXT("Liftoff"), TEXT("Metal0"), TEXT("Metal1"), TEXT("Gate"), TEXT("Pulse"), TEXT("Hurt"),
                              TEXT("Roll"), TEXT("OrbCast"), TEXT("SpinUp"), TEXT("Hit"), TEXT("Uplink"), TEXT("Cleared"), TEXT("open_box"),
                              TEXT("Warning"), TEXT("Wave"), TEXT("OrbBurst"), TEXT("Medic"), TEXT("Surge"), TEXT("Vent")})
    {
        FString Path = FString::Printf(TEXT("/Game/Frontier/Audio/%s.%s"),Name,Name);
        if (auto* Wave = LoadObject<USoundBase>(nullptr,*Path)) Audio.Add(FName(Name),Wave);
    }
    if (bShip)
    {
        Campaign.Spawn = Feet();
        Campaign.Jobs.Empty();
        bReady = true;
        Choose(RoleIndex);
        Patrol.Start(*this);
        SetupDeck();
        if (bCheckRun) BeginFlight(false);
        return;
    }
    // Character movement ignores components owned by its own pawn.
    auto* Door = GetWorld()->SpawnActor<AStaticMeshActor>(
        Campaign.Gate + FVector(0,0,250), FRotator::ZeroRotator);
    if (!Door) { LoadError = TEXT("Nie udało się utworzyć bramy"); return; }
    Gate = Door->GetStaticMeshComponent();
    Gate->SetMobility(EComponentMobility::Movable);
    Gate->SetStaticMesh(Cube);
    Gate->SetWorldScale3D(FVector(.48,48,5));
    Tint(Gate, FColor(173,32,35));
    Gate->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Objective = Marker(TEXT("JobBeacon"), FColor(43,255,194), FVector(.44,.44,1.3));
    if (MapId==16) Commander.Build(*this,Cube.Get(),Surface.Get());
    Field.Start(*this);
    bReady = true;
    Retry();
    SetupDeck();
    if (bCheckRun) BeginFlight(false);
}

void AFrontierPilot::PlayCue(FName Cue)
{
    if (!Preferences || Preferences->bMuted || Preferences->EffectsLevel<=0) return;
    if (const auto* Sound = Audio.Find(Cue))
        UGameplayStatics::PlaySound2D(this, Sound->Get(), .0055f*Preferences->EffectsLevel);
}

FVector AFrontierPilot::Feet() const
{
    return GetActorLocation() - FVector(0,0,HalfHeight);
}

FVector AFrontierPilot::BossPosition() const
{
    return FVector(Duel.Z*100, Duel.X*100, 0);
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
    if (SecondaryIndex==INDEX_NONE || !Magazines.Switch(Ammo,Life<=0 || bCleared || Deck.bOpen ||
        PilotMotion.Dodging() || IsRushing() || GunDelay>0 || Reload>0)) return;
    Swap(Holstered,Campaign.Classes[RoleIndex]);
    GunDelay=.32f;
    Flash=0;
    SuitRig.ClosePreview();
    SuitRig.Build(*this);
    PlayCue(TEXT("Uplink"));
}

void AFrontierPilot::Choose(int32 Index)
{
    ClearPower();
    // In-mission weapon switches never alter the saved primary or recharge a magazine.
    if (Magazines.Second) Swap(Holstered,Campaign.Classes[RoleIndex]);
    Magazines={};
    SecondaryIndex=Career->SecondaryAt(Index);
    if (SecondaryIndex!=INDEX_NONE)
    {
        Holstered=BaseClasses[Index];
        if (Career->PreviewLoadout(Index,SecondaryIndex,Holstered)) Magazines.Other=Holstered.Capacity;
        else SecondaryIndex=INDEX_NONE;
    }
    RoleIndex = Index;
    Reload = GunDelay = Flash = 0;
    const auto& Pilot = Campaign.Classes[Index];
    Life = Pilot.HP;
    Ammo = Pilot.Capacity;
    GetCharacterMovement()->MaxWalkSpeed = Pilot.Speed * 100;
    const FString Model = FString::Printf(TEXT("/Game/Frontier/Pilots/BP_Operator%d.BP_Operator%d_C"),Index,Index);
    UClass* Rig = LoadClass<AActor>(nullptr,*Model);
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
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_PILOT map=%d class=%d weapon=%s parts=%d"),MapId,RoleIndex,*Pilot.Weapon,Joints.Num());
}

bool AFrontierPilot::CanRecordCareer() const
{
    return Career && !bPractice && !bCheckRun;
}

void AFrontierPilot::Retry()
{
    AimPitch=0;
    if (bShip) { Patrol.Retry(*this); return; }
    Pads.Clear();
    const auto& Arena = Campaign.Maps[MapId-1];
    // A retry resumes this encounter. Fresh deployments and practice still reset.
    const bool ResumeBoss=bCheckpoint && Life<=0 && Duel.MaxHP>0;
    const float RemainingLife=Duel.HP, RemainingPlate=Duel.Armor;
    Duel.Reset(Arena.HP,Arena.Armor);
    if (ResumeBoss)
    {
        Duel.HP=FMath::Clamp(RemainingLife,0.f,Arena.HP);
        Duel.Armor=FMath::Clamp(RemainingPlate,0.f,Arena.Armor);
    }
    Duel.X = Campaign.Boss.Y * .01f;
    Duel.Z = Campaign.Boss.X * .01f;
    if (MapId==16) Commander.Update(BossPosition(),FVector(-100,0,0),Duel);
    Field.Retry(*this);
    PowerCooldown = 0;
    PilotMotion.Stop();
    GunDelay = Reload = Flash = Hurt = Hold = CueDelay = 0;
    Choose(RoleIndex);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    const FVector Origin = bCheckpoint ? Campaign.Gate + FVector(500,0,0) : Campaign.Spawn;
    SetActorLocationAndRotation(Origin + FVector(0,0,100),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
    Advance(0);
}

void AFrontierPilot::Advance(float Seconds)
{
    if (Campaign.Jobs.IsValidIndex(JobIndex))
    {
        const auto& Job = Campaign.Jobs[JobIndex];
        Objective->SetWorldLocation(Job.Point + FVector(0,0,100));
        const FVector Delta = Job.Point - Feet();
        const bool Device=MapId<=3 && JobIndex==0;
        if (Device && Field.Breakable>0) return;
        if (!Device && (Delta.Size2D() > FrontierInteractionRange || FMath::Abs(Delta.Z) > 115))
        {
            Hold = 0;
            return;
        }
        const int32 Code=FrontierEncounters::Circuits[MapId-1][JobIndex];
        if (Code && !Patrol.Solved(JobIndex)) return;
        Hold += Seconds;
        if (!Code && !Device && Hold < Job.Hold) return;
        if (Device) { Tint(Objective,FColor(43,255,194)); Objective->SetWorldScale3D(FVector(.44,.44,1.3)); }
        Hold = 0;
        ++JobIndex;
        if (CanRecordCareer()) bCareerWriteError |= !Career->RecordObjective(RoleIndex);
        PlayCue(TEXT("Uplink"));
        if (JobIndex < Campaign.Jobs.Num()) return;
        Gate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Gate->SetVisibility(false);
        Objective->SetVisibility(false);
        PlayCue(TEXT("Gate"));
    }
    if (!bCheckpoint && JobIndex==Campaign.Jobs.Num() && Feet().X > Campaign.Gate.X + 145)
    {
        bCheckpoint = true;
        Gate->SetVisibility(true);
        Gate->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    }
    Duel.bActive = bCheckpoint && Duel.HP > 0;
}

FVector AFrontierPilot::FiringDirection() const
{
    return FRotator(AimPitch,GetActorRotation().Yaw,0).Vector();
}

FVector AFrontierPilot::TraceAim() const
{
    const FVector Origin=GetActorLocation()+FVector(0,0,25);
    const FVector End=Origin+FiringDirection()*(100.f*Campaign.Classes[RoleIndex].Range);
    FHitResult Result;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierFire),false,this);
    if (GetWorld()->LineTraceSingleByChannel(Result,Origin,MuzzleLocation(),ECC_Visibility,Params)
        || GetWorld()->LineTraceSingleByChannel(Result,Origin,End,ECC_Visibility,Params))
        return Result.ImpactPoint;
    return End;
}

void AFrontierPilot::Shoot(float Seconds, bool bFire)
{
    const FFrontierClass& Kit = Campaign.Classes[RoleIndex];
    const float Rate=Kit.Rate*FrontierBalance::WeaponSpeed(RoleIndex,PowerLeft>0);
    const float Damage=Kit.Hit*FrontierBalance::WeaponDamage(RoleIndex,PowerLeft>0);
    GunDelay = bFire && GunDelay == 0 ? 0.f : GunDelay - Seconds;
    if (Reload > 0)
    {
        GunDelay = 0;
        Reload = FMath::Max(0.f, Reload - Seconds);
        if (Reload <= 0) Ammo = Kit.Capacity;
        return;
    }
    if (!bFire || PilotMotion.Dodging())
    {
        GunDelay = FMath::Max(0.f,GunDelay);
        return;
    }
    GunDelay = FMath::Max(-.125f,GunDelay);
    while (GunDelay <= 0 && Ammo > 0)
    {
        GunDelay += 1.f / Rate;
        --Ammo;
        if (Ammo <= 0) Reload = FMath::Max(.01f,Kit.Reload);
        // Keep the aim aligned to the centre line and check the short path to the muzzle.
        const FVector Origin = GetActorLocation() + FVector(0,0,25);
        const FVector Ray = FiringDirection();
        ShotEnd = Preferences->ViewMode==0 ? TraceAim() : AimEnd;
        // Intersect the actual vertical span, including oblique shots from the catwalk.
        const FVector Relative=Origin-BossPosition();
        const double HitAt=FrontierFlight::BossHit(Relative.X,Relative.Y,Relative.Z,Ray.X,Ray.Y,Ray.Z,
            FVector::DotProduct(ShotEnd-Origin,Ray));
        if (bShip) Patrol.Fire(*this,Origin,ShotEnd,Damage);
        else if (!bCheckpoint) Field.Fire(*this,Origin,ShotEnd,Damage);
        else if (Duel.bActive && HitAt>=0.)
        {
            ShotEnd=Origin+Ray*HitAt;
            const bool WasAlive=Duel.HP>0;
            const float ArmorBefore=Duel.Armor;
            Duel.Hit(Damage);
            if(WasAlive)WorldFx.BossHit(*this,ShotEnd,Ray,Damage,ArmorBefore);
            if (WasAlive && Duel.HP<=0 && CanRecordCareer())
                bCareerWriteError |= !Career->RecordBoss(RoleIndex,MapId);
        }
        Gait.Fired = true;
        WorldFx.Impact(*this,ShotEnd,Damage);
        if (Life<=0) return;
        Flash = .052f;
        if (CueDelay <= 0) { PlayCue(TEXT("Pulse")); CueDelay = .085f; }
    }
}

void AFrontierPilot::UpdateDuel(float Seconds)
{
    if (Duel.HP <= 0)
    {
        if (MapId==16) Commander.Hide(Seconds);
        Objective->SetVisibility(true);
        Objective->SetWorldLocation(Campaign.Exit+FVector(0,0,100));
        if (FVector::Dist2D(Feet(),Campaign.Exit) <= FrontierInteractionRange)
        {
            SettleMission(Defeated.Num(),Field.SideDone());
        }
        return;
    }
    if (Duel.bActive) Spot(25+MapId);
    if (!Duel.bActive || MapId!=16) return;
    const FVector Here = Feet();
    Duel.bCloaked = RoleIndex==0 && PowerLeft>0;
    // Keep only the threatened cells until the duel confirms detonation.
    // Barrage replaces the first pattern with an echo during the same Step.
    FFrontierDuel::FTell Cells[9];
    const bool EchoBefore=Duel.bEcho;
    const int32 Pending=Duel.TellCount && Duel.Tells[0].Kind==FFrontierDuel::Circle &&
        Duel.Remaining<=Seconds+.00001f ? Duel.TellCount : 0;
    for(int32 I=0;I<Pending;++I)Cells[I]=Duel.Tells[I];
    Duel.Step(Seconds,Here.Y*.01f,Here.X*.01f);
    if(Pending && (Duel.Move==FFrontierDuel::Idle || Duel.bEcho!=EchoBefore))
        for(int32 I=0;I<Pending;++I)
        {
            const auto& Cell=Cells[I];
            if(Cell.Z>=550 && Cell.Z<620 && FMath::Abs(Cell.X)<21)
                WorldFx.Explosion(*this,FVector(Cell.Z*100.,Cell.X*100.,92),Cell.Radius*100.f,EchoBefore);
        }
    Commander.Update(BossPosition(),Here-BossPosition(),Duel,Seconds);
    if (Duel.DamageDue > 0 && !WorldFx.Shielded() && !PilotMotion.Dodging() && !IsRushing())
    {
        const float Defence=IncomingMultiplier();
        Life -= FrontierBalance::BossDamage(MapId,Duel.DamageDue)*(1.f-Campaign.Classes[RoleIndex].Armor*.01f)*Defence;
        WorldFx.ArmorHit(*this,BossPosition()+FVector(0,0,180));
        Hurt = .28f;
        PlayCue(TEXT("Hurt"));
        if (Life <= 0)
        {
            ++Deaths;
            Pads.Clear();
            if (CanRecordCareer()) bCareerWriteError |= !Career->RecordDeath(RoleIndex);
            ClearPower();
            PilotMotion.Stop();
            GetCharacterMovement()->DisableMovement();
        }
    }
}
