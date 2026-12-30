#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;
class UTexture2D;

namespace FrontierRuinsFX
{
    // Linear RGBA. Each tile spans U=0..1 and a quarter of V, top to bottom:
    // neutral smoke, flame, white spark, white glow. Alpha is zero at edges.
    UTexture2D* Atlas();
}

struct FFrontierRuinFire
{
    void Create(AActor& Site,int32 Level);
    void Update(const FVector& Eye,float Seconds,int32 Quality);

private:
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TArray<FVector> Sources,Points;
    TArray<FVector2D> UV;
    double Time=0.,Next=0.;
    bool bOpen=false;
};
