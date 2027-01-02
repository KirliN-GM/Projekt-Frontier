#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "MeshUVChannelInfo.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace FrontierRigMesh
{
    // Batch the solid shapes by joint. Only rigid transforms change after construction.
    struct FBuilder
    {
        FMeshDescription Mesh;
        FStaticMeshAttributes Attr;
        FPolygonGroupID Group;
        FVector Pivot;
        double Scale;

        explicit FBuilder(FVector InPivot = FVector::ZeroVector, double InScale = 1.) : Attr(Mesh), Pivot(InPivot), Scale(InScale)
        {
            Attr.Register();
            Attr.GetVertexInstanceUVs().SetNumChannels(1);
            Group = Mesh.CreatePolygonGroup();
            Attr.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Armor");
        }

        FVertexInstanceID V(const FVector& At, const FVector& Normal, uint32 Paint)
        {
            const FVertexID Point = Mesh.CreateVertex();
            Attr.GetVertexPositions()[Point] = FVector3f((At-Pivot)*Scale);
            const FVertexInstanceID Id = Mesh.CreateVertexInstance(Point);
            FVector Tangent, Bitangent;
            Normal.FindBestAxisVectors(Tangent,Bitangent);
            Attr.GetVertexInstanceNormals()[Id] = FVector3f(Normal);
            Attr.GetVertexInstanceTangents()[Id] = FVector3f(Tangent);
            Attr.GetVertexInstanceBinormalSigns()[Id] = 1.f;
            Attr.GetVertexInstanceUVs()[Id] = FVector2f(float(At.X),float(At.Y));
            const FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(Paint>>16),uint8(Paint>>8),uint8(Paint),255));
            Attr.GetVertexInstanceColors()[Id] = FVector4f(C.R,C.G,C.B,1.f);
            return Id;
        }

        void Face(FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C)
        {
            // UE triangles wind clockwise when viewed from the outside.
            const FVertexInstanceID IDs[] = { A,C,B };
            Mesh.CreateTriangle(Group,IDs);
        }

        void Box(FVector Center, FVector Size, uint32 Paint, FRotator Rotation = FRotator::ZeroRotator)
        {
            const FQuat Q = Rotation.Quaternion();
            const FVector X = Q.GetAxisX()*(Size.X*.5);
            const FVector Y = Q.GetAxisY()*(Size.Y*.5);
            const FVector Z = Q.GetAxisZ()*(Size.Z*.5);
            auto Panel = [&](FVector Axis, FVector U, FVector W)
            {
                const FVector O = Center+Axis, N = Axis.GetSafeNormal();
                const auto A = V(O-U-W,N,Paint), B = V(O+U-W,N,Paint);
                const auto C = V(O+U+W,N,Paint), D = V(O-U+W,N,Paint);
                Face(A,B,C);
                Face(A,C,D);
            };
            Panel(X,Y,Z); Panel(-X,Z,Y);
            Panel(Y,Z,X); Panel(-Y,X,Z);
            Panel(Z,X,Y); Panel(-Z,Y,X);
        }

        void Tube(FVector A, FVector B, double R0, double R1, uint32 Paint, int32 Sides=8)
        {
            const double Length = FVector::Dist(A,B);
            const FVector Axis = (B-A)/Length;
            const FVector U = FVector::CrossProduct(Axis,FMath::Abs(Axis.Z)>.93 ? FVector::RightVector : FVector::UpVector).GetSafeNormal();
            const FVector W = FVector::CrossProduct(Axis,U);
            const auto Bottom = V(A,-Axis,Paint), Top = V(B,Axis,Paint);
            FVertexInstanceID Ring[32][4];
            check(Sides>=3 && Sides<=32);
            for (int32 I=0; I<Sides; ++I)
            {
                const double Angle = I*2.0*PI/Sides;
                const FVector R = U*FMath::Cos(Angle)+W*FMath::Sin(Angle);
                const FVector N = (R*Length+Axis*(R0-R1)).GetSafeNormal();
                Ring[I][0] = V(A+R*R0,N,Paint);
                Ring[I][1] = V(B+R*R1,N,Paint);
                Ring[I][2] = V(A+R*R0,-Axis,Paint);
                Ring[I][3] = V(B+R*R1,Axis,Paint);
            }
            for (int32 I=0; I<Sides; ++I)
            {
                const auto& L = Ring[I];
                const auto& R = Ring[(I+1)%Sides];
                Face(L[0],R[0],R[1]); Face(L[0],R[1],L[1]);
                Face(Bottom,R[2],L[2]); Face(Top,L[3],R[3]);
            }
        }


        // Directional brushed metal follows the local part through reloads and rotations.
        void FitEquipmentUVs()
        {
            auto UV=Attr.GetVertexInstanceUVs();
            const auto Positions=Attr.GetVertexPositions();
            const auto Normals=Attr.GetVertexInstanceNormals();
            auto Tangents=Attr.GetVertexInstanceTangents();
            auto Signs=Attr.GetVertexInstanceBinormalSigns();
            const FVector3f AxisU(1,.43f,0),AxisV(0,-.73f,1);
            // V() stores (At-Pivot)*Scale. Project in assembled centimetres
            // so splitting a rotor or magazine cannot offset its brushed grain.
            const FVector3f Origin(Pivot*Scale);
            for (const FVertexInstanceID Id:Mesh.VertexInstances().GetElementIDs())
            {
                const auto P=Positions[Mesh.GetVertexInstanceVertex(Id)]+Origin;
                UV[Id]=FVector2f((P.X+.43f*P.Y)/37.f,(P.Z-.73f*P.Y)/37.f);
                // Lay the signed normal-map basis on the same local projection as
                // the brushed grain. Retain the original basis at a singularity.
                const FVector3f N=Normals[Id];
                FVector3f T=FVector3f::CrossProduct(AxisV,N);
                if(T.Normalize())
                {
                    if(FVector3f::DotProduct(T,AxisU)<0.f) T=-T;
                    Tangents[Id]=T;
                    Signs[Id]=FVector3f::DotProduct(FVector3f::CrossProduct(N,T),AxisV)<0.f?-1.f:1.f;
                }
            }
        }

        // Cooked builds cannot ask the editor to compute streaming metadata for
        // transient meshes. Measure local centimetres per UV before the fast build
        // discards the CPU geometry. Equipment can have separate atlas/detail UVs.
        FMeshUVChannelInfo StreamingUVs()
        {
            const auto UV=Attr.GetVertexInstanceUVs();
            const auto Points=Attr.GetVertexPositions();
            const int32 Channels=FMath::Min(int32(UV.GetNumChannels()),int32(MAX_TEXCOORDS));
            double Surface[MAX_TEXCOORDS]{}, Mapped[MAX_TEXCOORDS]{};
            for (const FTriangleID Triangle:Mesh.Triangles().GetElementIDs())
            {
                const auto Vtx=Mesh.GetTriangleVertexInstances(Triangle);
                const auto A=Points[Mesh.GetVertexInstanceVertex(Vtx[0])];
                const auto B=Points[Mesh.GetVertexInstanceVertex(Vtx[1])];
                const auto C=Points[Mesh.GetVertexInstanceVertex(Vtx[2])];
                const double Area=FVector3f::CrossProduct(B-A,C-A).Size();
                if (Area<=SMALL_NUMBER) continue;
                for (int32 I=0;I<Channels;++I)
                {
                    const auto P=UV.Get(Vtx[0],I);
                    const auto U=UV.Get(Vtx[1],I)-P, W=UV.Get(Vtx[2],I)-P;
                    const double Footprint=FMath::Abs(U.X*W.Y-U.Y*W.X);
                    if (Footprint<=SMALL_NUMBER) continue;
                    Surface[I]+=Area;
                    Mapped[I]+=Footprint;
                }
            }
            FMeshUVChannelInfo Info(0.f);
            for (int32 I=0;I<Channels;++I)
                Info.LocalUVDensities[I]=Mapped[I]>0. ? float(FMath::Sqrt(Surface[I]/Mapped[I])) : 1.f;
            return Info;
        }

        UStaticMesh* Bake(UMaterialInterface* Material, UMaterialInterface* Signal=nullptr)
        {
            if (!Material || Mesh.Triangles().Num()==0) return nullptr;
            auto* Shape = NewObject<UStaticMesh>(GetTransientPackage(),NAME_None,RF_Transient);
            FStaticMaterial Slot(Material,TEXT("Armor"));
            Slot.UVChannelData=StreamingUVs();
            Shape->GetStaticMaterials().Add(MoveTemp(Slot));
            if(Signal)
            {
                FStaticMaterial Lens(Signal,TEXT("Signal"));
                Lens.UVChannelData=Shape->GetStaticMaterials()[0].UVChannelData;
                Shape->GetStaticMaterials().Add(MoveTemp(Lens));
            }
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild = true;
            Params.bCommitMeshDescription = false;
            Params.bMarkPackageDirty = false;
            return Shape->BuildFromMeshDescriptions({&Mesh},Params) ? Shape : nullptr;
        }
    };
}
