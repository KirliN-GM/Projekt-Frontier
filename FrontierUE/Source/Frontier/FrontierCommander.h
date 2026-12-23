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
    void RecoilFrom(const FVector& Shot,float Damage,bool Plated,bool Broken);
    void Hide(float Seconds=0.f);

private:
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Pieces;
    FVector Previous = FVector::ZeroVector, Blow=FVector::ZeroVector;
    float Force=0, HitAge=1, Collapse=-1;
    TArray<FTransform> Down;
    float Clock = 0, Cycle = 0, Stride = 0, Recoil = 0, LastHealth = 0, Flinch = 0;
    int32 LastAttack = 0;
    double Heading = 180;
    bool bVisible = false;
};
