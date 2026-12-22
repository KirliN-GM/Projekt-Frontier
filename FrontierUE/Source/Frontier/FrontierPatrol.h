#pragma once

#include "CoreMinimal.h"
#include "FrontierRangeRules.h"

class AFrontierPilot;
class UStaticMeshComponent;

struct FFrontierPatrol
{
    void Start(AFrontierPilot& Pilot);
    void Retry(AFrontierPilot& Pilot);
    void Tick(AFrontierPilot& Pilot,float Seconds);
    void Fire(AFrontierPilot& Pilot,const FVector& Origin,FVector& End,float Power);
    FString Order(int32 Sector,bool English) const;
    FVector Target(int32 Sector,const FVector& Feet,const FVector& Exit) const;

private:
    struct FGuard
    {
        FrontierRangeRules::FPost Post{};
        FrontierRangeRules::FShield HP;
        FVector Location=FVector::ZeroVector, Goal=FVector::ZeroVector, Aim=FVector::ZeroVector;
        TWeakObjectPtr<UStaticMeshComponent> Body, Gun, Sight, Alert, Track;
        float Yaw=0, Rest=0, Cooldown=0, Tell=0, Red=0, Burst=0, Memory=0;
        int32 Shot=0, State=0;
        bool bReturning=false;
        bool Alive() const { return HP.Life>0; }
    };
    TArray<FGuard> Guards;
    float Time=0,Truce=0;
    int32 Current=-1;
    void Update(AFrontierPilot& Pilot,FGuard& Guard,int32 Index,float Dt);
    void Draw(FGuard& Guard,int32 Index) const;
};
