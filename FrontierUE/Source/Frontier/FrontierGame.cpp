#include "FrontierGame.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float HalfHeight = 98.f;
    constexpr float Reach = 250.f;
    constexpr int32 ArsenalIndex = 15;
    const FColor PilotColors[] = { FColor(48,207,230), FColor(255,156,56), FColor(80,224,133),
                                   FColor(164,132,253), FColor(70,167,255) };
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
    Move->GravityScale = 4.998f;
    Move->JumpZVelocity = 1714.f; // 3 m in a 0.7 s flight.
    Move->AirControl = .8f;
    Move->MaxAcceleration = 7200.f;
    Move->BrakingDecelerationWalking = 7800.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = Box.Object;
    Surface = Material.Object;

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PilotArmor"));
    Body->SetupAttachment(GetRootComponent());
    Body->SetStaticMesh(Cube);
    Body->SetRelativeScale3D(FVector(.63,.78,1.76));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto* Gun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
    Gun->SetupAttachment(GetRootComponent());
    Gun->SetStaticMesh(Cube);
    Gun->SetRelativeScale3D(FVector(1.09,.18,.19));
    Gun->SetRelativeLocation(FVector(72,18,35));
    Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    auto* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Rig"));
    Arm->SetupAttachment(GetRootComponent());
    Arm->SetRelativeRotation(FRotator(-55.f,0.f,0.f));
    Arm->TargetArmLength = 1442.f;
    Arm->bDoCollisionTest = false;
    auto* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDown"));
    Camera->SetupAttachment(Arm,USpringArmComponent::SocketName);
    Camera->FieldOfView = 72.f;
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
    for (const TCHAR* Name : {TEXT("Arrival"), TEXT("Gate"), TEXT("Pulse"), TEXT("Hurt"),
                              TEXT("Roll"), TEXT("Uplink"), TEXT("Cleared"), TEXT("open_box")})
    {
        FString Path = FString::Printf(TEXT("/Game/Frontier/Audio/%s.%s"),Name,Name);
        if (auto* Wave = LoadObject<USoundBase>(nullptr,*Path)) Audio.Add(FName(Name),Wave);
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
    Enemy = Marker(TEXT("Commandant"), FColor(240,60,27), FVector(2.5,2.5,3.8));
    bReady = true;
    Retry();
    PlayCue(TEXT("Arrival"));
}

void AFrontierPilot::PlayCue(FName Cue)
{
    if (const auto* Sound = Audio.Find(Cue))
        UGameplayStatics::PlaySound2D(this, Sound->Get(), .55f);
}

FVector AFrontierPilot::Feet() const
{
    return GetActorLocation() - FVector(0,0,HalfHeight);
}

FVector AFrontierPilot::BossPosition() const
{
    return FVector(Duel.Z*100, Duel.X*100, 0);
}

void AFrontierPilot::Choose(int32 Index)
{
    RoleIndex = Index;
    const auto& Pilot = Campaign.Classes[Index];
    Life = Pilot.HP;
    Ammo = Pilot.Capacity;
    GetCharacterMovement()->MaxWalkSpeed = Pilot.Speed * 100;
    Tint(Body, PilotColors[Index]);
}

void AFrontierPilot::Retry()
{
    const auto& Arena = Campaign.Maps[ArsenalIndex];
    Duel.Reset(Arena.HP,Arena.Armor);
    Duel.X = Campaign.Boss.Y * .01f;
    Duel.Z = Campaign.Boss.X * .01f;
    Enemy->SetVisibility(true);
    Enemy->SetWorldLocation(BossPosition()+FVector(0,0,190));
    Roll = Recovery = GunDelay = Reload = Flash = Hurt = Hold = CueDelay = 0;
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
        if (Delta.Size2D() > Reach || FMath::Abs(Delta.Z) > 115)
        {
            Hold = 0;
            return;
        }
        Hold += Seconds;
        if (Hold < Job.Hold) return;
        Hold = 0;
        ++JobIndex;
        PlayCue(TEXT("Uplink"));
        if (JobIndex < Campaign.Jobs.Num()) return;
        Gate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Gate->SetVisibility(false);
        Objective->SetVisibility(false);
        PlayCue(TEXT("Gate"));
    }
    if (!bCheckpoint && Feet().X > Campaign.Gate.X + 145)
    {
        bCheckpoint = true;
        Gate->SetVisibility(true);
        Gate->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    }
    Duel.bActive = bCheckpoint && Duel.HP > 0;
}

void AFrontierPilot::Shoot(float Seconds, bool bFire)
{
    const FFrontierClass& Kit = Campaign.Classes[RoleIndex];
    GunDelay = FMath::Max(-Seconds, GunDelay - Seconds);
    if (Reload > 0)
    {
        GunDelay = 0;
        Reload -= Seconds;
        if (Reload <= 0) Ammo = Kit.Capacity;
        return;
    }
    if (!bFire || Roll > 0)
    {
        GunDelay = FMath::Max(0.f,GunDelay);
        return;
    }
    while (GunDelay <= 0 && Ammo > 0)
    {
        GunDelay += 1.f / Kit.Rate;
        --Ammo;
        if (Ammo <= 0) Reload = FMath::Max(.01f,Kit.Reload);
        FVector A = GetActorLocation()+FVector(0,0,25);
        const FVector Ray = GetActorForwardVector();
        ShotEnd = A + Ray * (100.f * Kit.Range);
        FHitResult Result;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierFire),false,this);
        if (GetWorld()->LineTraceSingleByChannel(Result,A,ShotEnd,ECC_Visibility,Params))
            ShotEnd = Result.ImpactPoint;
        const double Along = FVector::DotProduct(BossPosition()-A,Ray);
        if (Duel.bActive && Along > 0 && Along <= FVector::Dist(A,ShotEnd)
            && FVector::Dist2D(A + Ray*Along,BossPosition()) < 130 && A.Z <= 380)
        {
            ShotEnd = A + Ray*Along;
            Duel.Hit(Kit.Hit);
        }
        Flash = .052f;
        if (CueDelay <= 0) { PlayCue(TEXT("Pulse")); CueDelay = .085f; }
    }
}

void AFrontierPilot::UpdateDuel(float Seconds)
{
    if (Duel.HP <= 0)
    {
        Enemy->SetVisibility(false);
        Objective->SetVisibility(true);
        Objective->SetWorldLocation(Campaign.Exit+FVector(0,0,100));
        if (FVector::Dist2D(Feet(),Campaign.Exit) <= Reach)
        {
            bCleared = true;
            bChest = FMath::RandRange(0,99) < Campaign.ChestPercent;
            PlayCue(bChest ? TEXT("open_box") : TEXT("Cleared"));
        }
        return;
    }
    if (!Duel.bActive) return;
    const FVector Here = Feet();
    Duel.Step(Seconds,Here.Y*.01f,Here.X*.01f);
    Enemy->SetWorldLocation(BossPosition()+FVector(0,0,190));
    if (Duel.DamageDue > 0 && Roll <= 0)
    {
        Life -= Duel.DamageDue*(1.f-Campaign.Classes[RoleIndex].Armor*.01f);
        Hurt = .28f;
        PlayCue(TEXT("Hurt"));
        if (Life <= 0)
        {
            ++Deaths;
            GetCharacterMovement()->DisableMovement();
        }
    }
}
