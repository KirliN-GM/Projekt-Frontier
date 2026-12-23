#include "FrontierStory.h"
#include "FrontierGame.h"

void AFrontierPilot::UpdateRadio(float Seconds)
{
    using namespace FrontierStory;
    if (Life<=0 || bCleared || Deck.bOpen || Shuttle || bPractice) return;
    const auto& Flight=Patrol.Mission;
    const bool SideDone=bShip?Flight.Side:Field.SideDone();
    const bool Dead=bCheckpoint && (bShip?Flight.Cleared(4):Duel.HP<=0);
    RadioTime=FMath::Max(0.f,RadioTime-Seconds);
    auto Heard=[&](int32 Id) {return (RadioHeard & (1<<Id))!=0;};
    auto Play=[&](int32 Id,float Duration)
    {
        RadioHeard|=1<<Id;
        RadioEvent=Id;
        RadioTime=Duration;
        SpeakEnglish();
#if WITH_DEV_AUTOMATION_TESTS
        if(bCheckRun) {UE_LOG(LogTemp,Display,TEXT("FRONTIER_RADIO map=%d cue=%d"),MapId,Id);}
#endif
    };
    if (Dead && !Heard(Clear)) Play(Clear,6.f);
    else if (!Dead && bCheckpoint && !Heard(Boss)) Play(Boss,3.8f);
    else if (RadioTime<=0 && !bCheckpoint)
    {
        if (!Heard(Signal)) Play(Signal,5.25f);
        else if (SideDone && !Heard(Receipt)) Play(Receipt,6.5f);
        else if (!Heard(Answer)) Play(Answer,4.7f);
        else if (!SideDone && !Heard(Request) && !Campaign.Maps[MapId-1].Request.IsEmpty()) Play(Request,8.f);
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
