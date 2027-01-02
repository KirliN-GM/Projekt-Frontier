#pragma once
#include "FrontierRelief.h"
#include "FrontierMissions.h"

#include "FrontierMissionProps.h"
#include "FrontierMobile.h"
#include "FrontierRigMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace FrontierMissionProps
{
    // Reuse the game's transient rigid-mesh path. One lit material slot and
    // one luminous slot. Only mission transitions allocate or bake a mesh.
    struct FEquipmentSink
    {
        using FPoint=FrontierHabitat::Point;
        FrontierRigMesh::FBuilder Builder;
        FPolygonGroupID Shell,Signal;
        FEquipmentSink() : Shell(Builder.Group),Signal(Builder.Mesh.CreatePolygonGroup())
        {
            Builder.Attr.GetPolygonGroupMaterialSlotNames()[Signal]=TEXT("Signal");
        }

        void Surface(FPoint A,FPoint B,FPoint C,FPoint D,uint32 Paint,bool bQuad)
        {
            const bool bLight=Paint==FrontierHabitat::Bulb;
            Builder.Group=bLight?Signal:Shell;
            const auto Axis=FrontierHabitat::Unit(FrontierHabitat::Cross(B-A,C-A));
            const FVector Normal(Axis.x,Axis.y,Axis.z);
            const PanelFrame Grain(Axis);
            const auto Vertex=[&](FPoint P)
            {
                const auto Id=Builder.V(FVector(P.x*100.,P.y*100.,P.z*100.),Normal,bLight?0xffffffu:Paint);
                Builder.Attr.GetVertexInstanceTangents()[Id]=FVector3f(float(Grain.u.x),float(Grain.u.y),float(Grain.u.z));
                Builder.Attr.GetVertexInstanceUVs()[Id]=FVector2f(float(Grain.U(P)),float(Grain.V(P)));
                return Id;
            };
            const auto First=Vertex(A),Second=Vertex(B),Third=Vertex(C);
            Builder.Face(First,Second,Third);
            if(bQuad)Builder.Face(First,Third,Vertex(D));
        }
        void quad(FPoint A,FPoint B,FPoint C,FPoint D,uint32 Paint){Surface(A,B,C,D,Paint,true);}
        void tri(FPoint A,FPoint B,FPoint C,uint32 Paint){Surface(A,B,C,C,Paint,false);}
    };

    inline void Install(UStaticMeshComponent& Component,int32 Level,Kind ModelKind,bool bSecondary)
    {
        if(!FApp::CanEverRender()||!FrontierMissions::Playable(Level)||ModelKind==K::Empty)return;
        auto* Metal=FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail")));
        auto* Lamp=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        if(!Metal||!Lamp)return;
        FEquipmentSink Writer;
        const bool bFine=FrontierMobile::ArtDetail();
        Model(Writer,Level,ModelKind,bSecondary,bFine);
        auto* Mesh=Writer.Builder.Bake(Metal,Lamp);
        if(!Mesh)return;
        auto* Emission=UMaterialInstanceDynamic::Create(Lamp,&Component);
        if(!Emission)return;
        const bool bDestructible=ModelKind==K::Jammer||ModelKind==K::Press;
        const FLinearColor Hue=bSecondary?FLinearColor(1.95f,.79f,.046f):
            bDestructible?FLinearColor(1.94f,.139f,.024f):FLinearColor(.055f,1.42f,1.13f);
        Emission->SetVectorParameterValue(TEXT("Color"),Hue);
        Component.SetStaticMesh(Mesh);
        Component.SetMaterial(0,Metal);
        Component.SetMaterial(1,Emission);
        Component.SetWorldScale3D(FVector::OneVector);
        Component.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component.SetGenerateOverlapEvents(false);
        Component.SetCanEverAffectNavigation(false);
        Component.SetCastShadow(bFine && ModelKind!=K::Pin);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_EQUIPMENT map=%d side=%d model=%d triangles=%d"),
            Level,int32(bSecondary),int32(ModelKind),Writer.Builder.Mesh.Triangles().Num());
    }
}
