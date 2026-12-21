#include "FrontierGame.h"
#include "Components/ChildActorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

bool AFrontierPilot::CanChoose() const
{
    return JobIndex == 0 && FVector::Dist2D(Campaign.Spawn,Feet()) < 600;
}

int32 AFrontierPilot::SectorIndex() const
{
    if (!bShip) return FMath::Clamp(int32(Feet().X/5000),0,Campaign.Maps[15].Sectors.Num()-1);
    // ShipMission.East: mission depth is Unity x + 12 m. Thresholds include the transfer tubes.
    const double Depth = Feet().Y * .01 + 12;
    return Depth < 38.8 ? 0 : Depth < 80.8 ? 1 : Depth < 126.8 ? 2 : Depth < 176.8 ? 3 : 4;
}

void AFrontierPilot::BuildDrone()
{
    if (Drone.Num()) return;
    auto* Sphere = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!Sphere) return;
    const FColor Blue(67,176,255), Steel(74,91,112);
    auto Part = [&](FName Label,FVector Offset,FVector Size,FColor Color)
    {
        auto* Item = Marker(Label,Color,Size);
        Item->SetStaticMesh(Sphere);
        Item->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
        Item->SetRelativeLocation(Offset);
        Drone.Add(Item);
    };
    Part(TEXT("Guardian"),FVector::ZeroVector,FVector(.51,.66,.38),Steel);
    Part(TEXT("Lens"),FVector(22,0,0),FVector(.16),Blue);
    for (int32 Side : {-1,1})
    {
        const FVector Offset(0,43*Side,0);
        Part(Side<0 ? TEXT("RotorL") : TEXT("RotorR"),Offset,FVector(.47,.43,.09),Blue);
        Part(Side<0 ? TEXT("HubL") : TEXT("HubR"),Offset,FVector(.42,.39,.17),Steel);
    }
}

void AFrontierPilot::ClearPower()
{
    PowerLeft = 0;
    for (auto& Item : Drone) Item->SetVisibility(false);
    if (auto* ArmorActor = Suit->GetChildActor()) ArmorActor->SetActorHiddenInGame(false);
    if (Campaign.Classes.IsValidIndex(RoleIndex))
        GetCharacterMovement()->MaxWalkSpeed = Campaign.Classes[RoleIndex].Speed*100;
}

void AFrontierPilot::UpdatePower(float Seconds, bool bPressed)
{
    // PilotSkill, HeavyPilot and CycloneLaser. Cooldown starts on activation, even if the kit changes.
    const auto& Kit = Campaign.Classes[RoleIndex];
    PowerCooldown = FMath::Max(0.f,PowerCooldown-Seconds);
    if (bPressed && PowerCooldown<=0 && PowerLeft<=0 && !PilotMotion.Dodging())
    {
        PowerLeft = Kit.Duration;
        PowerCooldown = Kit.Cooldown;
        FieldAnchor = Feet();
        if (RoleIndex==0 && Suit->GetChildActor()) Suit->GetChildActor()->SetActorHiddenInGame(true);
        if (RoleIndex==1) GetCharacterMovement()->MaxWalkSpeed = Kit.Speed*135;
        if (RoleIndex==3)
        {
            BuildDrone();
            for (auto& Item : Drone) Item->SetVisibility(true);
        }
        PlayCue(RoleIndex==4 ? TEXT("SpinUp") : TEXT("OrbCast"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_POWER class=%d duration=%.1f cooldown=%.1f"),RoleIndex,PowerLeft,PowerCooldown);
    }
    if (PowerLeft<=0) return;
    if (RoleIndex==2 && FVector::DistSquared(FieldAnchor,Feet()) <= 350.*350.)
        Life = FMath::Min(Kit.HP, Life + Kit.HP*.06f*FMath::Min(Seconds,PowerLeft));
    if (RoleIndex==3 && Drone.Num()==6)
    {
        const FVector Pivot(-48,105,142+14*FMath::Sin(GetWorld()->GetTimeSeconds()*4));
        for (int32 I=0; I<Drone.Num(); ++I)
            Drone[I]->SetRelativeLocation(Pivot + FVector(I==1 ? 22 : 0, I<2 ? 0 : I<4 ? -43 : 43, 0));
    }
    PowerLeft -= Seconds;
    if (PowerLeft<=0) ClearPower();
}
