#pragma once
#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "FrontierTraversal.h"

// Dynamic gates are separate actors, outside the terrain batch. Prevent a
// capsule landing on a closed leaf, including on the rounded rim of a jump.
namespace FrontierGate
{
    inline void Install(UStaticMeshComponent& Door)
    {
        constexpr double Height=FrontierTraversal::GuardHeight;
        const FVector Size=Door.GetComponentScale().GetAbs()*100.;
        auto* Guard=NewObject<UBoxComponent>(Door.GetOwner());
        Guard->ComponentTags.Add(TEXT("FrontierGateGuard"));
        Guard->SetCanEverAffectNavigation(false);
        Guard->SetGenerateOverlapEvents(false);
        Guard->SetupAttachment(&Door);
        Guard->SetAbsolute(false,false,true);
        Guard->SetRelativeLocation(FVector(0,0,50.+(Height*.5-FrontierTraversal::Overlap)*100./Size.Z));
        Guard->SetBoxExtent(FVector(Size.X,Size.Y,Height)*.5);
        Guard->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Guard->SetCollisionResponseToAllChannels(ECR_Ignore);
        Guard->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Guard->CanCharacterStepUpOn=ECB_No;
        Door.CanCharacterStepUpOn=ECB_No;
        Guard->RegisterComponent();
    }

    inline UBoxComponent* Limit(const UStaticMeshComponent& Door)
    {
        for (USceneComponent* Child:Door.GetAttachChildren())
            if (Child && Child->ComponentHasTag(TEXT("FrontierGateGuard"))) return Cast<UBoxComponent>(Child);
        return nullptr;
    }

    inline void Open(UStaticMeshComponent& Door,bool Opened)
    {
        Door.SetCollisionEnabled(Opened?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
        if (auto* Guard=Limit(Door))
            Guard->SetCollisionEnabled(Opened?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryOnly);
    }
}
