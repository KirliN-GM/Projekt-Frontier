#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#include "Kismet/GameplayStatics.h"
#include "FrontierTactics.h"
#include "FrontierCreatureMetrics.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Engine/World.h"
#include "FrontierMobile.h"
#include "FrontierCareer.h"
#include "UnrealClient.h"
#include "FrontierMenuSave.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

CSV_DEFINE_CATEGORY(FrontierB8,true);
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
    if(bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierPerfQA")))
    {
        CSV_CUSTOM_STAT(FrontierB8,Phase,1,ECsvCustomStatOp::Set);
    }
    if (!FParse::Param(FCommandLine::Get(),TEXT("FrontierVisual"))) return;
    // Optional real-time motion review at a fixed 30 Hz. Override only the
    // requested output name after the regular capture counter advances.
    const bool Reel=FParse::Param(FCommandLine::Get(),TEXT("FrontierJetReel"));
    const float Times[]={1.65f,3.52f,4.90f,Duration-(Pickup?1.6f:.5f)};
    const int32 Index=TestCaptures-(Pickup?4:0);
    if(Index>=0 && Index<4 && Elapsed>=Times[Index])
    {
        if(!Reel) CaptureScene(Shared->MapId,*FString::Printf(TEXT("%s%d"),Pickup?TEXT("Pickup"):TEXT("Drop"),Index));
        ++TestCaptures;
    }
    if(Reel)
        CaptureScene(Shared->MapId,*FString::Printf(TEXT("Jet%d-%04d"),int32(Pickup),FMath::RoundToInt(Elapsed*30.f)));
}
// Only enabled by the verification script, never by normal gameplay.
void AFrontierPilot::InspectFrame()
{
    ++FrameIndex;
    if(bCheckRun && HasMissionView() && FrontierMobile::Enabled() &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierRuinStudy")))
    {
        const int32 Pick=(FrameIndex-1)/30;
        const FVector Site[]={FVector(2550,2192,160),FVector(1499,832,0),
            FVector(1350,-1600,0),FVector(5950,906,515),FVector(8650,-744,0)};
        const FVector Offset[]={FVector(-460,-445,0),FVector(304,-350,0),
            FVector(-315,341,0),FVector(430,-392,0),FVector(144,399,0)};
        if(Pick>=UE_ARRAY_COUNT(Site) || Shared->MapId!=2){FPlatformMisc::RequestExit(false);return;}
        Preferences->ViewMode=2;
        SetActorLocation(Site[Pick]+Offset[Pick]+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics);
        SetActorRotation((-Offset[Pick]).Rotation());
        AimPitch=-6;
        FollowFloor(1.f/30.f,1280,720);
        if(FrameIndex%30==20 || FrameIndex%30==28)
            CaptureScene(Shared->MapId,*FString::Printf(TEXT("Ruin%d"),FrameIndex));
        return;
    }
    if(bCheckRun && HasMissionView() && FrontierMobile::Enabled() &&
       FParse::Param(FCommandLine::Get(),TEXT("FrontierSweep12")))
    {
        // A stationary level-one player would die before the FPS sample on
        // late missions. Keep incoming attacks and reactions, replenish only
        // this disposable profiler pawn. No changes to damage or actual saves.
        PilotGear->Life=Campaign.Classes[RoleIndex].HP;
        constexpr int32 Frames=132;
        const int32 CameraIndex=(FrameIndex-1)/Frames, Local=(FrameIndex-1)%Frames;
        if(CameraIndex>2)return;
        Preferences->ViewMode=CameraIndex;
        const double Now=FPlatformTime::Seconds();
        if(Local>=32) SweepTimes.Add(float((Now-SweepTick)*1000.));
        SweepTick=Now;
        if(Local==Frames-1)
        {
            SweepTimes.Sort();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SWEEP map=%d view=%d n=%d p95=%.3f p99=%.3f max=%.3f fixture=restored"),
                   Shared->MapId,CameraIndex,SweepTimes.Num(),SweepTimes[94],SweepTimes[98],SweepTimes[99]);
            SweepTimes.Reset();
        }
        if(Local==22 && FParse::Param(FCommandLine::Get(),TEXT("FrontierSweepShots")))
            CaptureScene(Shared->MapId,*FString::Printf(TEXT("Damage%d"),CameraIndex));
        if(FrameIndex==3*Frames)
        {
            if(Shared->MapId==FrontierMissions::Last) FPlatformMisc::RequestExit(false);
            else UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/RedArsenal")),true,
                FString::Printf(TEXT("Pilot=1?Mission=%d?Launch"),FrontierMissions::Next(Shared->MapId)));
        }
        return;
    }
    if(bCheckRun && HasMissionView() && Shared->bShip && FParse::Param(FCommandLine::Get(),TEXT("FrontierFoundryQA")))
    {
        // Laboratory fuel drum, seen across the aisle. Exercise the real prediction,
        // HUD and collider while turning past both edges of the cylindrical shell.
        Preferences->ViewMode=2;
        const FVector Site(1250.,9200.,0.);
        if(FrameIndex==1)
            SetActorLocation(FVector(670.,8720.,98.),false,nullptr,ETeleportType::TeleportPhysics);
        const double Sweep=FrameIndex<21?-9.:FrameIndex>40?9.:(FrameIndex-30)*.9;
        const double Yaw=(Site-GetActorLocation()).Rotation().Yaw+Sweep;
        AimPitch=-3.f;
        AutoTarget=INDEX_NONE;
        SetActorRotation(FRotator(0.,Yaw,0.));
        FollowFloor(1.f/30.f,1536,698);
        if(FrameIndex>=20 && FrameIndex<=40)
        {
            const auto* Obj=AimSurface.Get();
            const bool Drum=Obj && Obj->ComponentHasTag(TEXT("FrontierRoundTank")) &&
                FVector::Dist2D(Obj->GetComponentLocation(),Site)<2.;
            const bool Correct=Drum==(FMath::Abs(Sweep)<4.4);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_DRUM %s frame=%d angle=%.1f hit=%d end=%s"),
                Correct?TEXT("PASS"):TEXT("FAIL"),FrameIndex,Sweep,int32(Drum),*AimEnd.ToString());
            if(FrameIndex==20 || FrameIndex==30 || FrameIndex==40)
                CaptureScene(1,FrameIndex==30?TEXT("Drum"):FrameIndex==20?TEXT("DrumLeft"):TEXT("DrumRight"));
        }
        if(FrameIndex==45) FPlatformMisc::RequestExit(false);
        return;
    }
    if (bCheckRun && HasMissionView() && FParse::Param(FCommandLine::Get(),TEXT("FrontierSkyQA")))
    {
        InspectCanopy();
        if (FrameIndex==7) CaptureScene(Shared->MapId,TEXT("SkyTop"));
        if (FrameIndex==18) CaptureScene(Shared->MapId,TEXT("SkyShoulder"));
        if (FrameIndex==29) CaptureScene(Shared->MapId,TEXT("SkyEyes"));
        if (Shared->MapId==1 && FrameIndex==33) CaptureScene(1,TEXT("BridgeA"));
        if (Shared->MapId==1 && FrameIndex==43) CaptureScene(1,TEXT("BridgeB"));
        if (FrameIndex==46) CaptureScene(Shared->MapId,TEXT("SkyUp"));
        if (FrameIndex>=56) FPlatformMisc::RequestExit(false);
        return;
    }
    if (bCheckRun && FrontierMobile::Enabled() && FParse::Param(FCommandLine::Get(),TEXT("FrontierPerfQA")))
    {
#include "FrontierPerf.inl"
        return;
    }
    // Development fixture only. No button or input command is injected here.
    if (bCheckRun && FrontierMobile::Enabled() && FParse::Param(FCommandLine::Get(),TEXT("FrontierVitalsQA")))
    {
        const bool Close=FParse::Param(FCommandLine::Get(),TEXT("FrontierCloseQA"));
        if(Close)
        {
            Preferences->ViewMode=2;
            SetActorRotation(FRotator::ZeroRotator);
        }
        if(Shared->bShip)
        {
            auto& Patrol=Shared->Patrol;
            for(auto& G:Patrol.Guards) if(G.Post.Sector==0)
            {
                G.Location=G.Goal=Feet()+FVector(430,80,0);
                G.HP.Life=G.MaxHP*.66f;
                G.HP.Armor=0;
                G.HitAt=Patrol.Time;
                AutoTarget=int32(&G-Patrol.Guards.GetData());
                break;
            }
        }
        else if(FrameIndex<48)
        {
            auto& Field=Shared->Field;
            auto& A=Field.Agents[0];
            A.Id=24;
            A.Skin=43;
            A.Visible=true;
            A.Home=A.Feet=Feet()+(Close?FVector(295,48,0):FVector(435,120,0));
            const auto& T=FrontierEncounters::Levels[A.Id][Shared->MapId-1];
            A.HP=FrameIndex<28?T.Integrity-T.Armor*.43f:(T.Integrity-T.Armor)*.61f;
            A.HitAt=Field.Timer;
            A.Heading=180.f;
            A.Delay=10;
            AutoTarget=0;
        }
        else
        {
            Shared->bCheckpoint=true;
            auto& Boss=Shared->Duel;
            const auto& Rule=Campaign.Maps[Shared->MapId-1];
            Boss.Reset(Rule.HP,Rule.Armor);
            Boss.bActive=true;
            Boss.X=Campaign.Boss.Y*.01f;
            Boss.Z=Campaign.Boss.X*.01f;
            Boss.Armor=Boss.MaxArmor*.73f;
            Shared->JobIndex=Campaign.Jobs.Num();
            Shared->Field.Breakable=0;
            if(FrameIndex==48)
                SetActorLocation(Campaign.Boss+FVector(Close?-555:-640,0,100),false,nullptr,ETeleportType::TeleportPhysics);
        }
        if(FrameIndex==21 || FrameIndex==41 || FrameIndex==81)
            CaptureScene(Shared->MapId,FrameIndex==21?TEXT("Engaged"):FrameIndex==41?TEXT("Hull"):TEXT("Leader"));
        if(FrameIndex==86 || (Shared->bShip && FrameIndex==25)) FPlatformMisc::RequestExit(false);
        return;
    }
    if (TestRoute)
    {
        // Optional matching tests. Ordinary routes never spend items. The
        // separate verification profile exercises the real write path on use.
        auto& Trial=*TestRoute;
        if (FrameIndex==1 && bCheckRun && FParse::Value(FCommandLine::Get(),TEXT("FrontierKitTrial="),Trial.AidTrial))
        {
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
                const float BeforeAid=PilotGear->Life;
                if (!Career->UseKit(Slot,PilotGear->Life,Max))
                {
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_KIT_TRIAL use failed"));
                }
                else
                {
                    if(Slot==2) ++Trial.LargeUsed;
                    else ++Trial.SmallUsed;
                    Trial.KitHP+=PilotGear->Life-BeforeAid;
                    if(Shared->bCheckpoint && Trial.BossSeconds<0) ++Trial.BossKits;
                }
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
