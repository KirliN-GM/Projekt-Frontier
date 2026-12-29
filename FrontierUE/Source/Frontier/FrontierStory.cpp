#include "FrontierStory.h"
#include "FrontierReactions.h"
#include "FrontierMenuSave.h"
#include "FrontierGame.h"

void AFrontierPilot::UpdateRadio(float Seconds)
{
    using namespace FrontierStory;
    if (PilotGear->Life<=0 || Shared->bCleared || Deck.bOpen || Deck.bPaused || Shared->Shuttle || bPractice ||
        SpeechSuspensions || SpeechHold>0.f) return;
    const auto& Flight=Shared->Patrol.Mission;
    const bool SideDone=Shared->bShip?Flight.Side:Shared->Field.SideDone();
    const bool Dead=Shared->bCheckpoint && (Shared->bShip?Flight.Cleared(4):Shared->Duel.HP<=0);
    if(Shared->Patrol.Panel!=INDEX_NONE) return;
    const bool Reached=Shared->bShip?Flight.Open(2):Shared->JobIndex>=Reports[Shared->MapId-1].Completed;
    const int32 Stage=Shared->bShip?Shared->Patrol.Regent.Phase:Shared->Duel.Phase;
    const FRadioFrame Now{Shared->bCheckpoint,Dead,Stage,Reached,SideDone,
        !Campaign.Maps[Shared->MapId-1].Request.IsEmpty(),Preferences->bCrewReplies};
    const int32 Next=RadioCadence.Advance(Now,Seconds,RadioEvent,RadioHeard,RadioTime);
    if(Next==None)return;
    constexpr float Duration[]={0.f,5.25f,4.7f,8.f,6.5f,3.8f,6.f,4.2f,2.4f,4.2f,2.4f};
    static_assert(UE_ARRAY_COUNT(Duration)==PhaseResponse+1);
    RadioEvent=Next;
    RadioTime=Duration[Next];
    SpeakRadioLine();
#if WITH_DEV_AUTOMATION_TESTS
    if(bCheckRun) {UE_LOG(LogTemp,Display,TEXT("FRONTIER_RADIO map=%d cue=%d"),Shared->MapId,Next);}
#endif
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
    }
    FCadence Clock;
    int32 Heard=1<<Signal;
    float Remaining=.04f;
    FRadioFrame Now;
    Now.HasRequest=true;
    auto Step=[&](int32 Last,float Dt){return Clock.Advance(Now,Dt,Last,Heard,Remaining);};
    TestEqual(TEXT("Answer only at end of opening"),Step(Signal,.05f),int32(Answer));
    Remaining=.04f;
    TestEqual(TEXT("No third consecutive line"),Step(Answer,.05f),int32(None));
    TestEqual(TEXT("No premature transmission"),Step(Answer,2.9f),int32(None));
    TestEqual(TEXT("Still relevant mission briefing"),Step(Answer,.2f),int32(Request));
    Now.ObjectiveDone=true;
    TestEqual(TEXT("Milestone report"),Step(Request,.05f),int32(FieldReport));
    Remaining=.04f;
    TestEqual(TEXT("Follow the contact"),Step(FieldReport,.05f),int32(FieldResponse));
    TestEqual(TEXT("No repeat after retry"),Step(FieldResponse,4.f),int32(None));
    Remaining=2.f;
    Now.Arena=true;
    TestEqual(TEXT("Boss takes priority"),Step(FieldReport,.05f),int32(Boss));
    Now.Phase=2;
    Remaining=0.f;
    TestEqual(TEXT("Second phase"),Step(Boss,.05f),int32(PhaseReport));
    Remaining=.04f;
    TestEqual(TEXT("Reply once"),Step(PhaseReport,.05f),int32(PhaseResponse));
    TestEqual(TEXT("No duplicate after boss restart"),Step(PhaseResponse,5.f),int32(None));
    Now.Dead=true;
    Remaining=2.f;
    TestEqual(TEXT("Immediate extraction"),Step(PhaseResponse,.05f),int32(Clear));
    TestEqual(TEXT("Single extraction"),Step(Clear,9.f),int32(None));
    Clock={};
    Now={};
    Heard=1<<Signal;
    Remaining=5.f;
    Now.HasRequest=true;
    Now.SideDone=true;
    TestEqual(TEXT("Cannot speak during call"),Step(Signal,.05f),int32(None));
    Now.ObjectiveDone=true;
    TestEqual(TEXT("Only latest milestone"),Step(Signal,.05f),int32(None));
    TestEqual(TEXT("Latest replaces old receipt"),Clock.Latest,int32(FieldReport));
    int32 Late=0;
    for(int32 I=0;I<800;++I) if(Step(Signal,.05f)!=None)++Late;
    TestEqual(TEXT("No deferred series after busy channel"),Late,0);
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
