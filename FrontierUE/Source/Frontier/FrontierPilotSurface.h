#pragma once
#include "FrontierRelief.h"

#include "FrontierRigMesh.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontierPilotSurface
{
    inline UMaterialInterface* Alloy()
    {
        return FrontierRelief::Select(TEXT("Alloy"),LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Frontier/Surfaces/M_OperatorAlloy.M_OperatorAlloy")));
    }

    // The four original skins each have an authored atlas and matching UVs.
    // Keep them and bind the secondary detail layer to their skinned surface.
    inline bool Dress(UPoseableMeshComponent& Body, int32 Role)
    {
        static constexpr const TCHAR* Textures[]={
            TEXT("/Game/Frontier/Textures/ScoutViews.ScoutViews"),
            TEXT("/Game/Frontier/Textures/assault.assault"),
            TEXT("/Game/Frontier/Textures/medic.medic"),
            TEXT("/Game/Frontier/Textures/tech.tech")};
        constexpr float Gain[]={1.25f,1.55f,1.24f,1.24f};
        if(Role<0 || Role>=int32(UE_ARRAY_COUNT(Textures))) return false;
        auto* Base=LoadObject<UTexture2D>(nullptr,Textures[Role]);
        auto* Parent=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Frontier/Surfaces/M_OperatorTextile.M_OperatorTextile"));
        if(!Base || !Parent) return false;
        auto* Instance=UMaterialInstanceDynamic::Create(Parent,&Body);
        if(!Instance) return false;
        Instance->SetTextureParameterValue(TEXT("SuitAlbedo"),Base);
        Instance->SetScalarParameterValue(TEXT("SuitGain"),Gain[Role]);
        Body.SetMaterial(0,Instance);
        return true;
    }

    // Alpha carries the coating class (opaque shader). Do this before the
    // per-plate contact shadows darken the artist's original vertex colours.
    inline float Finish(const FVector4f& C)
    {
        const float Bright=FMath::Max3(C.X,C.Y,C.Z);
        const float Dark=FMath::Min3(C.X,C.Y,C.Z);
        if(Bright<.031f) return .10f; // joint seals
        if(Bright<.062f && C.Z-C.X<.024f) return .17f; // fabrics
        if(Bright>.55f && Dark<.04f) return .49f; // marking paint
        if(Bright>.135f && Bright-Dark<.125f) return .93f; // exposed steel
        if(Bright>.23f && C.X>C.Y*1.35f && C.Y>C.Z*1.8f) return .75f;
        return .60f;
    }

    inline void FinishMesh(FrontierRigMesh::FBuilder& B)
    {
        auto Colors=B.Attr.GetVertexInstanceColors();
        auto Tangents=B.Attr.GetVertexInstanceTangents();
        auto Signs=B.Attr.GetVertexInstanceBinormalSigns();
        auto UV=B.Attr.GetVertexInstanceUVs();
        const auto Normals=B.Attr.GetVertexInstanceNormals();
        const auto Positions=B.Attr.GetVertexPositions();
        // A continuous local projection avoids jumping across the atlas on
        // rounded panels. Tangents must follow it even when the arm rotates.
        const FVector3f U(1.f,.67f,0.f), V(0.f,-.81f,1.f);
        for(const auto Id:B.Mesh.VertexInstances().GetElementIDs())
        {
            const FVector3f P=Positions[B.Mesh.GetVertexInstanceVertex(Id)];
            const FVector3f N=Normals[Id];
            FVector3f T=FVector3f::CrossProduct(V,N);
            if(T.Normalize())
            {
                if(FVector3f::DotProduct(T,U)<0.f) T=-T;
                Tangents[Id]=T;
                Signs[Id]=FVector3f::DotProduct(FVector3f::CrossProduct(N,T),V)<0.f ? -1.f : 1.f;
            }
            UV[Id]=FVector2f(FVector3f::DotProduct(P,U),FVector3f::DotProduct(P,V))/51.f;
            auto C=Colors[Id];
            C.W=Finish(C);
            Colors[Id]=C;
        }
    }
}
