#include "FrontierGame.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#endif

void AFrontierPilot::Tick(float Seconds)
{
    Super::Tick(Seconds);
    // Expire even an unconsumed input on pause, travel, takeover or death.
    ON_SCOPE_EXIT { Commands.Discard(); FlushSounds(); };
    if (!bReady || !HasAuthority() || !FMath::IsFinite(Seconds) || Seconds<=0.f) return;
#if WITH_DEV_AUTOMATION_TESTS
    if (bNoLocalPlayer && !VerifyNoController()) return;
#endif
    auto* PC=HasMissionView()?Cast<APlayerController>(GetController()):nullptr;
    if (PC && !PC->IsLocalController()) PC=nullptr;
    if (NetworkDesk) NetworkDesk->Pump();
    if (PC && !PrepareLocalFrame(Seconds)) return;
    if (Shuttle) { Fly(PC,Seconds); return; }
    if (Range.Active()) { if (PC) Range.Tick(*this,*PC,Seconds); return; }
    if (CoopSize() && !bCleared && CrewStep(PC,Seconds)) return;
#if WITH_DEV_AUTOMATION_TESTS
    const bool WalkRoute=bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute"));
    if ((WalkRoute || !PC) && Patrol.Panel<0) Deck.bSuppressFire=false;
#endif
    if (!IsRushing() && TickConsole(PC,Seconds))
    {
        if (CoopSize())
        {
            CrewStatus(Seconds);
            if (Life<=0) CloseConsole(false);
        }
        return;
    }
    if (PC && HandleDeck(*PC))
    {
        if (CoopSize() && Crew.Status) CrewStatus(Seconds);
        return;
    }
#if WITH_DEV_AUTOMATION_TESTS
    const bool TestArena=bCheckRun && bCheckpoint && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat"));
    if ((TestArena || WalkRoute) && Life<=0 && !bCleared)
    {
        if (Deaths>=(WalkRoute?100:40)) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT retry limit")); FPlatformMisc::RequestExit(false); return; }
        const auto Integrity=[&]() { return bShip?Patrol.Guards.Last().HP.Life+Patrol.Guards.Last().HP.Armor:Duel.HP+Duel.Armor; };
        const float Prev=Integrity();
        const bool WasArena=bCheckpoint;
        SubmitRetry();
        if (WalkRoute && TestRoute)
        {
            TestRoute->Restart();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE respawn map=%d count=%d arena=%d pos=%s"),MapId,Deaths,int32(WasArena),*Feet().ToCompactString());
        }
        if (Life<=0 || bCheckpoint!=WasArena || (WasArena && Integrity()!=Prev))
        { UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMBAT invalid retry map=%d"),MapId); }
        else if (!WalkRoute) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT recovered map=%d count=%d boss=%.2f"),MapId,Deaths,Prev); }
        return;
    }
#endif
    if (Life<=0 || bCleared) { ReadResult(PC,Seconds); return; }
    if (!CanAcceptInput()) return;
#if WITH_DEV_AUTOMATION_TESTS
    if (bNoLocalPlayer && FParse::Param(FCommandLine::Get(),TEXT("FrontierCommandProbe")))
    {
        ProbeCommands();
        return;
    }
#endif
    if (!Commands.Waiting())
    {
        auto Order=NextMissionCommand();
#if WITH_DEV_AUTOMATION_TESTS
        if (WalkRoute) DriveRoute(Order.Input);
        else if (TestArena) DriveArena(Order.Input);
        else
#endif
        if (PC && !ReadLocalInput(PC,Order.Input))
        {
            if (CoopSize() && Crew.Status) CrewStatus(Seconds);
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
    FFrontierIntent Sample;
    if (Commands.Waiting()) Sample=Commands.Take();
    else Sample.AllowPitch=true; // No sample does not mean "look horizontally".
    SimulateMission(Seconds,Sample,Step);
    if (PC) PresentMission(*PC,Seconds,Step);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) InspectFrame();
#endif
}
