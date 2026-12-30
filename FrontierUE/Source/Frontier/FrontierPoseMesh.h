#pragma once
#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "FrontierPoseMesh.generated.h"

struct FFrontierPoseFrame;

// A single material, immutable UVs and indices for the lifetime of a detail level.
// There is no physics body. Combat uses its own authoritative shapes.
UCLASS(Transient)
class UFrontierPoseMesh final : public UMeshComponent
{
    GENERATED_BODY()
public:
    int64 Pose(const TArray<FVector3f>& Position,const TArray<FVector3f>& Normal,
               const TArray<FColor>& Color,const TArray<FVector2D>& UV,
               const TArray<int32>& Indices,bool Rebuild);
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    virtual int32 GetNumMaterials() const override { return 1; }
private:
    TSharedPtr<const FFrontierPoseFrame,ESPMode::ThreadSafe> Current;
    TArray<FVector2f> Coordinates;
    TArray<uint32> Triangles;
    FBoxSphereBounds LocalBox=FBoxSphereBounds(ForceInit);
};
