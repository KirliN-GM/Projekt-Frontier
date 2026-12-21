#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
struct FFrontierDuel;

// All pieces are registered with the owning actor, but are positioned independently of its capsule.
struct FFrontierCommander
{
    void Build(AActor& Owner, UStaticMesh* Cube, UMaterialInterface* Surface);
    void Update(const FVector& Feet, const FVector& Facing, const FFrontierDuel& Duel, float Seconds = 0.f);
    void Hide();

private:
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Pieces;
    FVector Previous = FVector::ZeroVector;
    float Clock = 0, Cycle = 0, Stride = 0, Recoil = 0, LastHealth = 0, Flinch = 0;
    int32 LastAttack = 0;
    double Heading = 180;
    bool bVisible = false;
};
