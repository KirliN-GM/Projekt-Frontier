#pragma once

#include "CoreMinimal.h"
#include "FrontierRangeRules.h"

class AFrontierPilot;
class AFrontierHUD;
class APlayerController;
class UCanvas;
class UStaticMeshComponent;
class USceneComponent;

// A temporary firing bench with its own camera pose, simulation clock, ammunition
// and target state. The live deck stays open, so the mission remains suspended.
struct FFrontierRange
{
    bool Active() const { return bOpen; }
    void Start(AFrontierPilot& Pilot);
    void Tick(AFrontierPilot& Pilot,APlayerController& Controller,float Seconds);
    void Draw(AFrontierPilot& Pilot,AFrontierHUD& HUD,UCanvas& Canvas) const;
#if WITH_DEV_AUTOMATION_TESTS
    bool VerifyBench(AFrontierPilot& Pilot);
    static int32 AuditKeys(int32 W,int32 H,FVector2D Point,TArray<FBox2D>* List=nullptr);
#endif

private:
#if WITH_DEV_AUTOMATION_TESTS
    TArray<uint8> CareerBefore;
    FVector PilotBefore=FVector::ZeroVector;
    float LifeBefore=0.f;
    int32 AmmoBefore=0;
#endif
    struct FSpecimen { FString Name; float Power,Interval,Reach,Reload; int32 Capacity; FString WeaponId; };
    struct FDisc
    {
        FVector Point=FVector::ZeroVector;
        FrontierRangeRules::FShield Shield;
        TWeakObjectPtr<UStaticMeshComponent> Normal,Flash,Guide;
        float Until=0;
    };
    struct FPulse
    {
        FVector At=FVector::ZeroVector, Direction=FVector::ForwardVector;
        float Left=0;
        TWeakObjectPtr<UStaticMeshComponent> Visual;
    };
    TArray<FSpecimen> Choices;
    TArray<TWeakObjectPtr<USceneComponent>> Room;
    TArray<FPulse> Pulses;
    FDisc Discs[3];
    FrontierRangeRules::FScore Score;
    FrontierRangeRules::FShield Full;
    FVector Eye=FVector::ZeroVector,Impact=FVector::ZeroVector;
    FVector AimPoint=FVector::ZeroVector;
    FTransform Previous=FTransform::Identity;
    float PreviousFov=90;
    FVector2D Hat[2]={FVector2D::ZeroVector,FVector2D::ZeroVector};
    int32 Contact[11]={};
    int32 Weapon=0,Profile=0,Role=0,Map=1,Nearest=1,Locked=INDEX_NONE;
    int32 Rounds=0;
    float ReloadLeft=0;
    float Yaw=0, Pitch=0, Time=0, Cooldown=0, Feedback=0, LastDamage=0, SoundAt=0, HitAt=0;
    bool bOpen=false,bRunning=false,bMoving=true,bAssist=false,bOnTarget=false;
    bool bManualTrigger=false;
    bool Assisted() const { return bAssist && bOnTarget && Locked>=0 && !bManualTrigger; }
    void Close(AFrontierPilot& Pilot);
    void Centre();
    void Reset(AFrontierPilot& Pilot);
    bool Build(AFrontierPilot& Pilot);
    void Place(AFrontierPilot& Pilot,float Aspect,float AutoSeconds=0.f,bool ManualLook=false);
    void Step(AFrontierPilot& Pilot,float Dt,bool Trigger);
};
