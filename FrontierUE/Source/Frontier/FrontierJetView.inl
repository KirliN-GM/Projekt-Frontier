#pragma once

namespace FrontierFlight
{
    // Both meshes are local to the pad, even when the craft is in flight.
    // The four exhausts share one draw. Only the positions, normals and
    // temperature colours change. No objects are spawned on subsequent frames.
    struct FJetView
    {
        TWeakObjectPtr<UProceduralMeshComponent> Fire,Halo;
        FShuttleGeometry Body;
        TArray<FVector> Glow;
        bool Heated=false;

        template<class Factory>
        void Stage(AFrontierPilot& Pilot,UMaterialInterface* Armor,Factory Create)
        {
            auto* Light=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/MapOne/M_Dock.M_Dock"));
            Heated=Light!=nullptr;
            auto* Jet=Create();
            Fire=Jet;
            static_assert(FrontierKestrel::JetSides==FrontierJet::Sides(0));
            const int32 CountPoints=4*FrontierJet::Vertices;
            Body.P.Reserve(CountPoints);
            Body.N.Reserve(CountPoints);
            Body.Colors.Reserve(CountPoints);
            Body.I.Reserve(12*FrontierJet::Triangles);
            // Topology is generated on round, forward-pointing templates.
            // Jet rotation and moving tongues do not change this ordering.
            for(int32 J=0;J<4;++J)
            for(int32 L=0;L<FrontierJet::Streams;++L)
            for(int32 R=0;R<FrontierJet::Rings(L);++R)
            {
                const int32 Sides=FrontierJet::Sides(L);
                for(int32 K=0;K<Sides;++K)
                {
                    const double A=FrontierLanding::Turn*K/Sides;
                    const FVector N(0,FMath::Cos(A),FMath::Sin(A));
                    Body.P.Add(N+FVector(R,0,0));
                    Body.N.Add(N);
                    Body.Colors.Add(FColor::White);
                }
                if(R) FrontierKestrel::JoinJetRing(Body,Body.P.Num(),Sides);
            }
            TArray<FVector2D> UV;
            UV.Init(FVector2D(.5,.5),CountPoints);
            Jet->SetVisibility(false);
            Jet->SetMaterial(0,Light?Light:Armor);
            Jet->CreateMeshSection(0,Body.P,Body.I,Body.N,UV,Body.Colors,{},false);
            Jet->RegisterComponent();
            if(auto* Tint=MakeFlare(&Pilot))
            {
                Tint->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor(3.35f,.83f,.112f,.49f));
                auto* H=Create();
                Halo=H;
                H->SetVisibility(false);
                H->SetMaterial(0,Tint);
                TArray<int32> Indices;
                UV.Reset();
                Glow.Init(FVector::ZeroVector,32);
                for(int32 I=0;I<32;I+=4)
                {
                    UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
                    Indices.Append({I,I+1,I+2,I,I+2,I+3});
                }
                H->CreateMeshSection(0,Glow,Indices,{},UV,{},{},false);
                H->RegisterComponent();
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_EXHAUST nozzles=4 triangles=%d glow=%d heated=%d"),
                Body.I.Num()/3,int32(Halo.IsValid()),int32(Heated));
        }

        void Flare(int32 I,const FVector& C,const FVector& R,const FVector& U)
        {
            Glow[I]=C-R-U; Glow[I+1]=C+R-U;
            Glow[I+2]=C+R+U; Glow[I+3]=C-R+U;
        }

        void Pose(const FCourse& P,const FTransform& Craft,const FVector& Ground,const FVector& Eye,float Time)
        {
            auto* Jet=Fire.Get();
            auto* Bloom=Halo.Get();
            if(!Jet) return;
            const bool Active=P.Thrust>.02f;
            if(Jet->IsVisible()!=Active) Jet->SetVisibility(Active);
            if(Bloom && Bloom->IsVisible()!=Active) Bloom->SetVisibility(Active);
            if(!Active) return;
            int32 Next=0;
            for(int32 J=0;J<4;++J)
            {
                const bool Front=J>=2;
                const float Power=P.Thrust*(Front?P.Hover():1.f);
                FVector At,Ray;
                JetMount(P,J,At,Ray);
                const FVector Start=Craft.TransformPosition(At)-Ground;
                const FVector Axis=Craft.TransformVectorNoScale(Ray);
                const FQuat Rotation=Craft.GetRotation()*Ray.Rotation().Quaternion();
                if(Power<=.02f)
                {
                    // Collapse triangles at the actual nozzle during stow.
                    for(int32 I=0;I<FrontierJet::Vertices;++I) Body.P[Next++]=Start;
                    if(Bloom) for(int32 I=0;I<8;++I) Glow[8*J+I]=Start;
                    continue;
                }
                const double Pressure=FrontierJet::Pressure(Time,J);
                const double Length=(Front?222.:454.-183.*P.Hover())*Power*Pressure;
                const double Deck=Axis.Z<-.04?FMath::Max(1.,(Start.Z-3.)/-Axis.Z):1.e6;
                const double Reach=FMath::Min(Deck,Length);
                const double Impact=FMath::SmoothStep(.70,1.48,Length/Deck);
                const double Radius=(Front?30.:40.)*FMath::Sqrt(Power)*(.79+.21*Pressure);
                const auto Write=[&](FrontierJet::V Local,bool Core,double Temperature,double Ripple)
                {
                    FVector Position=Start+Rotation.RotateVector(FVector(Local.X,Local.Y,Local.Z));
                    Position.Z=FMath::Max(Position.Z,2.);
                    Body.P[Next]=Position;
                    Body.N[Next]=Rotation.RotateVector(FVector(.17,Local.Y/Radius,Local.Z/Radius).GetSafeNormal());
                    const float Heat=FMath::Clamp(float(Temperature+.054*Ripple),0.f,1.f);
                    const float Intensity=(Core?1.f:.89f)*(.56f+.44f*Power);
                    const float Red=FMath::Min(1.f,.21f+Heat*2.52f);
                    const float Green=.012f+.98f*Heat*Heat;
                    const float Blue=.012f+.91f*Heat*Heat*Heat*Heat*Heat;
                    FColor Color=(FLinearColor(Red,Green,Blue)*Intensity).ToFColor(false);
                    Color.A=uint8(176.f+79.f*Heat);
                    Body.Colors[Next++]=Color;
                };
                FrontierJet::Flow(Write,Time,J,Reach,Radius,Impact);
                if(Bloom)
                {
                    // Incandescent envelope and the diffuse light footprint
                    // under a downward jet. Both fade with actual thrust.
                    const FVector Centre=Start+Axis*(Reach*.28);
                    const FVector F=(Centre-Eye).GetSafeNormal();
                    const FVector Across=FVector::CrossProduct(Axis,F).GetSafeNormal(SMALL_NUMBER,FVector::RightVector);
                    const FVector Tall=FVector::CrossProduct(F,Across);
                    Flare(8*J,Centre,Across*(Radius*2.43),Tall*(Reach*.74+Radius*.98));
                    const double Width=Radius*4.25*FMath::SmoothStep(.29,1.10,Length/Deck);
                    const FVector DeckSpot=Width>0?Start+Axis*Deck:Start;
                    Flare(8*J+4,DeckSpot,FVector(Width,0,0),FVector(0,-Width,0));
                }
            }
            check(Next==Body.P.Num());
            Jet->UpdateMeshSection(0,Body.P,Body.N,{},Body.Colors,{});
            if(Bloom) Bloom->UpdateMeshSection(0,Glow,{},{},{},{});
        }
    };
}
