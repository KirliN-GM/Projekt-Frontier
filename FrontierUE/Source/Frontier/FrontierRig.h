#pragma once

#include "CoreMinimal.h"
#include "FrontierPivot.h"

class AActor;
class AFrontierPilot;
class UPoseableMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UTexture;
struct FFrontierAvatarPreview;
struct FFrontierRagdollState;
struct FFrontierGait;

namespace FrontierRig
{
    UStaticMesh* InspectionMesh(const FString& Id,int32 Kind,int32 Grade,int32 Livery,int32 Stars);
    // Match Unity FrontierRig, not Interchange's depth-first index ordering.
    enum EJoint
    {
        Pelvis, Spine, Head,
        ThighL, KneeL, AnkleL, ShoulderL, ElbowL, WristL, CoatL, HemL,
        ThighR, KneeR, AnkleR, ShoulderR, ElbowR, WristR, CoatR, HemR,
        Gun, Rotor, Magazine, Spent, Sleeve, TriggerPalm, TriggerCuff,
        FingerIndex, FingerMiddle, FingerRing, FingerLittle, FingerThumb,
        TipIndex, TipMiddle, TipRing, TipLittle, FingerTrigger, Count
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
    void SolveChain(FTransform* Pose,int32 Key,FVector Root,FVector End,FVector Pole,FVector A,FVector B,FQuat Extremity);
    void Articulate(FTransform* Pose,const FTransform& Palm,double Release,double TriggerPressure,
        bool Folding,bool TriggerHand);
}

struct FFrontierRig
{
    static UClass* ModelClass(int32 Role);
    void Build(AFrontierPilot& Pilot);
    void SetView(AFrontierPilot& Pilot) const;
    UTexture* Preview(AFrontierPilot& Pilot,int32 Role,float YawDegrees);
    void ClosePreview();
    void Solve(AFrontierPilot& Pilot,const FFrontierGait& Gait,float Seconds,double Clock,
        float Tuck,float Elevation,float Barrel,float ReloadTime,bool FirstPerson,bool Portrait);

    TWeakObjectPtr<AActor> Model;
    TWeakObjectPtr<UPoseableMeshComponent> Skin;
    int32 BoneIndex[FrontierRig::Bones]{};
    TArray<FrontierRig::FLayer> Layers;
    TMap<FName,TWeakObjectPtr<UStaticMeshComponent>> Pieces;
    FString Appearance;
    bool bReplacement = false;
    bool bCompanion = false;
    double StudioOffset = 0.;
    bool bOptical = false;
    bool bSegmented = false;
    bool bTailored = false;
    mutable int8 LastVisibility = -1;
    int32 ClassId = INDEX_NONE;
    int32 FeedShape = 0;
    bool bFoldingTips = false;
    bool bDropActive = false;
    bool bDropEyes = false;
    FTransform DroppedAt = FTransform::Identity;
    FVector DropVelocity = FVector::ZeroVector;
    double Balance = 0., IdleTime = 0., IdleBlend = 0.;
    FVector BarrelTip = FVector::ZeroVector;
    float FootOffset[2]{};
    FVector FixedFoot[2]{};
    FVector FootNormal[2]={FVector::UpVector,FVector::UpVector};
    bool Planted[2]{};
    FVector Muzzle = FVector::ZeroVector;
#if WITH_DEV_AUTOMATION_TESTS
    void VerifyDeath(AFrontierPilot& Pilot);
#endif
private:
    friend class AFrontierPilot;
    friend class AFrontierHUD;
    TSharedPtr<FFrontierAvatarPreview> Studio;
    TSharedPtr<FFrontierRagdollState> Death;
    FFrontierPivot TurnInPlace;
    FVector LastVelocity=FVector::ZeroVector;
    void DeathPose(AFrontierPilot& Pilot,const FTransform* Animated);
    void EndDeath(AFrontierPilot& Pilot);
    void BindModel(AFrontierPilot& Pilot,AActor& Owner,int32 Role,const FVector& Socket);
    void Apply(const FTransform* Pose,bool Portrait,bool FirstPerson) const;
    void ShowModel(bool BodyVisible,bool GunVisible) const;
};
