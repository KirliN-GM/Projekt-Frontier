#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FrontierPlayerController.generated.h"

// A camera change is never authority to move somebody else's pawn.
UCLASS()
class FRONTIER_API AFrontierPlayerController final : public APlayerController
{
    GENERATED_BODY()
public:
    virtual bool InputTouch(FTouchId TouchId, ETouchType::Type Type, const FVector2D& TouchLocation, float Force, uint64 Timestamp) override;
    void CaptureSurface(UCanvas& Board);
protected:
    virtual void OnPossess(APawn* Candidate) override;
private:
    friend struct FFrontierSurface;
    FIntPoint DisplayPixels = FIntPoint::ZeroValue, HudPixels = FIntPoint::ZeroValue;
    FVector2D HudOrigin = FVector2D::ZeroVector;
    FVector2D TouchBegin[10] = {};
    TWeakObjectPtr<APawn> AssignedPilot;
};

// The engine already converts Slate/DPI coordinates to viewport pixels.
// The HUD can cover a smaller rectangle with an asymmetric safe zone.
struct FFrontierSurface
{
    FFrontierSurface(APlayerController& Controller, int32& Width, int32& Height);
    bool Contact(int32 Index, float& X, float& Y, bool& Down) const;
    bool Pointer(float& X, float& Y) const;
    bool Tap(float& X, float& Y) const;
    FVector2D Origin = FVector2D::ZeroVector;
private:
    APlayerController& PC;
    const AFrontierPlayerController* Local;
};
