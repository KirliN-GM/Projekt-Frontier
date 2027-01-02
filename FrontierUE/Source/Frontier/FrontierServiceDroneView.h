#pragma once
#include "FrontierServiceDrone.h"
#include "FrontierRelief.h"
#include "FrontierRigMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace FrontierServiceDrone
{
constexpr int Parts=3;
struct FDroneSink
{
    FrontierRigMesh::FBuilder Builder;
    const FPolygonGroupID Plating=Builder.Group;
    FPolygonGroupID Optics=Builder.Group;

    explicit FDroneSink(bool HasOptics)
    {
        if(HasOptics)
        {
            Optics=Builder.Mesh.CreatePolygonGroup();
            Builder.Attr.GetPolygonGroupMaterialSlotNames()[Optics]=TEXT("Signal");
        }
    }

    void Triangle(Point A,Point B,Point C,unsigned Paint)
    {
        Builder.Group=Paint==Lamp?Optics:Plating;
        const auto Direction=FrontierFreighter::Unit(FrontierFreighter::Cross(B-A,C-A));
        const FVector Normal(Direction.X,Direction.Y,Direction.Z);
        const auto Vertex=[&](Point P)
        {
            return Builder.V(FVector(P.X,P.Y,P.Z),Normal,Paint==Lamp?0xFFFFFFu:Paint);
        };
        const auto First=Vertex(A),Second=Vertex(B),Third=Vertex(C);
        Builder.Face(First,Second,Third);
    }
};

// The pilot owns the three components. Local ships use the capsule's transform,
// linked ships are given the same interpolated world transform as their pilot.
inline bool Install(AActor& Pilot,USceneComponent* Parent,UStaticMeshComponent* (&Result)[Parts])
{
    if(!FApp::CanEverRender())return false;
    auto* Plate=FrontierRelief::Select(TEXT("Receiver"),
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_FieldPlate.M_FieldPlate")));
    auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    if(!Plate || !Signal)return false;
    auto* Optic=UMaterialInstanceDynamic::Create(Signal,&Pilot);
    if(!Optic)return false;
    Optic->SetVectorParameterValue(TEXT("Color"),FLinearColor(.07f,1.56f,2.4f));
    UStaticMesh* Rigid[Parts]{};
    for(int I=0;I<Parts;++I)
    {
        FDroneSink Sink(I==0);
        if(I==0)Frame(Sink);else Impeller(Sink,I==1?-1:1);
        Sink.Builder.FitEquipmentUVs();
        Rigid[I]=Sink.Builder.Bake(Plate,I==0?Signal:nullptr);
        if(!Rigid[I])return false;
    }

    for(int I=0;I<Parts;++I)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(&Pilot,NAME_None,RF_Transient);
        Result[I]=Piece;
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetVisibility(false);
        Piece->SetCastShadow(I==0);
        if(Parent)Piece->SetupAttachment(Parent);
        if(Piece->SetStaticMesh(Rigid[I]))
        {
            Piece->SetMaterial(0,Plate);
            if(!I)Piece->SetMaterial(1,Optic);
            Piece->RegisterComponent();
            if(Piece->IsRegistered())continue;
        }
        for(int J=0;J<=I;++J){ Result[J]->DestroyComponent();Result[J]=nullptr; }
        return false;
    }
    return true;
}

inline void Pose(UStaticMeshComponent& Piece,int Index,const FVector& Pivot,double Yaw,double Seconds)
{
    const FQuat Bank=FRotator(-3.2+2.3*FMath::Sin(2.94*Seconds),Yaw,3.8*FMath::Sin(3.21*Seconds)).Quaternion();
    const int Side=Index==0?0:Index==1?-1:1;
    const FVector Origin=Pivot+Bank.RotateVector(FVector(0,Offset*Side,0));
    const FQuat Facing=Bank*FRotator(0,Spin(Side,Seconds),0).Quaternion();
    if(Piece.GetAttachParent())Piece.SetRelativeLocationAndRotation(Origin,Facing);
    else Piece.SetWorldLocationAndRotation(Origin,Facing);
    if(!Piece.IsVisible())Piece.SetVisibility(true);
}
}
