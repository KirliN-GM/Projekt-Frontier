#pragma once
#include "FrontierJetSurface.inl"

namespace FrontierFlight
{
    struct FJetView
    {
        FrontierJetSurface::FColumns Jets;
        void Stage(UProceduralMeshComponent* Item)
        {
            const auto Profile=FrontierMobile::ArtDetail()?FrontierJet::Flight:FrontierJet::Handheld;
            if(!Jets.Stage(Item,Profile))
            {
                UE_LOG(LogTemp,Warning,TEXT("FRONTIER_EXHAUST heat material unavailable"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_EXHAUST nozzles=4 triangles=%d fields=%d threads=%d batches=1"),
                4*(Profile.Faces()+6),int32(FrontierJet::EField::Count),Profile.Threads);
        }

        void Pose(const FCourse& P,const FTransform& Craft,const FVector& Ground,const FVector& Eye,float Time)
        {
            TArray<FrontierJetSurface::FStream,TInlineAllocator<4>> Streams;
            if(P.Thrust>.02f)
            for(int32 J=0;J<4;++J)
            {
                const bool Front=J>=2;
                const float Power=P.Thrust*(Front?P.Hover():1.f);
                FVector At,Ray;
                JetMount(P,J,At,Ray);
                const FVector Start=Craft.TransformPosition(At)-Ground;
                const FVector Axis=Craft.TransformVectorNoScale(Ray);
                const double Pressure=FrontierJet::Pressure(Time,J);
                const double Length=(Front?242.:493.-195.*P.Hover())*Power*Pressure;
                const double Deck=Axis.Z<-.04?FMath::Max(1.,(Start.Z-3.)/-Axis.Z):1.e6;
                const double Radius=(Front?32.:43.)*FMath::Sqrt(Power)*(.79+.21*Pressure);
                Streams.Add({Start,Axis,Power>.02f?Radius:0.,Length,Deck,J});
            }
            Jets.Pose(Streams,Eye,Time,2.);
        }
    };
}
