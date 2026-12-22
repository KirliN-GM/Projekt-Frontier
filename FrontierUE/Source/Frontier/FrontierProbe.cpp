#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Only enabled by the verification script, never by normal gameplay.
void AFrontierPilot::InspectFrame()
{
    ++FrameIndex;
    if (FrameIndex>=30 && FParse::Param(FCommandLine::Get(),TEXT("FrontierTraverse")))
    {
#include "FrontierTraverse.inl"
    }
    if (FrameIndex==70 && FParse::Param(FCommandLine::Get(),TEXT("FrontierShot")))
        FScreenshotRequest::RequestScreenshot(false);
    if (FrameIndex==1 || FrameIndex%15==0)
    {
        const FVector P = Feet();
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_FRAME n=%d map=%d role=%d x=%.1f y=%.1f z=%.1f yaw=%.1f power=%.2f ammo=%d reload=%.2f roll=%.1f boss=%.2f active=%d life=%.2f"),
            FrameIndex,MapId,RoleIndex,P.X,P.Y,P.Z,GetActorRotation().Yaw,PowerLeft,Ammo,Reload,
            PilotMotion.Remaining(),Duel.HP+Duel.Armor,Duel.bActive?1:0,Life);
    }
}
#endif
