#pragma once

#include "CoreMinimal.h"

class AFrontierPilot;
class AActor;
class UProceduralMeshComponent;
class UDirectionalLightComponent;

namespace FrontierArenas
{
    constexpr int32 Count=30;
    constexpr float FloorZ=6000.f;
    constexpr int32 WeatherCount=6;

    // Arena space is in cm. Long axis X, +/- 2500. Short axis Y, +/- 1500.
    // Flags, sites, spawns and paths use feet. Barrel returns its shot centre.
    struct FLayout
    {
        void Build(int32 Id);
        FVector Spawn(int32 Team,int32 Slot) const;
        FVector Point(int32 Index) const;
        FVector Flag(int32 Team) const;
        FVector Barrel(int32 Index) const;
        bool Clear(FVector From,FVector To) const;
        FVector Move(FVector Feet,FVector Delta) const;
        FVector Waypoint(FVector Feet,FVector Goal) const;
        FString Name(bool English) const;
        FString WeatherName(bool English) const;

        static constexpr int32 Cells=25*15;
        enum EKind : uint8 { Deck, Wall, Platform };
        int32 Number=1,Weather=0;
        struct FBlock
        {
            FVector Min,Max;
            bool Raised=false,AlongY=false;
            double Ladder=0.;
        };
        TArray<FBlock> Blocks;
        TArray<FVector> Supply;
        TArray<uint8> Kind;
        TArray<int16> Paths;
    };

    // Transient visuals. Clear before changing levels or starting another game.
    struct FScene
    {
        void Create(AFrontierPilot& P,const FLayout& Layout);
        void Tick(float Time,uint8 ExplodedBarrelMask);
        void Clear();
    private:
        TWeakObjectPtr<AActor> Stage;
        TWeakObjectPtr<UProceduralMeshComponent> Flecks;
        TWeakObjectPtr<UProceduralMeshComponent> Drums[4];
        struct FOriginalLight
        {
            TWeakObjectPtr<UDirectionalLightComponent> Light;
            FLinearColor Tint;
            float Power;
        };
        TArray<FOriginalLight> Original;
        TArray<FVector2D> UV;
        TArray<FVector> Rain;
        int32 Climate=0;
        uint8 LastMask=0;
        float Updated=-1.f;
    };
}
