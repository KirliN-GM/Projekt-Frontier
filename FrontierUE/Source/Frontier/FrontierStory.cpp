#include "FrontierStory.h"
#include "FrontierReactions.h"
#include "FrontierMenuSave.h"
#include "FrontierGame.h"

void AFrontierPilot::UpdateRadio(float Seconds)
{
    using namespace FrontierStory;
    if (PilotGear->Life<=0 || Shared->bCleared || Deck.bOpen || Shared->Shuttle || bPractice) return;
    const auto& Flight=Shared->Patrol.Mission;
    const bool SideDone=Shared->bShip?Flight.Side:Shared->Field.SideDone();
    const bool Dead=Shared->bCheckpoint && (Shared->bShip?Flight.Cleared(4):Shared->Duel.HP<=0);
    RadioTime=FMath::Max(0.f,RadioTime-Seconds);
    auto Heard=[&](int32 Id) {return (RadioHeard & (1<<Id))!=0;};
    auto Play=[&](int32 Id,float Duration)
    {
        RadioHeard|=1<<Id;
        RadioEvent=Id;
        RadioTime=Duration;
        SpeakRadioLine();
#if WITH_DEV_AUTOMATION_TESTS
        if(bCheckRun) {UE_LOG(LogTemp,Display,TEXT("FRONTIER_RADIO map=%d cue=%d"),Shared->MapId,Id);}
#endif
    };
    if (Dead) { if(!Heard(Clear)) Play(Clear,6.f); return; }
    if (Shared->bCheckpoint && !Heard(Boss)) { Play(Boss,3.8f); return; }
    const bool Reached=Shared->bShip?Flight.Open(2):Shared->JobIndex>=Reports[Shared->MapId-1].Completed;
    const int32 Stage=Shared->bShip?Shared->Patrol.Regent.Phase:Shared->Duel.Phase;
    if(!Preferences->bCrewReplies)
    {
        // Turning a channel back on must not replay old events.
        if(Reached) RadioHeard|=1<<FieldReport;
        if(Shared->bCheckpoint && Stage>=2) RadioHeard|=1<<PhaseReport;
        if(Extra(RadioEvent)){RadioEvent=None;RadioTime=0;}
    }
    if(RadioTime>0 || Shared->Patrol.Panel!=INDEX_NONE)return;
    if(!Shared->bCheckpoint && !Heard(Signal)) { Play(Signal,5.25f); return; }
    const int32 Next=Preferences->bCrewReplies ?
        FollowUp(Shared->bCheckpoint,Stage,Reached,RadioEvent,RadioHeard) : None;
    if(Next!=None)
    {
        Play(Next,Reply(Next)?2.4f:4.2f);
        return;
    }
    if (!Shared->bCheckpoint)
    {
        if (SideDone && !Heard(Receipt)) Play(Receipt,6.5f);
        else if (!Heard(Answer) && !Heard(FieldResponse)) Play(Answer,4.7f);
        else if (!SideDone && !Heard(Request) && !Campaign.Maps[Shared->MapId-1].Request.IsEmpty()) Play(Request,8.f);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FrontierTactics.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRadioTest,"Frontier.Data.Radio",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierRadioTest::RunTest(const FString&)
{
    using namespace FrontierStory;
    using namespace FrontierTactics;
    FFrontierData Campaign;
    FString Error;
    if(!TestTrue(TEXT("Campaign"),Campaign.Load(Error)))return false;
    for(const auto& M:Campaign.Maps)
    {
        const auto& C=Chapters[M.Id-1];
        for (const auto* V:{&C.Sender,&C.Pilot,&C.Rescue,&C.Exit})
            for (const bool EN:{true,false})
            {
                FString First,Second;
                Split(Say(*V,EN),First,Second);
                TestTrue(TEXT("Two-line caption"),!First.IsEmpty() && First.Len()<=63 && Second.Len()<=63);
            }
        if (M.Id>=4) TestTrue(TEXT("Unity contact"),!M.Request.IsEmpty() && !M.RequestEN.IsEmpty());
        TestTrue(TEXT("Alternate lanes"),Lane(0,M.Id)==-Lane(1,M.Id));
    }
    for (const auto& M:Campaign.Maps)
    {
        const auto& R=Reports[M.Id-1];
        TestTrue(TEXT("Objective exists"),M.ObjectivesPL.IsValidIndex(R.Completed-1));
        TestEqual(TEXT("No premature transmission"),FollowUp(false,1,false,Answer,0),int32(None));
        TestEqual(TEXT("Milestone report"),FollowUp(false,1,true,Answer,0),int32(FieldReport));
        TestEqual(TEXT("Follow the contact"),FollowUp(false,1,true,FieldReport,1<<FieldReport),int32(FieldResponse));
        TestEqual(TEXT("No repeat after retry"),FollowUp(false,1,true,FieldResponse,1<<FieldReport),int32(None));
    }
    TestEqual(TEXT("Boss takes priority"),FollowUp(true,1,true,FieldReport,1<<FieldReport),int32(None));
    TestEqual(TEXT("Second phase"),FollowUp(true,2,true,Boss,1<<Boss),int32(PhaseReport));
    TestEqual(TEXT("Reply once"),FollowUp(true,2,true,PhaseReport,1<<PhaseReport),int32(PhaseResponse));
    TestEqual(TEXT("No duplicate after boss restart"),FollowUp(true,2,true,PhaseResponse,1<<PhaseReport),int32(None));
    TestTrue(TEXT("One sector, same deck"),CanRelay(1,1,true,false,400,0));
    TestFalse(TEXT("No other floor"),CanRelay(1,1,true,false,400,300));
    TestFalse(TEXT("No other sector"),CanRelay(1,2,true,false,400,0));
    TestFalse(TEXT("No boss aggro"),CanRelay(1,1,true,true,400,0));
    TestTrue(TEXT("Ranged cover"),Cover(true,false,.1f,.8f,true));
    TestFalse(TEXT("No melee cover"),Cover(false,false,.1f,.8f,true));
    TestTrue(TEXT("Urgent telegraph"),UpdateInterval(18000000,false,true,false)==0);
    return true;
}
#endif
