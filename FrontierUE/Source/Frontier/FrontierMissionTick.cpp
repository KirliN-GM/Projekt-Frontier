#include "FrontierGame.h"
#include "FrontierLink.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#include "FrontierMilestone.h"
#include "FrontierColony.h"
#include "FrontierWorld.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/HUD.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#endif

void AFrontierPilot::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (!Shared || !Shared->BeginFrame(*this,GFrameCounter)) return;
    // Expire even an unconsumed input on pause, travel, observation or death.
    ON_SCOPE_EXIT { PilotGear->Commands.Discard(); PresentPower(); FlushSounds(); };
    if (!bReady || !HasAuthority() || !FMath::IsFinite(Seconds) || Seconds<=0.f) return;
    // Never let one long suspended frame dispatch a backlog of combat.
    Seconds=FMath::Min(Seconds,.1f); // Same simulation budget as field and patrol.
#if WITH_DEV_AUTOMATION_TESTS
    // Camera checks load the retail geometry through normal mission startup. No profile writes.
    if(bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierSurveyView")) && FrontierMissions::Voyage(Shared->MapId) && View)
    {
        if(auto* Player=Cast<APlayerController>(GetController()))
            if(auto* HUD=Player->GetHUD()) HUD->bShowHUD=false;
        if(MenuFrame==0) Shared->WorldFx.PrepareObjects(*this);
        const int32 Map=Shared->MapId;
        const int32 Shot=MenuFrame/32;
        const int32 Phase=MenuFrame%32;
        const FVector Subjects[]={{32.,8.,2.2},{24.,-10.6,1.3},{26.,0.,.9},{26.,0.,1.4},{27.,0.,1.}};
        const FVector Angles[]={{-12.,-12.,9.2},{-5.,6.1,4.7},{-11.,-4.1,10.4},{-8.,6.2,6.},{-13.,-4.8,11.}};
        const FVector Subject=Shot==1?FVector(25,0,.4):Subjects[Map-17];
        FVector Eye=Shot==1?Subject+FVector(-14.,.02,36.):Subject+Angles[Map-17]*(Shot==2?.59:1.);
        if(Shot==3)
        {
            Eye=Map==18?FVector(21.3,-10.65,2.1):Map==20?FVector(22.,5.,2.34):FVector(14.,.06,2.1);
        }
        View->SetWorldLocationAndRotation(Eye*100.,(Subject-Eye).Rotation());
        View->SetFieldOfView(Shot==1?66.f:76.f);
        UpdateCeiling(Shot==3);
        FrontierWeather::SetMotor(*GetWorld(),MenuFrame/30.);
        FFrontierColony::Cutaway(*GetWorld(),Subject*100.,Shot!=3);
        if(Phase==25 || (Shot==0 && Phase==10))
        {
            const FString Photo=FPaths::Combine(FPaths::ProjectSavedDir(),FString::Printf(TEXT("V%d-%d.png"),Map,Phase==10?4:Shot));
            FScreenshotRequest::RequestScreenshot(Photo,false,false);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SURVEY map=%d shot=%d %s"),Map,Phase==10?4:Shot,*Photo);
        }
        if(++MenuFrame==128)
        {
            if(Map<21 && FParse::Param(FCommandLine::Get(),TEXT("FrontierSurveyAll")))
                UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true,FString::Printf(TEXT("Mission=%d"),Map+1));
            else FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(bCheckRun)
    {
        const bool All=FParse::Param(FCommandLine::Get(),TEXT("FrontierAllMaps"));
        const bool Recovery=FParse::Param(FCommandLine::Get(),TEXT("FrontierDisengageTest"));
        if(Recovery || (All && FParse::Param(FCommandLine::Get(),TEXT("FrontierIdentityTest"))))
        {
            int32 Size=0;
            FParse::Value(FCommandLine::Get(),TEXT("FrontierCoopTest="),Size);
            if(Size!=CoopSize())
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_SERIES FAIL size=%d wanted=%d"),CoopSize(),Size);
                FPlatformMisc::RequestExit(false);
                return;
            }
            if(Recovery) VerifyDisengage();
            if(All && Shared->MapId!=FrontierMissions::Last)
            {
                const int32 Next=FrontierMissions::Next(Shared->MapId);
                UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true,
                    FString::Printf(TEXT("Mission=%d?Pilot=1?Launch"),Next));
            }
            else FPlatformMisc::RequestExit(false);
            return;
        }
    }
    if (bCheckRun && Shared->Survival.Active && FParse::Param(FCommandLine::Get(),TEXT("FrontierSurvivalTest")))
    {
        Shared->Field.VerifySurvival(*this);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (bNoLocalPlayer && !VerifyNoController()) return;
    if (bCheckRun && !VerifyMissionWorld()) return;
#endif
    auto* PC=HasMissionView()?Cast<APlayerController>(GetController()):nullptr;
    if (PC && !PC->IsLocalController()) PC=nullptr;
    if (Link)
    {
        if (PC) MixMusic();
        Link->Step(*this,PC,Seconds);
        return;
    }
    if (PC && Deck.bOpen && !Deck.bPaused) FFrontierLink::Poll(*this,Seconds);
    if (NetworkDesk) NetworkDesk->Pump();
    if (PC && !PrepareLocalFrame(Seconds)) return;
    if (Shared->Shuttle) { Fly(PC,Seconds); return; }
    if (Range.Active()) { if (PC) Range.Tick(*this,*PC,Seconds); return; }
    if (CoopSize() && !Shared->bCleared && CrewStep(PC,Seconds)) return;
#if WITH_DEV_AUTOMATION_TESTS
    const bool WalkRoute=bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute"));
    if ((WalkRoute || !PC) && Shared->Patrol.Panel<0) Deck.bSuppressFire=false;
#endif
    if (!IsRushing() && TickConsole(PC,Seconds))
    {
        if (CoopSize())
        {
            CrewStatus(Seconds);
            if (PilotGear->Life<=0) CloseConsole(false);
        }
        return;
    }
    if (PC && HandleDeck(*PC))
    {
        if (CoopSize() && Shared->Crew.Status) CrewStatus(Seconds);
        return;
    }
#if WITH_DEV_AUTOMATION_TESTS
    const bool TestArena=bCheckRun && Shared->bCheckpoint && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat"));
    if ((TestArena || WalkRoute) && PilotGear->Life<=0 && !Shared->bCleared)
    {
        if (Shared->Deaths>=(WalkRoute?100:40)) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT retry limit")); FPlatformMisc::RequestExit(false); return; }
        const auto Integrity=[&]() { return Shared->bShip?Shared->Patrol.Guards.Last().HP.Life+Shared->Patrol.Guards.Last().HP.Armor:Shared->Duel.HP+Shared->Duel.Armor; };
        const float Prev=Integrity();
        const float Full=Shared->bShip ? Shared->Patrol.Guards.Last().MaxHP+Shared->Patrol.Guards.Last().MaxArmor:
            Shared->Duel.MaxHP+Shared->Duel.MaxArmor;
        const float Expected=CoopSize()>1 || Prev<=0.f?Prev:Full;
        const bool WasArena=Shared->bCheckpoint;
        const float CooldownBefore=PilotGear->PowerCooldown;
        const bool CheckTimer=WasArena && !Shared->Survival.Active && Shared->Duel.HP>0 &&
            FrontierMilestone::IsMap(Shared->MapId) && !CoopSize();
        SubmitRetry();
        if(CheckTimer && PilotGear->PowerCooldown!=CooldownBefore)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT retry changed colossus cooldown"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (WalkRoute && TestRoute)
        {
            TestRoute->Restart();
            // The cooldown survives the death. Do not count it as another cast.
            TestRoute->LastCooldown=PilotGear->PowerCooldown;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE respawn map=%d count=%d arena=%d pos=%s cooldown=%.2f"),Shared->MapId,Shared->Deaths,int32(WasArena),*Feet().ToCompactString(),PilotGear->PowerCooldown);
        }
        if (PilotGear->Life<=0 || Shared->bCheckpoint!=WasArena || (WasArena && !FMath::IsNearlyEqual(Integrity(),Expected,.01f)))
        { UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT invalid retry map=%d"),Shared->MapId); }
        else if (!WalkRoute) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT recovered map=%d count=%d boss=%.2f"),Shared->MapId,Shared->Deaths,Prev); }
        return;
    }
#endif
    if (PilotGear->Life<=0 || Shared->bCleared) { ReadResult(PC,Seconds); return; }
    if (!CanAcceptInput()) return;
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun && HasMissionView() && FParse::Param(FCommandLine::Get(),TEXT("FrontierAudioTest")))
    {
        ProbeGunAudio();
        return;
    }
    if (bNoLocalPlayer && FParse::Param(FCommandLine::Get(),TEXT("FrontierAuthorityTest")))
    {
        ProbeAuthority();
        return;
    }
    if (bNoLocalPlayer && FParse::Param(FCommandLine::Get(),TEXT("FrontierCommandProbe")))
    {
        ProbeCommands();
        return;
    }
#endif
    if (!PilotGear->Commands.Waiting())
    {
        auto Order=NextMissionCommand();
#if WITH_DEV_AUTOMATION_TESTS
        if (WalkRoute) DriveRoute(Order.Input);
        else if (TestArena) DriveArena(Order.Input);
        else
#endif
        if (PC && !ReadLocalInput(PC,Order.Input))
        {
            if (CoopSize() && Shared->Crew.Status) CrewStatus(Seconds);
            return;
        }
        // An absent producer must not freeze the world or keep firing.
        if (PC
#if WITH_DEV_AUTOMATION_TESTS
            || WalkRoute || TestArena
#endif
            )
        {
            if (!SendCommand(Order))
            {
#if WITH_DEV_AUTOMATION_TESTS
                if (bCheckRun) UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMMAND FAIL rejected frame=%d"),FrameIndex);
#endif
            }
        }
    }
    if (PC && !Shared->Survival.Active) UpdateRadio(Seconds);
    FFrontierMotion::FStep Step;
    const FFrontierIntent Sample=ConsumeOrder();
    SimulateMission(Seconds,Sample,Step);
    if (PC) PresentMission(*PC,Seconds,Step);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) InspectFrame();
#endif
}
