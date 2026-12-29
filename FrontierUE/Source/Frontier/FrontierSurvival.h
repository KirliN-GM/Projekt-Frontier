#pragma once
#include "CoreMinimal.h"

class AFrontierPilot;
class UInstancedStaticMeshComponent;
class UStaticMesh;

// Run-local state. The map only supplies scenery and collision, never campaign progress.
struct FFrontierSurvival
{
    static constexpr int32 WavesPerStage=3,PoolSize=18;
    static constexpr int32 Width=27,Height=25,Cells=Width*Height;
    static constexpr double Step=80.;
    static FVector Centre() { return FVector(2600,0,0); }
    static constexpr float ButtonX=136.f,ButtonY=134.f,ButtonHalf=123.f,ButtonHeight=32.f;
    static int32 ResultChoice(float X,float Y)
    {
        if (FMath::Abs(Y-ButtonY)>ButtonHeight || FMath::Abs(FMath::Abs(X)-ButtonX)>ButtonHalf) return 0;
        return X<0 ? 1:2;
    }
    bool Active=false,SavePending=false;
    int32 Round=0,Spawned=0,Kills=0,WaveKills=0,Paid=0,Slot=0,Portal=0;
    float Countdown=3.f,SpawnDelay=0,Age=0,RetryIn=0;
    FString GrantedItem;
    TWeakObjectPtr<UInstancedStaticMeshComponent> Rifts;
    void InstallLightCurtain(AFrontierPilot& Pilot,UStaticMesh* Box);
    float LastRibbon=-1;
    struct FArrival { FVector At=FVector::ZeroVector;float Time=-1; };
    FArrival Sparks[4];
    void AnimateRifts();
    int32 Stage() const { return 1+Round/WavesPerStage; }
    int32 Wave() const { return 1+Round%WavesPerStage; }
    int32 Total() const { return 12+3*Round; }
    int32 Alive() const { return Spawned-WaveKills; }
    int32 Left() const { return Total()-WaveKills; }
    int32 Limit() const { return FMath::Min(PoolSize,10+Round); }
    float Strength() const { return 1.f+.083f*Round; }

    // One static clearance mask and one shared reverse flood per target cell.
    // No per-enemy path searches, no hidden navmesh dependency on cooked Android maps.
    TArray<int32> Portals;
    int32 Goal=INDEX_NONE;
    int32 Next[Cells]={};
    bool Open[Cells]={};
    static FVector Point(int32 Index);
    static int32 IndexAt(const FVector& At);
    int32 Nearest(const FVector& At) const;
    bool Build(AFrontierPilot& Pilot);
    void Track(const FVector& At);
};
