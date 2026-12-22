#pragma once

#include "CoreMinimal.h"

class AActor;
class AFrontierPilot;
class UPoseableMeshComponent;
class UStaticMeshComponent;

namespace FrontierRig
{
    // Match Unity FrontierRig, not Interchange's depth-first index ordering.
    enum EJoint
    {
        Pelvis, Spine, Head,
        ThighL, KneeL, AnkleL, ShoulderL, ElbowL, WristL, CoatL, HemL,
        ThighR, KneeR, AnkleR, ShoulderR, ElbowR, WristR, CoatR, HemR,
        Gun, Rotor, Count
    };
    constexpr int32 SideStride = ThighR-ThighL;
    constexpr int32 Bones = Gun;
    constexpr int32 Parents[Bones] = {
        -1,Pelvis,Spine, Pelvis,ThighL,KneeL,Spine,ShoulderL,ElbowL,Pelvis,CoatL,
        Pelvis,ThighR,KneeR,Spine,ShoulderR,ElbowR,Pelvis,CoatR
    };
    struct FLayer
    {
        TWeakObjectPtr<UStaticMeshComponent> Piece;
        int32 Joint;
    };
}

struct FFrontierRig
{
    void Build(AFrontierPilot& Pilot);
    void SetView(AFrontierPilot& Pilot) const;
    void Apply(AFrontierPilot& Pilot, const FTransform* Pose) const;

    TWeakObjectPtr<AActor> Model;
    TWeakObjectPtr<UPoseableMeshComponent> Skin;
    int32 BoneIndex[FrontierRig::Bones]{};
    TArray<FrontierRig::FLayer> Layers;
    FString Appearance;
    bool bReplacement = false;
    bool bOptical = false;
    bool bSegmented = false;
    float FootOffset[2]{};
    FVector Muzzle = FVector::ZeroVector;
};
