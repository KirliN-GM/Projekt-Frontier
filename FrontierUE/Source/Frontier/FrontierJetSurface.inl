#pragma once

#include "FrontierJet.inl"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace FrontierJetSurface
{
    // The engine ships this depth-tested, translucent unlit material with the
    // existing Windows and Android builds. Its SlateUI input samples RGBA.
    inline UMaterialInstanceDynamic* PlumeMaterial(UObject* Outer,UTexture2D* Atlas)
    {
        if (!Atlas) return nullptr;
        auto* Base=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
        if (!Base) return nullptr;
        auto* Instance=UMaterialInstanceDynamic::Create(Base,Outer);
        if (!Instance) return nullptr;
        Instance->SetTextureParameterValue(TEXT("SlateUI"),Atlas);
        Instance->SetVectorParameterValue(TEXT("BackColor"),FLinearColor::Transparent);
        Instance->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor::White);
        Instance->SetScalarParameterValue(TEXT("OpacityFromTexture"),1.f);
        return Instance;
    }

    inline UTexture2D* HeatAtlas()
    {
        static TWeakObjectPtr<UTexture2D> Entry;
        if(Entry.IsValid()) return Entry.Get();
        using namespace FrontierJet;
        // The two-sided shader can mirror U on the back of a face. Each
        // swatch spans the whole U axis, so it never samples a neighbour.
        TArray64<uint8> Bytes;
        Bytes.SetNumUninitialized(AtlasWidth*AtlasHeight*4);
        for(int32 Row=0;Row<AtlasHeight;++Row)
        for(int32 Col=0;Col<AtlasWidth;++Col)
        {
            const auto Shade=FrontierJet::Field(FrontierJet::EField(Row/Extent),2.*Col/(Extent-1)-1.,double(Row%Extent)/(Extent-1));
            auto* Pixel=Bytes.GetData()+4*(Row*AtlasWidth+Col);
            Pixel[0]=uint8(255.*Shade.B+.5); Pixel[1]=uint8(255.*Shade.G+.5);
            Pixel[2]=uint8(255.*Shade.R+.5); Pixel[3]=uint8(255.*Shade.A+.5);
        }
        auto* Atlas=UTexture2D::CreateTransient(AtlasWidth,AtlasHeight,PF_B8G8R8A8,NAME_None,Bytes);
        if(Atlas)
        {
            Atlas->SRGB=false;
            Atlas->Filter=TF_Bilinear;
            Atlas->AddressX=TA_Clamp;
            Atlas->AddressY=TA_Clamp;
            Atlas->UpdateResource();
            Entry=Atlas;
        }
        return Atlas;
    }

    struct FStream
    {
        FVector Start,Axis;
        double Radius,Length,Deck;
        int32 Index;
    };

    // Fixed indices, one section per ship. The camera-facing chords bow in
    // depth around the gimbal axis. The near side occludes the rear eddies
    // without painting opaque edges on the sky or on neighbouring engines.
    struct FColumns
    {
        using EField=FrontierJet::EField;
        FrontierJet::FProfile Profile=FrontierJet::Flight;
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TArray<FVector> Pts;
        TArray<FVector2D> UV;
        int32 Write=0;

        bool Stage(UProceduralMeshComponent* Item,FrontierJet::FProfile Detail)
        {
            auto* Heat=PlumeMaterial(Item,HeatAtlas());
            if(!Heat) return false;
            Profile=Detail;
            Mesh=Item;
            Heat->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor(4.65f,3.21f,2.48f,1.f));
            TArray<int32> Indices;
            const auto Grid=[&](int32 Rows,int32 Columns)
            {
                const int32 Begin=Pts.Num();
                Pts.AddZeroed(Rows*Columns);
                for(int32 Y=1;Y<Rows;++Y)
                for(int32 X=1;X<Columns;++X)
                {
                    const int32 A=Begin+(Y-1)*Columns+X-1, B=A+Columns;
                    Indices.Append({A,A+1,B+1,A,B+1,B});
                }
            };
            for(int32 J=0;J<4;++J)
            {
                // Three quads for pad, atmospheric glow and bell throat.
                for(int32 I=0;I<3;++I) Grid(2,2);
                for(int32 L=0;L<2+Profile.Threads;++L) Grid(Profile.Rows,L<2?Profile.Columns:2);
            }
            check(Pts.Num()==4*(Profile.Points()+12) && Indices.Num()==12*(Profile.Faces()+6));
            UV.Init(FVector2D::ZeroVector,Pts.Num());
            Item->SetVisibility(false);
            Item->SetMaterial(0,Heat);
            Item->CreateMeshSection(0,Pts,Indices,{},UV,{},{},false);
            if(!Item->IsRegistered()) Item->RegisterComponent();
            return true;
        }

        void Point(FVector Pos,EField Field,double U,double V)
        {
            using namespace FrontierJet;
            Pts[Write]=Pos;
            UV[Write++]=FVector2D((.5+U*(Extent-1))/AtlasWidth,(Extent*int(Field)+.5+V*(Extent-1))/AtlasHeight);
        }
        void Quad(EField Field,const FVector& C,const FVector& R,const FVector& U)
        {
            Point(C-R-U,Field,0,0); Point(C+R-U,Field,1,0);
            Point(C-R+U,Field,0,1); Point(C+R+U,Field,1,1);
        }

        void Flow(const FStream& S,const FVector& Eye,double Time,double Floor)
        {
            const FVector Axis=S.Axis, Start=S.Start;
            const double R=S.Radius, Reach=FMath::Min(S.Deck,S.Length);
            if(R<=0. || Reach<=.01)
            {
                for(int32 K=Profile.Points()+12;K>0;--K) Pts[Write++]=Start;
                return;
            }
            const double Ratio=S.Length/S.Deck;
            const double Impact=FMath::SmoothStep(.67,1.43,Ratio);
            const FVector Forward=(Start-Eye).GetSafeNormal();
            FVector Across=FVector::CrossProduct(Axis,Forward);
            if(!Across.Normalize())
            {
                FVector Other;
                Axis.FindBestAxisVectors(Across,Other);
            }
            const FVector Facing=FVector::CrossProduct(Axis,Across);
            const FVector Along=FVector::CrossProduct(Forward,Across);
            const double Spot=R*4.25*FMath::SmoothStep(.29,1.10,Ratio);
            Quad(EField::Foot,Spot>0?Start+Axis*S.Deck:Start,FVector(Spot,0,0),FVector(0,-Spot,0));
            Quad(EField::Haze,Start+Axis*(Reach*.33),Across*(R*2.75),Along*(Reach*.66+R*.93));
            Quad(EField::Throat,Start+Axis*.23,Across*(R*1.08),Facing*(R*1.08));
            for(int32 L=0;L<2+Profile.Threads;++L)
            {
                const int32 N=L<2?Profile.Columns:2;
                const EField Tile=L==0?EField::Mixing:L==1?EField::Column:EField::Thread;
                for(int32 Y=0;Y<Profile.Rows;++Y)
                {
                    const double T=double(Y)/(Profile.Rows-1);
                    const auto Row=FrontierJet::Slice(Time,S.Index,L,T,Impact);
                    for(int32 X=0;X<N;++X)
                    {
                        const double U=double(X)/(N-1), W=2.*U-1.;
                        const double Bow=Row.Curve*(1.-W*W);
                        FVector Pos=Start+Axis*(Reach*Row.Distance)+Across*((Row.Across+Row.Width*W)*R)+
                            Facing*((Row.Depth+Bow*Row.Width)*R);
                        Pos.Z=FMath::Max(Floor,Pos.Z);
                        Point(Pos,Tile,U,Row.Along);
                    }
                }
            }
        }

        void Pose(TArray<FStream,TInlineAllocator<4>>& Streams,const FVector& Eye,double Time,double Floor)
        {
            auto* Item=Mesh.Get();
            if(!Item) return;
            const bool Active=Streams.Num()==4;
            if(Active!=Item->IsVisible()) Item->SetVisibility(Active);
            if(!Active) return;
            Streams.Sort([&Eye](const FStream& A,const FStream& B)
            {
                return (A.Start-Eye).SizeSquared()>(B.Start-Eye).SizeSquared();
            });
            Write=0;
            for(const auto& S:Streams) Flow(S,Eye,Time,Floor);
            check(Write==Pts.Num());
            Item->UpdateMeshSection(0,Pts,{},UV,{},{});
        }
    };
}
