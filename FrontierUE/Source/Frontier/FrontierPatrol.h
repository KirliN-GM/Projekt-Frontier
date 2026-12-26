#pragma once

#include "CoreMinimal.h"
#include "FrontierCreature.h"
#include "FrontierAim.h"
#include "FrontierRangeRules.h"
#include "FrontierShipRules.h"
#include "FrontierShipRegent.h"

class AFrontierPilot;
class AFrontierHUD;
class APlayerController;
class UCanvas;
class UStaticMeshComponent;

struct FFrontierPatrol
{
    void Start(AFrontierPilot& Pilot);
    bool SupportFire(AFrontierPilot& P,const FVector& Origin,float Power,double RangeCm,FVector& HitPoint);
    int32 CoopRemaining(const AFrontierPilot& P) const;
    void Retry(AFrontierPilot& Pilot);
    void Tick(AFrontierPilot& Pilot,float Seconds);
    void Present(AFrontierPilot& Pilot,float Seconds);
    bool Fire(AFrontierPilot& Pilot,const FVector& Origin,FVector& End,float Power,const FVector& ShotDirection);
    void Rush(AFrontierPilot& Pilot,const FVector& Start,const FVector& End,bool bWave,float Power);
    bool Repel(AFrontierPilot& Pilot,int32 Index,const FVector& Delta);
    bool CanRushTo(const FVector& Start,const FVector& End) const;
    FString Order(int32 Sector,bool English) const;
    FVector Target(int32 Sector,const FVector& Feet,const FVector& Exit) const;
    bool DrawConsole(AFrontierPilot& Pilot,AFrontierHUD& Hud,UCanvas& Canvas) const;
    bool DrawGround(AFrontierPilot& Pilot,AFrontierHUD& Hud,UCanvas& Canvas,bool English) const;
    bool Solved(int32 JobIndex) const { return Finished.Contains(JobIndex); }
    void DrawWarnings(AFrontierPilot& Pilot,AFrontierHUD& Hud) const;

private:
    friend class AFrontierPilot;
    friend class AFrontierMissionState;
    friend class AFrontierMode;
    friend struct FFrontierWorld;
    struct FGuard
    {
        FFrontierCreature Figure;
        FrontierRangeRules::FPost Post{};
        FrontierRangeRules::FShield HP;
        float MaxHP=1, MaxArmor=0;
        FString ObjectId;
        FVector Location=FVector::ZeroVector, Goal=FVector::ZeroVector, Aim=FVector::ZeroVector;
        FVector LastContact=FVector::ZeroVector;
        TWeakObjectPtr<UStaticMeshComponent> Body, Gun, Sight, Alert, Track;
        float Yaw=0, Rest=0, Cooldown=0, Tell=0, Red=0, Burst=0, Memory=0, Stun=0;
        int32 Shot=0, State=0, TargetSlot=0;
        bool bReturning=false;
        bool Alive() const { return HP.Life>0; }
    };
    TArray<FGuard> Guards;
    FrontierAim::TTarget<FVector> AimTarget(int32 Index,int32 Sector) const;
    void HitGuard(AFrontierPilot& Pilot,FGuard* Victim,float Power);
    void UnlockCoop(AFrontierPilot& Pilot);
    float Time=0,Truce=0;
    int32 Current=-1, PresentedSector=INDEX_NONE;
    void BuildPatrolView(AFrontierPilot& Pilot);
    void Update(AFrontierPilot& Pilot,FGuard& Guard,int32 Index,float Dt);
    void Draw(AFrontierPilot& Pilot,FGuard& Guard,int32 Index,const struct FFrontierFrustum& Camera) const;
    void Damage(AFrontierPilot& Pilot,float Power);
    void FinishObjective(AFrontierPilot& Pilot,bool Optional);
    void BuildShip(AFrontierPilot& Pilot);
    void BuildShipView(AFrontierPilot& Pilot);
    void PresentShip(float Dt);
    void AdvanceShip(AFrontierPilot& Pilot,float Dt);
    void AdvanceRegent(AFrontierPilot& Pilot,FGuard& Guard,float Dt);
    void DrawRegent(const FGuard& Guard) const;
    int32 Nearby(AFrontierPilot& Pilot) const;
    bool DrawPanel(AFrontierPilot& Pilot,UCanvas& Canvas,bool English) const;
    struct FAirlock
    {
        TWeakObjectPtr<UStaticMeshComponent> Wall, Leaves[2], Signal[2];
        float Opening=0;
        bool Unlocked=false, Lit=false;
    };
    FAirlock Doors[4];
    TWeakObjectPtr<UStaticMeshComponent> Sites[3], Markers[3], Drill, CrownLights[3], Bolts[5];
    FrontierShip::FProgress Mission;
    FrontierShip::FRegent Regent;
    FrontierShip::FCircuit Circuit;
    FrontierShip::FReceiver Receiver;
    float SolvedTime=0, Notice=0, DodgeAge=0, DodgeWait=2.f;
    FVector Sidestep=FVector::ZeroVector;
    int32 Panel=INDEX_NONE, Selection=0, LastAward=INDEX_NONE;
    int32 PanelCode=0, Offered=INDEX_NONE;
    TSet<int32> Finished;
    bool DodgeLeft=false;
};
