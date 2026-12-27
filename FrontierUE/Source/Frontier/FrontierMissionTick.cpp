#include "FrontierGame.h"
#include "FrontierLink.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#endif

void AFrontierPilot::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (!Shared || !Shared->BeginFrame(*this,GFrameCounter)) return;
    // Expire even an unconsumed input on pause, travel, observation or death.
    ON_SCOPE_EXIT { PilotGear->Commands.Discard(); FlushSounds(); };
    if (!bReady || !HasAuthority() || !FMath::IsFinite(Seconds) || Seconds<=0.f) return;
    // Never let one long suspended frame dispatch a backlog of combat.
    Seconds=FMath::Min(Seconds,.1f); // Same simulation budget as field and patrol.
#if WITH_DEV_AUTOMATION_TESTS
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
        const bool WasArena=Shared->bCheckpoint;
        SubmitRetry();
        if (WalkRoute && TestRoute)
        {
            TestRoute->Restart();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE respawn map=%d count=%d arena=%d pos=%s"),Shared->MapId,Shared->Deaths,int32(WasArena),*Feet().ToCompactString());
        }
        if (PilotGear->Life<=0 || Shared->bCheckpoint!=WasArena || (WasArena && Integrity()!=Prev))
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
    if (PC) UpdateRadio(Seconds);
    FFrontierMotion::FStep Step;
    const FFrontierIntent Sample=ConsumeOrder();
    SimulateMission(Seconds,Sample,Step);
    if (PC) PresentMission(*PC,Seconds,Step);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) InspectFrame();
#endif
}
