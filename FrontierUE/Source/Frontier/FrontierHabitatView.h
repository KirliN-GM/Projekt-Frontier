#pragma once
#include "FrontierRelief.h"
#include "FrontierMissions.h"

#include "CoreMinimal.h"
#include "FrontierColony.h"
#include "FrontierHabitat.h"
#include "FrontierRuins.h"
#include "FrontierMobile.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"

namespace FrontierHabitat
{
    inline FLinearColor Tint(Tone Code)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(Code>>16),uint8(Code>>8),uint8(Code),255));
    }

    // Use identical tangent frames and metric UVs on the survey and on new
    // parts. Project each plane in its own frame, including vertical faces.
    inline void FinishVertex(FProcMeshVertex& V,const FVector& U,const FVector& W,
                             Tone Code,int32 Level,bool bAlloy)
    {
        if (bAlloy && FrontierMissions::Voyage(Level))
        {
            // Stable projection per panel, in centimetres. Use a frame matching the normal map.
            const FVector N=V.Normal;
            const FVector Right=FMath::Abs(N.Z)>.91?FVector(0,1,0):FVector(0,0,1);
            const FVector S=(Right^N).GetSafeNormal();
            const FVector T=N^S;
            V.UV0=FVector2D((V.Position|S),(V.Position|T))/246.;
            V.Tangent=FProcMeshTangent(S,false);
            V.Color=Tint(Code).ToFColor(false);
            V.Color.A=FMath::Abs(N.Z)>.91?96:169;
            return;
        }
        const Surface Coat=Finish(Level,V.Normal.Z,Code);
        V.Tangent=FProcMeshTangent(U,false);
        V.Color=Tint(bAlloy?Shade(Code,Coat.gain):Code).ToFColor(false);
        if(bAlloy)
        {
            V.Color.A=Coat.alloy;
            V.UV0=FVector2D(FVector::DotProduct(V.Position,U),FVector::DotProduct(V.Position,W))*Coat.scale;
        }
    }

    inline UMaterialInterface* Coating(UMaterialInterface* Basic,int32 Level=0)
    {
        if(auto* Relief=FrontierRelief::Select(FrontierRelief::Climate(Level)))return Relief;
        if(FrontierMissions::Voyage(Level))
            return LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Voyage.M_Voyage"));
        // The station shader reads the material code in vertex alpha on both renderers.
        // Never weather operator gear with world coordinates, it follows the skeleton.
        if(auto* Station=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_StationWear.M_StationWear")))
            return Station;
        if(FrontierMobile::Enabled())return Basic;
        auto* Metal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_OperatorAlloy.M_OperatorAlloy"));
        return Metal?Metal:Basic;
    }

    struct FLayer
    {
        int32 Level;
        bool bAlloy;
        FProcMeshSection Sections[2];

        FLayer(int32 InLevel,bool bMetal) : Level(InLevel),bAlloy(bMetal) {}

        void Face(Point A,Point B,Point C,Point D,Tone Code,bool bQuad)
        {
            FProcMeshSection& Section=Sections[Code==Bulb?1:0];
            const uint32 First=uint32(Section.ProcVertexBuffer.Num());
            const Point N=Unit(Cross(B-A,C-A));
            const FVector Normal(N.x,N.y,N.z);
            FVector U,W;
            Normal.FindBestAxisVectors(U,W);
            const auto Add=[&](Point P)
            {
                auto& V=Section.ProcVertexBuffer.AddDefaulted_GetRef();
                V.Position=FVector(P.x*100.,P.y*100.,P.z*100.);
                V.Normal=Normal;
                FinishVertex(V,U,W,Code==Bulb?0xffffffu:Code,Level,bAlloy&&Code!=Bulb);
                Section.SectionLocalBox+=V.Position;
            };
            Add(A);Add(B);Add(C);
            // Studio uses an outward cross product, UE rasterizes clockwise.
            Section.ProcIndexBuffer.Add(First);
            Section.ProcIndexBuffer.Add(First+2);
            Section.ProcIndexBuffer.Add(First+1);
            if(bQuad)
            {
                Add(D);
                Section.ProcIndexBuffer.Add(First);
                Section.ProcIndexBuffer.Add(First+3);
                Section.ProcIndexBuffer.Add(First+2);
            }
        }
        void quad(Point A,Point B,Point C,Point D,Tone Code){Face(A,B,C,D,Code,true);}
        void tri(Point A,Point B,Point C,Tone Code){Face(A,B,C,C,Code,false);}
    };

    // Blocks movement and low sight lines even in server / NullRHI worlds.
    // No guard above these boxes, so pilots can jump onto and over them.
    inline void InstallShields(AActor& Site,int32 Level)
    {
        int32 Count=0;
        for(const auto& Entry:Shields)
        {
            if(Entry.level!=Level)continue;
            const Point P=Entry.Centre(),S=Entry.Span();
            auto* Obstacle=NewObject<UBoxComponent>(&Site,NAME_None,RF_Transient);
            Obstacle->SetupAttachment(Site.GetRootComponent());
            Obstacle->SetRelativeLocation(FVector(P.x*100.,P.y*100.,P.z*100.));
            Obstacle->InitBoxExtent(FVector(S.x*50.,S.y*50.,S.z*50.));
            Obstacle->SetCanEverAffectNavigation(false);
            Obstacle->SetGenerateOverlapEvents(false);
            Obstacle->SetCollisionProfileName(TEXT("BlockAll"));
            Obstacle->SetHiddenInGame(true);
            Obstacle->RegisterComponent();
            ++Count;
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TACTICAL map=%d barriers=%d"),Level,Count);
        int32 Ruins=0,Fires=0,Hulls=0;
        for(const auto& Entry:FrontierRuins::Sites)
        {
            if(Entry.level!=Level)continue;
            ++Ruins;
            if(Entry.kind==FrontierRuins::Type::Rover)++Fires;
            FrontierRuins::Hulls(Entry,[&](Point P,Point S,double Yaw)
            {
                auto* Remnant=NewObject<UBoxComponent>(&Site,NAME_None,RF_Transient);
                Remnant->SetupAttachment(Site.GetRootComponent());
                Remnant->SetRelativeLocationAndRotation(FVector(P.x*100.,P.y*100.,P.z*100.),FRotator(0,Yaw,0));
                Remnant->InitBoxExtent(FVector(S.x*50.,S.y*50.,S.z*50.));
                Remnant->SetCanEverAffectNavigation(false);
                Remnant->SetGenerateOverlapEvents(false);
                Remnant->SetCollisionProfileName(TEXT("BlockAll"));
                Remnant->SetHiddenInGame(true);
                Remnant->RegisterComponent();
                ++Hulls;
            });
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_RUINS map=%d sites=%d fires=%d solids=%d"),Level,Ruins,Fires,Hulls);
    }

    // Two render batches per district. All decoration is non-colliding.
    inline void Build(AActor& Site,int32 Level,int32 Count,const TArray<FTransform>& Solids)
    {
        if(!FrontierMissions::Playable(Level))return;
        if(!FApp::CanEverRender())
        {
            InstallShields(Site,Level);
            return;
        }
        auto* Basic=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail"));
        auto* Light=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        if(!Basic||!Light)return;
        auto* FinishMaterial=Coating(Basic,Level);
        auto* Signal=UMaterialInstanceDynamic::Create(Light,&Site);
        if(!Signal)return;
        const bool bDetail=FrontierMobile::ArtDetail();
        Signal->SetVectorParameterValue(TEXT("Color"),Tint(Scheme[Level-1].lamp)*(Level==14?1.12f:.87f));
        const auto Sample=[Level](double Forward)
        {
            const FVector Axis=FFrontierColony::Route(Level,Forward);
            return Bed{Axis.Y*.01,Axis.Z*.01};
        };
        int32 Triangles=0,Parts=0;
        for(int32 I=0;I<Count;++I)
        {
            FLayer Sink(Level,FinishMaterial!=Basic);
            Studio<FLayer> Art(Sink,Level,bDetail);
            if(FrontierMissions::Voyage(Level))
            {
                for(const auto& Shield:Shields)
                    if(Shield.level==Level && Shield.district==I) Art.Shelter(Shield);
            }
            else Art.District(I,Count,Sample);
            FrontierRuins::Build(Sink,Level,I,bDetail);
            if(!FrontierMissions::Voyage(Level)) for(const FTransform& Frame:Solids)
            {
                const FVector At=Frame.GetLocation();
                if(FFrontierColony::Sector(Level,At.X)!=I)continue;
                const FVector Span=Frame.GetScale3D();
                Art.Cover({{At.X*.01,At.Y*.01,At.Z*.01},{Span.X,Span.Y,Span.Z},Frame.Rotator().Yaw,false},I);
            }
            if(Sink.Sections[0].ProcVertexBuffer.IsEmpty())continue;
            auto* Component=NewObject<UProceduralMeshComponent>(&Site,NAME_None,RF_Transient);
            Component->SetupAttachment(Site.GetRootComponent());
            Component->SetCanEverAffectNavigation(false);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetCastShadow(bDetail);
            Component->SetCullDistance(bDetail?20500.f:7700.f);
            for(int32 J=0;J<2;++J)
            {
                FProcMeshSection& Section=Sink.Sections[J];
                if(Section.ProcIndexBuffer.IsEmpty())continue;
                Triangles+=Section.ProcIndexBuffer.Num()/3;
                Component->SetMaterial(J,J?Signal:FinishMaterial);
                Component->SetProcMeshSection(J,Section);
            }
            Component->RegisterComponent();
            ++Parts;
        }
        // Never install an invisible barrier when visual assets failed to load.
        const int32 Expected=FrontierMissions::Voyage(Level)?Count-1:Count;
        if(Parts==Expected)InstallShields(Site,Level);
        else UE_LOG(LogTemp,Error,TEXT("FRONTIER_HABITAT incomplete map=%d parts=%d expected=%d"),Level,Parts,Expected);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_HABITAT map=%d sectors=%d triangles=%d detail=%d alloy=%d"),
            Level,Parts,Triangles,int32(bDetail),int32(FinishMaterial!=Basic));
    }
}
