#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FrontierPlayerController.generated.h"

// A camera change is never authority to move somebody else's pawn.
UCLASS()
class FRONTIER_API AFrontierPlayerController final : public APlayerController
{
    GENERATED_BODY()
protected:
    virtual void OnPossess(APawn* Candidate) override;
private:
    TWeakObjectPtr<APawn> AssignedPilot;
};
