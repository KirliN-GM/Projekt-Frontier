#pragma once

#include "CoreMinimal.h"
class AFrontierPilot;
class AFrontierHUD;
struct FHitResult;
struct FCollisionQueryParams;
struct FFrontierEnvironment;
struct FFrontierObjects;
namespace FrontierWeather { struct FSpec; void SetMotor(UWorld& World,double Clock); }

struct FFrontierWorld
{
    void Tick(AFrontierPilot& Pilot,float Seconds);
    void Draw(AFrontierPilot& Pilot,AFrontierHUD& Hud) const;
    void Feedback(const AFrontierPilot& Pilot,AFrontierHUD& Hud,float Scale) const;
    void StageLanding(AFrontierPilot& Pilot);
    void PrepareObjects(AFrontierPilot& Pilot);
    bool CaptureObjects(FFrontierObjects& Out) const;
    bool LinkCatalog(const AFrontierPilot& P,int32 Map,uint32& Code,uint64& Allowed) const;
    bool RestoreObjects(AFrontierPilot& Pilot,const FFrontierObjects& In,bool Apply);
#if WITH_DEV_AUTOMATION_TESTS
    void VerifyRescue(AFrontierPilot& Pilot);
    bool VerifyRestore(AFrontierPilot& Pilot);
    bool DamageProbe(AFrontierPilot& Pilot);
    bool CheckDamageProbe() const;
#endif
    void Present(AFrontierPilot& Pilot);
    bool Traces3D() const;
    void Contact(AFrontierPilot& Pilot,const FVector& Point,const FVector& Direction,
                 double Floor,float ArmorBefore,float ArmorAfter,bool Defeated,bool Boss);
    void BossHit(AFrontierPilot& Pilot,const FVector& Point,const FVector& Direction,
                 float Damage,float ArmorBefore);
    void ArmorHit(AFrontierPilot& Pilot,const FVector& From,float Damage=10.f);
    void Explosion(AFrontierPilot& Pilot,const FVector& Centre,float Radius,bool Cold);
    class UStaticMeshComponent* ShowFuel(AFrontierPilot& Pilot,const FVector& At);
    static bool TraceSight(const UWorld& World,FHitResult& Out,const FVector& From,const FVector& To,
                           const FCollisionQueryParams& Query);
    // Both endpoints are at muzzle height, Limit counts centimetres from From.
    // Any solid limits travel. Only destructible surfaces return a slot.
    int32 LinkBlock(AFrontierPilot& Pilot,FVector From,FVector To,double& Limit) const;
    uint64 LinkDamage(const float* Damage,TFunctionRef<void(FVector,const FrontierWeather::FSpec&)> Blast);
    void LinkBroken(AFrontierPilot& Pilot,uint64 Changed);
    void LinkAdvance(float Dt);
    void LinkFX(AFrontierPilot& Pilot,float Seconds);
    void LinkTrace(FVector Muzzle,FVector End,int32 Role);
    void Fall(AFrontierPilot& Pilot,float Seconds);
    void ResetFeedback(AFrontierPilot& Pilot);
    float DownAge=0,DownSide=0;
    float DownForce=0;
    FVector DownImpulse=FVector::ZeroVector,DownNormal=FVector::UpVector;
    double DownDistance=0;
    bool Shielded() const;
    int32 Supplies() const;

private:
    friend struct FFrontierHit;
#if WITH_DEV_AUTOMATION_TESTS
    bool VerifyBlast(AFrontierPilot& Pilot);
#endif
    void Impact(AFrontierPilot& Pilot,const FVector& Point,float Damage,const class UPrimitiveComponent* First,bool ActorHit);
    // The state belongs to the shared mission. All scene objects live on
    // actors in its world, and are referenced weakly by the runtime.
    TSharedPtr<FFrontierEnvironment> State;
    TSharedPtr<FFrontierEnvironment> Preparing;
    bool BuildStep(AFrontierPilot& Pilot);
    void Begin(AFrontierPilot& Pilot);
    void AdvanceEffects(AFrontierPilot& Pilot,float Seconds,int32 PreviousEvent,float PreviousDeadline);
};
