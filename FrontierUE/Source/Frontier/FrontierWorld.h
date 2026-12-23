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
    void Impact(AFrontierPilot& Pilot,const FVector& Point,float Damage);
    void Present(AFrontierPilot& Pilot);
    bool Traces3D() const;
    void Contact(AFrontierPilot& Pilot,const FVector& Point,const FVector& Direction,
                 double Floor,float ArmorBefore,float ArmorAfter,bool Defeated,bool Boss,bool Bullet=true);
    void BossHit(AFrontierPilot& Pilot,const FVector& Point,const FVector& Direction,
                 float Damage,float ArmorBefore,bool Bullet=true);
    void ArmorHit(AFrontierPilot& Pilot,const FVector& From);
    void Explosion(AFrontierPilot& Pilot,const FVector& Centre,float Radius,bool Cold);
    bool Shielded() const;
    int32 Supplies() const;

private:
    // The state belongs to this pilot's sortie. All scene objects live on
    // actors in its world, and are referenced weakly by the runtime.
    TSharedPtr<FFrontierEnvironment> State;
    void Begin(AFrontierPilot& Pilot);
};
