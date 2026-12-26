#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#include "FrontierCareer.h"
#include "UnrealClient.h"
#include "FrontierMenuSave.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    void CaptureScene(int32 Id,const TCHAR* Caption)
    {
        const auto File=FString::Printf(TEXT("Map%d-%s.png"),Id,Caption);
        FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir()/File,false,false);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_VIEW %s"),*File);
    }
}
void AFrontierPilot::InspectFlight(bool Pickup,float Elapsed,float Duration)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("FrontierVisual"))) return;
    const float Times[]={1.65f,3.52f,4.90f,Duration-(Pickup?1.6f:.5f)};
    const int32 Index=TestCaptures-(Pickup?4:0);
    if(Index>=0 && Index<4 && Elapsed>=Times[Index])
    {
        CaptureScene(Shared->MapId,*FString::Printf(TEXT("%s%d"),Pickup?TEXT("Pickup"):TEXT("Drop"),Index));
        ++TestCaptures;
    }
}
// Only enabled by the verification script, never by normal gameplay.
void AFrontierPilot::InspectFrame()
{
    ++FrameIndex;
    if (TestRoute)
    {
        // Optional matching tests. Ordinary routes never spend items. The
        // separate verification profile exercises the real write path on use.
        auto& Trial=*TestRoute;
        if (FrameIndex==1 && bCheckRun && FParse::Value(FCommandLine::Get(),TEXT("FrontierKitTrial="),Trial.AidTrial))
        {
            for(int32 N=0;N<128 && (Career->Kits(0)<2 || Career->Kits(1)<2 || !Career->Kits(2));++N)
                if(!Career->RecordEvacuation(RoleIndex,0,0,Shared->MapId)) break;
            if(Career->Kits(0)<2 || Career->Kits(1)<2 || !Career->Kits(2))
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_KIT_TRIAL missing stock"));
        }
        if (bCheckRun && Trial.AidTrial==1 && !Shared->bCleared && !Shared->Shuttle && PilotGear->Life>0)
        {
            const float Max=Campaign.Classes[RoleIndex].HP;
            const int32 Slot=PilotGear->Life<=Max*.22f && !Trial.LargeUsed?2:
                PilotGear->Life<=Max*.48f && Trial.SmallUsed<4?Trial.SmallUsed%2:
                PilotGear->Life<=Max*.30f && !Trial.LargeUsed?2:INDEX_NONE;
            if(Slot!=INDEX_NONE)
            {
                if (!Career->UseKit(Slot,PilotGear->Life,Max))
                {
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_KIT_TRIAL use failed"));
                }
                else if(Slot==2) ++Trial.LargeUsed;
                else ++Trial.SmallUsed;
            }
        }
#include "FrontierRouteAudit.inl"
        return;
    }
    const bool Visual=FParse::Param(FCommandLine::Get(),TEXT("FrontierVisual"));
    if (Visual)
    {
        if(FrameIndex>=22 && FrameIndex<60 && FParse::Param(FCommandLine::Get(),TEXT("FrontierPoseAudit")))
        {
            const int32 Key=FrameIndex%20;
            const TCHAR* Action=Key==5?TEXT("Power"):Key==9?TEXT("Extract"):Key==13?TEXT("Insert"):Key==17?TEXT("Ready"):nullptr;
            if(Action) CaptureScene(Shared->MapId,*FString::Printf(TEXT("%s-%s"),bEyes?TEXT("Eyes"):TEXT("Shoulder"),Action));
        }
        if (FrameIndex==20 || FrameIndex==40 || FrameIndex==60)
        {
            const int32 Expected=FrameIndex/20-1;
            if(Preferences->ViewMode!=Expected || !FMath::IsFinite(View->FieldOfView) ||
                View->GetComponentTransform().ContainsNaN() || (Expected==2 && !bEyes))
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_CAMERA invalid mode=%d"),Expected);
            CaptureScene(Shared->MapId,Expected==0?TEXT("Top"):Expected==1?TEXT("Shoulder"):TEXT("Eyes"));
        }
        if (FrameIndex==21 || FrameIndex==41 || FrameIndex==61)
        {
            CycleCamera();
            if (FrameIndex==61 && Preferences->ViewMode==0)
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_CAMERA PASS map=%d role=%d"),Shared->MapId,RoleIndex);
        }
        if (FrameIndex<70) return;
        if (Shared->bCheckpoint && TestBossFrames<20)
        {
            ++TestBossFrames;
            if (TestBossFrames==1) CycleCamera();
            const auto Enemy=Shared->bShip?Shared->Patrol.Guards.Last().Location:BossPosition();
            SetActorRotation(FRotator(0.,(Enemy-Feet()).Rotation().Yaw,0.));
            if (TestBossFrames==18) CaptureScene(Shared->MapId,TEXT("Boss"));
            if (TestBossFrames==20) { CycleCamera(); CycleCamera(); }
            return;
        }
    }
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
            FrameIndex,Shared->MapId,RoleIndex,P.X,P.Y,P.Z,GetActorRotation().Yaw,PilotGear->PowerLeft,PilotGear->Ammo,PilotGear->Reload,
            PilotGear->PilotMotion.Remaining(),Shared->Duel.HP+Shared->Duel.Armor,Shared->Duel.bActive?1:0,PilotGear->Life);
    }
}
#endif
