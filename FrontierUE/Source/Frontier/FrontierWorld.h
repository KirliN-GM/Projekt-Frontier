#pragma once

#include "CoreMinimal.h"
class AFrontierPilot;
class AFrontierHUD;
struct FFrontierEnvironment;
namespace FrontierWeather { void SetMotor(UWorld& World,double Clock); }

struct FFrontierWorld
{
    void Tick(AFrontierPilot& Pilot,float Seconds);
    void Draw(AFrontierPilot& Pilot,AFrontierHUD& Hud) const;
    void Feedback(const AFrontierPilot& Pilot,AFrontierHUD& Hud,float Scale) const;
    void Impact(AFrontierPilot& Pilot,const FVector& Point,float Damage,const class UPrimitiveComponent* First,bool ActorHit);
#if WITH_DEV_AUTOMATION_TESTS
    void VerifyRescue(AFrontierPilot& Pilot);
#endif
    void Present(AFrontierPilot& Pilot);
    bool Traces3D() const;
    void Contact(AFrontierPilot& Pilot,const FVector& Point,const FVector& Direction,
                 double Floor,float ArmorBefore,float ArmorAfter,bool Defeated,bool Boss);
    void BossHit(AFrontierPilot& Pilot,const FVector& Point,const FVector& Direction,
                 float Damage,float ArmorBefore);
    void ArmorHit(AFrontierPilot& Pilot,const FVector& From,float Damage=10.f);
    void Explosion(AFrontierPilot& Pilot,const FVector& Centre,float Radius,bool Cold);
    void Fall(AFrontierPilot& Pilot,float Seconds);
    void ResetFeedback(AFrontierPilot& Pilot);
    float DownAge=0,DownSide=0;
    float DownForce=0;
    FVector DownImpulse=FVector::ZeroVector,DownNormal=FVector::UpVector;
    double DownDistance=0;
    bool Shielded() const;
    int32 Supplies() const;

private:
    // The state belongs to this pilot's sortie. All scene objects live on
    // actors in its world, and are referenced weakly by the runtime.
    TSharedPtr<FFrontierEnvironment> State;
    void Begin(AFrontierPilot& Pilot);
    void AdvanceEffects(AFrontierPilot& Pilot,float Seconds,int32 PreviousEvent,float PreviousDeadline);
};
