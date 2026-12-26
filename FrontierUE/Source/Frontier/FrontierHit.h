#pragma once

#include "CoreMinimal.h"

class AFrontierPilot;
class UPrimitiveComponent;

// Only a pilot with an accepted trigger can apply a pellet. The command
// contains neither the resulting target nor the shot's origin, range or power.
struct FFrontierHit final
{
private:
    friend class AFrontierPilot;
    struct FContact
    {
        FVector Point=FVector::ZeroVector;
        UPrimitiveComponent* Surface=nullptr;
        int32 Index=INDEX_NONE;
    };

    static FContact Trace(const AFrontierPilot& Lead,const AFrontierPilot& Shooter,const FVector& Ray,bool Bodies);
    static bool Select(const AFrontierPilot& Lead,const AFrontierPilot& Shooter,FVector& Ray);
    static FVector Resolve(AFrontierPilot& Lead,AFrontierPilot& Shooter,const FVector& Ray,float Damage);
#if WITH_DEV_AUTOMATION_TESTS
public:
    static bool Verify(AFrontierPilot& Lead);
#endif
};
