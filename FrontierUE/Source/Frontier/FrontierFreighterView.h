#pragma once
#include "FrontierRelief.h"
#include "CoreMinimal.h"
#include "FrontierFreighterAxle.h"
#include "FrontierFreighterBody.h"
#include "FrontierFreighterWheel.h"
#include "FrontierRigMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace FrontierFreighter
{
inline FVector Vec(FPoint P){return FVector(P.X,P.Y,P.Z);}

struct FFreightSink
{
    FrontierRigMesh::FBuilder Surface,Glass;
    const FPolygonGroupID Paint=Surface.Group,Front=Glass.Group;
    const FPolygonGroupID Strobe=Surface.Mesh.CreatePolygonGroup(),Rear=Glass.Mesh.CreatePolygonGroup();
    FFreightSink()
    {
        Surface.Attr.GetPolygonGroupMaterialSlotNames()[Strobe]=TEXT("Signal");
        Glass.Attr.GetPolygonGroupMaterialSlotNames()[Rear]=TEXT("Signal");
    }
    void Triangle(FPoint A,FPoint B,FPoint C,unsigned Color)
    {
        const bool Light=Color==0x00eeff || Color==0xff3300;
        auto& Builder=Light?Glass:Surface;
        Builder.Group=Light?(Color==0x00eeff?Front:Rear):(Color==0xffaa00?Strobe:Paint);
        const FVector N=Vec(Unit(Cross(B-A,C-A)));
        const uint32 Ink=Light||Color==0xffaa00?0xffffffu:Color;
        auto V=[&](FPoint P){return Builder.V(Vec(P),N,Ink);};
        const auto First=V(A),Second=V(B),Third=V(C);
        Builder.Face(First,Second,Third);
    }
};
struct FPartSink
{
    FrontierRigMesh::FBuilder Surface;
    void Triangle(FPoint A,FPoint B,FPoint C,unsigned Color)
    {
        const FVector N=Vec(Unit(Cross(B-A,C-A)));
        const auto First=Surface.V(Vec(A),N,Color);
        const auto Second=Surface.V(Vec(B),N,Color);
        const auto Third=Surface.V(Vec(C),N,Color);
        Surface.Face(First,Second,Third);
    }
};
inline UStaticMesh* BakePart(int Side,UMaterialInterface* Material)
{
    FPartSink Writer;
    TModel<FPartSink> Model{Writer};
    if(Side)Wheel(Model,Side);else Shaft(Model);
    Writer.Surface.FitEquipmentUVs();
    return Writer.Surface.Bake(Material);
}

// One set of rigid meshes per visible mission. The two sides of the truck
// share each wheel design across three axles. No materials are modified on
// other actors. A missing asset or failed bake leaves the original fallback.
struct FView
{
    TWeakObjectPtr<UStaticMeshComponent> Pieces[14];
    TWeakObjectPtr<UMaterialInstanceDynamic> Beacon;
    bool Installed=false;
    void Clear()
    {
        for(auto& Piece:Pieces)
        {
            if(auto* Component=Piece.Get())Component->DestroyComponent();
            Piece.Reset();
        }
        Beacon.Reset();
        Installed=false;
    }
    void Install(AActor& Owner)
    {
        Clear();
        if(!FApp::CanEverRender())return;
        auto* Metal=FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail")));
        auto* Lamp=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        if(!Metal||!Lamp)return;
        FFreightSink Writer;
        TModel<FFreightSink> Model{Writer};
        Body(Model);
        Writer.Surface.FitEquipmentUVs();
        auto* Shell=Writer.Surface.Bake(Metal,Lamp);
        auto* Glass=Writer.Glass.Bake(Lamp,Lamp);
        auto* Left=BakePart(-1,Metal);
        auto* Right=BakePart(1,Metal);
        auto* Rod=BakePart(0,Metal);
        if(!Shell||!Glass||!Left||!Right||!Rod)return;
        auto Signal=[&](FLinearColor Hue)
        {
            auto* Instance=UMaterialInstanceDynamic::Create(Lamp,&Owner);
            if(Instance)Instance->SetVectorParameterValue(TEXT("Color"),Hue);
            return Instance;
        };
        auto* Head=Signal(FLinearColor(.71f,1.52f,1.94f));
        auto* Tail=Signal(FLinearColor(1.9f,.055f,.012f));
        Beacon=Signal(FLinearColor(1.9f,.64f,.02f));
        if(!Head||!Tail||!Beacon.IsValid()){Clear();return;}
        for(int32 I=0;I<14;++I)
        {
            auto* Piece=NewObject<UStaticMeshComponent>(&Owner);
            Pieces[I]=Piece;
            Piece->SetMobility(EComponentMobility::Movable);
            if(!Piece->SetStaticMesh(I==0?Shell:I==13?Glass:I<4?Left:I<7?Right:Rod)){Clear();return;}
            Piece->SetMaterial(0,I==13?static_cast<UMaterialInterface*>(Head):Metal);
            if(I==0)Piece->SetMaterial(1,Beacon.Get());
            if(I==13)Piece->SetMaterial(1,Tail);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetGenerateOverlapEvents(false);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetCastShadow(I!=13);
            Piece->SetVisibility(false);
            Piece->RegisterComponent();
            if(!Piece->IsRegistered()){Clear();return;}
        }
        Installed=true;
    }
    void Present(const FDrive& Drive,double Depth,int Progress,double Time,bool Show)
    {
        if(!Installed)return;
        for(const auto& Piece:Pieces)
            if(!Piece.IsValid() || !Piece->IsRegistered() || !Piece->GetStaticMesh()){Clear();return;}
        if(!Show)
        {
            for(const auto& Piece:Pieces)if(Piece->IsVisible())Piece->SetVisibility(false);
            return;
        }
        const auto P=Drive.At(Depth);
        auto Place=[&](int32 Index,FPoint Position,FRotator Rot,double Scale=1.)
        {
            auto* Component=Pieces[Index].Get();
            Component->SetWorldTransform(FTransform(Rot,Vec(Position),FVector(Scale,1.,1.)));
            if(!Component->IsVisible())Component->SetVisibility(true);
        };
        for(int32 I=0;I<6;++I)
        {
            const auto& WheelPose=P.Hubs[I];
            Place(I+1,WheelPose.Center,FRotator(WheelPose.Spin,WheelPose.Heading,0.));
            const FLink Rod=Link(P,I);
            Place(I+7,Rod.Base,FRotator(Rod.Pitch,Rod.Yaw,0.),Rod.Length);
        }
        Place(0,P.Origin,FRotator(P.Pitch,P.Yaw,P.Roll));
        Place(13,P.Origin,FRotator(P.Pitch,P.Yaw,P.Roll));
        const bool Alert=(Progress==1||Progress==3);
        if(Beacon.IsValid())Beacon->SetVectorParameterValue(TEXT("Color"),Alert?
            FLinearColor(1.93f,.14f,.02f)*float(.63+.37*std::sin(Time*9.)):FLinearColor(.09f,1.25f,1.06f));
    }
};
}
