#pragma once
#include "Engine/Texture2D.h"
#include "FrontierMobile.h"
#include "FrontierKestrel.inl"
#include "FrontierJet.inl"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace FrontierFlight
{
    // Both the jet mesh and the deck footprint use the movable turbine pivots.
    inline void JetMount(const FCourse& P,int32 J,FVector& At,FVector& Ray)
    {
        const int32 Sign=J%2?1:-1;
        if (J>=2)
        {
            At=FVector(64,Sign*219,70.2);
            Ray=FVector::DownVector;
            return;
        }
        const FQuat Tilt=FRotator(P.Hover()*90,0,0).Quaternion();
        At=FVector(-214,0,202.5)+Tilt.RotateVector(FVector(-136.7,Sign*235,0));
        Ray=Tilt.RotateVector(-FVector::ForwardVector);
    }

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

    // Generate each map-independent texture once. The materials hold the
    // strong references. No textures are allocated or uploaded per frame.
    inline UTexture2D* PlumeAtlas(bool Flare)
    {
        static TWeakObjectPtr<UTexture2D> Cache[2];
        auto& Entry=Cache[Flare?1:0];
        if (Entry.IsValid()) return Entry.Get();
        constexpr int32 Tile=64;
        const int32 SideLen=Flare?Tile:Tile*8;
        TArray64<uint8> Bytes;
        Bytes.SetNumUninitialized(SideLen*SideLen*4);
        for (int32 Pattern=0;Pattern<(Flare?1:4);++Pattern)
        for (int32 Y=0;Y<Tile;++Y)
        for (int32 X=0;X<Tile;++X)
        {
            const float U=(X+.5f)*2/Tile-1.f,V=(Y+.5f)*2/Tile-1.f;
            const float R2=U*U+V*V;
            float Density=0.f;
            uint8 Light=255;
            if (Flare)
                Density=FMath::Exp(-5.2f*R2)*(1.f-Ease(.55f,.96f,R2))*1.003f;
            else if (R2<.96f)
            {
                const FVector2D Q(U*2.35+Pattern*31.2+3.1,V*2.35-Pattern*17.3-2.7);
                const float Noise=FMath::PerlinNoise2D(Q)+.54f*FMath::PerlinNoise2D(Q*2.13)+
                    .26f*FMath::PerlinNoise2D(Q*4.29)+.12f*FMath::PerlinNoise2D(Q*8.15);
                const float Rim=1.f-Ease(.05f,.96f,R2);
                Density=Rim*FMath::Clamp(.63f+.76f*Noise-.20f*R2,.04f,1.f);
                Light=uint8(FMath::Clamp(192.f+44.f*V+67.f*Noise,95.f,255.f));
            }
            // Four turbulent masks, each with sixteen opacity steps. Each
            // sprite selects one tile so the whole dust field is one section.
            for (int32 Level=0;Level<(Flare?1:16);++Level)
            {
                const int32 Cell=Pattern*16+Level;
                uint8* Pixel=Bytes.GetData()+4*(X+Tile*(Cell%8)+SideLen*(Y+Tile*(Cell/8)));
                Pixel[0]=Light; Pixel[1]=Light; Pixel[2]=Light;
                Pixel[3]=uint8(255.f*FMath::Min(1.f,Density)*(Flare?1.f:(Level+1)/16.f));
            }
        }
        auto* Image=UTexture2D::CreateTransient(SideLen,SideLen,PF_B8G8R8A8,NAME_None,Bytes);
        if (Image)
        {
            Image->SRGB=false;
            Image->Filter=TF_Bilinear;
            Image->AddressX=TA_Clamp;
            Image->AddressY=TA_Clamp;
            Image->UpdateResource();
            Entry=Image;
        }
        return Image;
    }

    inline UMaterialInstanceDynamic* MakeFlare(UObject* Outer)
    {
        return PlumeMaterial(Outer,PlumeAtlas(true));
    }

    struct FDownwash
    {
        struct FPuff
        {
            FVector Source,Heading;
            float Start,Life,Strength,Distance,Lift,Size,Spin;
            int32 Mask;
        };
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TArray<FVector> Pts;
        TArray<FVector2D> UV;
        TArray<FPuff> Puffs;
        FVector Origin=FVector::ZeroVector;
        int32 MapId=0,Peak=0,DeparturePeak=0,DuringWalk=0;
        float Opacity=0.f,Step=0.f,NextTime=0.f;
        FRandomStream Stream;

        static uint32 Mineral(int32 Map)
        {
            switch (Map)
            {
                case 2: return 0xFFD098; // fine desert sand
                case 6: case 12: case 15: return 0xD6EEFF; // spindrift
                case 7: case 11: case 13: case 16: return 0xF5AE72; // iron oxide
                case 4: case 5: return 0xDED0AA;
                case 9: case 10: case 14: return 0xB6A3CC;
                default: return 0xC4CAD3; // metallic deck
            }
        }
        template<class Factory>
        void Stage(AFrontierPilot& Pilot,int32 Map,bool Indoor,const FVector& Ground,Factory Create)
        {
            auto* Surface=PlumeMaterial(&Pilot,PlumeAtlas(false));
            if (!Surface)
            {
                UE_LOG(LogTemp,Warning,TEXT("FRONTIER_DOWNWASH material unavailable"));
                return;
            }
            const bool Mobile=FrontierMobile::Enabled();
            Origin=Ground;
            MapId=Map;
            Stream.Initialize(7831+Map*131);
            Opacity=(Mobile?1.f:.74f)*(Indoor?.75f:1.f);
            Step=Mobile?1.f/12.f:1.f/20.f;
            NextTime=1.01f;
            // 4 nozzles, 1.54 seconds maximum residence time and two
            // thin rolling sheets per footprint, with headroom for 15 Hz.
            const int32 Capacity=Mobile?92:148;
            Puffs.Reserve(Capacity);
            Pts.Init(FVector::ZeroVector,Capacity*4);
            UV.Init(FVector2D::ZeroVector,Capacity*4);
            TArray<int32> Indices;
            Indices.Reserve(6*Capacity);
            for (int32 I=0;I<Pts.Num();I+=4)
                Indices.Append({I,I+1,I+2,I,I+2,I+3});
            Surface->SetVectorParameterValue(TEXT("TintColorAndOpacity"),SurfaceColor(Mineral(Map)));
            UProceduralMeshComponent* Sheet=Create();
            Sheet->SetMaterial(0,Surface);
            Sheet->CreateMeshSection(0,Pts,Indices,{},UV,{},{},false);
            Sheet->SetVisibility(false);
            Sheet->RegisterComponent();
            Mesh=Sheet;
        }
        static float Footprint(const FCourse& State,const FTransform& Local,int32 J,float Time,FVector& Point)
        {
            const float Thrust=State.Thrust*(J>=2?State.Hover():1.f);
            if (Thrust<.025f) return 0.f;
            FVector At,Ray;
            JetMount(State,J,At,Ray);
            At=Local.TransformPosition(At);
            Ray=Local.TransformVectorNoScale(Ray);
            if (Ray.Z>=-.48 || At.Z<=2.) return 0.f;
            const double Gap=(At.Z-2.)/-Ray.Z;
            Point=At+Ray*Gap;
            const float Jet=Thrust*Ease(.48f,.94f,float(-Ray.Z))*float(FrontierJet::Pressure(Time,J));
            return Jet*(1.f-Ease(115.f,630.f,float(Gap)))*(1.f-Ease(750.f,960.f,float(Point.Size2D())));
        }
        // Emit on the flight clock, independently of display refresh. Once
        // released, the dust stays in pad coordinates as the ship climbs.
        void Emit(float Time,bool Pickup)
        {
            const FCourse State=Sample(MapId,Pickup,Time);
            const FTransform Local(FRotator(State.Pitch,State.Yaw,State.Roll),
                FVector(State.Forward,State.Right,State.Height)*100.);
            for (int32 J=0;J<4;++J)
            {
                FVector Point;
                const float Power=Footprint(State,Local,J,Time,Point);
                if (Power<.08f) continue;
                // A bias away from the hull, plus cross-flow and a curling
                // shear layer. Rear nozzles may also blow backwards.
                const float Angle=(J%2?1.f:-1.f)*(J>=2?1.04f:2.08f)+float(Stream.FRandRange(-1.7f,1.7f));
                const FVector Heading=Local.TransformVectorNoScale(FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)).GetSafeNormal2D();
                // The wider footprint of a jet at approach height shears a
                // larger layer of fines before it stalls close to the deck.
                const float Fan=1.f+.25f*Ease(.08f,1.48f,State.Height);
                const float Range=float(Stream.FRandRange(310.f,650.f))*(.48f+.52f*Power);
                const float Rise=float(Stream.FRandRange(58.f,162.f))*(.56f+.44f*Power)*Fan;
                const float Width=float(Stream.FRandRange(118.f,198.f))*Fan;
                Puffs.Add({Point,Heading,Time,float(Stream.FRandRange(.93f,1.54f)),Power*Fan,Range,Rise,Width,
                    float(Stream.FRandRange(-1.5f,1.5f)),Stream.RandRange(0,3)});
            }
        }
        void Quad(int32& Next,const FVector& At,const FVector& R,const FVector& Up,int32 Mask,float Weight)
        {
            const int32 Level=FMath::Min(16,FMath::RoundToInt(Weight*Opacity*16.f));
            if (Level<=0 || Next+4>Pts.Num()) return;
            const int32 Tile=Mask*16+Level-1;
            const FVector2D Base((Tile%8)*.125,(Tile/8)*.125);
            Pts[Next]=At-R-Up; UV[Next++]=Base;
            Pts[Next]=At+R-Up; UV[Next++]=Base+FVector2D(.125,0);
            Pts[Next]=At+R+Up; UV[Next++]=Base+FVector2D(.125,.125);
            Pts[Next]=At-R+Up; UV[Next++]=Base+FVector2D(0,.125);
        }
        void Pose(const FCourse& State,const FTransform& Craft,float Time,bool Pickup)
        {
            auto* Sheet=Mesh.Get();
            if (!Sheet) return;
            while (NextTime<=Time)
            {
                Emit(NextTime,Pickup);
                NextTime+=Step;
                if (NextTime>3.46f && NextTime<Sealed) NextTime=Sealed+.11f;
            }
            int32 Next=0;
            FTransform Local=Craft;
            Local.AddToTranslation(-Origin);
            // Thin radial streaks on the landing pad fill the bases of the
            // larger billows. Orient their front faces upwards.
            for (int32 J=0;J<4;++J)
            {
                FVector Point;
                const float Power=Footprint(State,Local,J,Time,Point);
                if (Power<=.04f) continue;
                for (int32 K=0;K<2;++K)
                {
                    const float Phase=FMath::Frac(Time*2.7f+J*.37f+K*.5f);
                    const FVector X=FVector(1,0,0).RotateAngleAxis(J*89.+K*113.+Time*73.,FVector::UpVector);
                    const float Radius=(56.f+Phase*210.f)*(.54f+.46f*Power);
                    Quad(Next,Point,X*Radius,FVector::CrossProduct(X,FVector::UpVector)*Radius,
                        (J+K)%4,Power*FMath::Sin(Phase*PI));
                }
            }
            const auto Shot=FrontierKestrel::Frame(MapId,Pickup,Time,State);
            const FVector Eye(Shot.Eye.X,Shot.Eye.Y,Shot.Eye.Z);
            const FVector Forward=(FVector(Shot.Target.X,Shot.Target.Y,Shot.Target.Z)-Eye).GetSafeNormal();
            const FVector Right=FVector::CrossProduct(FVector::UpVector,Forward).GetSafeNormal();
            const FVector Up=FVector::CrossProduct(Forward,Right);
            // Thin only the foreground eddies crossing the passenger when
            // the hatch opens. Preserve the two banks on either side.
            const FVector WalkRay=FVector(100.*State.Walker,0,100.*Floor(State.Walker)+98.)-Eye;
            const float HeroDepth=float(WalkRay.Dot(Forward));
            const float HeroSlope=float(WalkRay.Dot(Right))/FMath::Max(1.f,HeroDepth);
            const float Doorway=Pickup?1.f-Ease(Sealed,Sealed+.44f,Time):Ease(2.94f,Landing,Time);
            // Fill static indices in back-to-front order to avoid flashes
            // where the travelling edge of the cloud passes another eddy.
            Puffs.RemoveAll([Time](const FPuff& Puff){return Time>=Puff.Start+Puff.Life;});
            struct FCard { FVector Centre,R,U; float Depth,Alpha; int32 Pattern; };
            TArray<FCard,TInlineAllocator<148>> Cards;
            for (const auto& Puff:Puffs)
            {
                const float Age=(Time-Puff.Start)/Puff.Life;
                const float Grow=Age*(2.f-Age);
                const float Roll=Puff.Spin*Age;
                const FVector Cross=FVector::CrossProduct(FVector::UpVector,Puff.Heading);
                const FVector Drift=Puff.Heading*(Puff.Distance*Grow)+Cross*(FMath::Sin(Roll*4.f)*59.f*Age);
                const float Radius=Puff.Size*(.28f+.94f*Grow);
                const float Rise=Radius*(.38f+.42f*Grow);
                const FVector At=Puff.Source+Drift+FVector(0,0,10.+Puff.Lift*Grow);
                const float Depth=float((At-Eye).Dot(Forward));
                const float NearFade=Ease(160.f,420.f,Depth);
                const float Spread=Ease(0.f,.11f,Age)*(1.f-Ease(.25f,.99f,Age));
                const float Offset=FMath::Abs(float((At-Eye).Dot(Right))-Depth*HeroSlope);
                const float Aisle=1.f-.90f*Doorway*Ease(0.f,140.f,HeroDepth-Depth)*
                    (1.f-Ease(Radius*.35f,Radius+54.f,Offset));
                const float Alpha=Puff.Strength*Spread*NearFade*Aisle;
                if (Alpha<.03f) continue;
                const double C=FMath::Cos(Roll),S=FMath::Sin(Roll);
                Cards.Add({At,(Right*C+Up*S)*Radius,(Up*C-Right*S)*Rise,Depth,Alpha,Puff.Mask});
            }
            Cards.Sort([](const FCard& A,const FCard& B){return A.Depth>B.Depth;});
            for (const auto& Card:Cards)
                Quad(Next,Card.Centre,Card.R,Card.U,Card.Pattern,Card.Alpha);
            if (Sheet->IsVisible()!=(Next>0)) Sheet->SetVisibility(Next>0);
            if (!Next) return;
            if (Time<Sealed) Peak=FMath::Max(Peak,Next/4);
            else if (Pickup) DeparturePeak=FMath::Max(DeparturePeak,Next/4);
            if (Time>4.96f && Time<Sealed) DuringWalk=FMath::Max(DuringWalk,Next/4);
            for (int32 I=Next;I<Pts.Num();++I) Pts[I]=Pts[0];
            Sheet->UpdateMeshSection(0,Pts,{},UV,{},{});
        }
        void Remove()
        {
            // The shuttle owns the mesh and disposes it on completion or skip.
            if (Mesh.IsValid())
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_DOWNWASH map=%d peak=%d limit=%d cleared_walk=%d departure=%d"),
                    MapId,Peak,Pts.Num()/4,int32(DuringWalk==0),DeparturePeak);
            Mesh.Reset();
            Puffs.Reset();
        }
    };
}
