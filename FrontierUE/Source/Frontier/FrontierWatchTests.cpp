#if WITH_DEV_AUTOMATION_TESTS

#include "FrontierWatch.h"
#include "FrontierBotRuns.h"
#include "FrontierMissions.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierWatchTest,"Frontier.Data.Spectator",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierWatchTest::RunTest(const FString&)
{
    using namespace FrontierWatch;
    TestTrue(TEXT("Hit testing accepts both button edges and rejects hidden territory"),
        TapDirection(ButtonOffset+HalfWidth,ButtonY-HalfHeight)==1 &&
        TapDirection(-ButtonOffset,ButtonY+HalfHeight)==-1 && !TapDirection(0,ButtonY) &&
        !TapDirection(-ButtonOffset,ButtonY+HalfHeight+1) && !TapDirection(ButtonOffset-HalfWidth-1,ButtonY));
    for(int32 Size:{2,3,5})
    {
        for(int32 Side:{0,1})
        {
            for(int32 Mask=0;Mask<(1<<(Size-1));++Mask)
            {
                TArray<FCandidate> Candidates;
                TArray<int32> Allowed;
                Candidates.Add({0,Side,true,true}); // self is always ineligible
                for(int32 I=Size;I>0;--I)
                {
                    Candidates.Add({100+I,1-Side,true,true});
                    if(I==Size) continue;
                    const bool Active=(Mask&(1<<(I-1)))!=0;
                    Candidates.Add({I,Side,Active || I%2==0,Active || I%2!=0});
                    if(Active) Allowed.Add(I);
                }
                Allowed.Sort();
                const int32 First=Select(Candidates,0,Side,INDEX_NONE);
                if(Allowed.IsEmpty())
                {
                    TestEqual(TEXT("No enemies while waiting for respawns"),First,INDEX_NONE);
                    continue;
                }
                TestEqual(TEXT("First living ally"),First,Allowed[0]);
                for(int32 I=0;I<Allowed.Num();++I)
                {
                    const int32 Id=Allowed[I];
                    const int32 Next=Allowed[(I+1)%Allowed.Num()];
                    TestEqual(TEXT("Stable focus"),Select(Candidates,0,Side,Id),Id);
                    TestEqual(TEXT("Next"),Select(Candidates,0,Side,Id,1),Next);
                    TestEqual(TEXT("Previous"),Select(Candidates,0,Side,Next,-1),Id);
                    auto* Subject=Candidates.FindByPredicate([Id](const FCandidate& C){return C.Account==Id;});
                    if(!Subject) return false;
                    Subject->Connected=false;
                    const int32 Replacement=Allowed.Num()==1?INDEX_NONE:Next;
                    TestEqual(TEXT("Disconnect automatically switches"),Select(Candidates,0,Side,Id),Replacement);
                    Subject->Connected=true;
                    Subject->Alive=false;
                    TestEqual(TEXT("Death automatically switches"),Select(Candidates,0,Side,Id),Replacement);
                    Subject->Alive=true;
                }
            }
        }
    }
    const FCandidate Duplicate[]={{2,0,true,true},{2,1,true,true},{3,0,false,true}};
    TestEqual(TEXT("Conflicting identities are never viewed"),Select(MakeArrayView(Duplicate),1,0,2),INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierBotRunTest,"Frontier.Data.DetachedParty",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierBotRunTest::RunTest(const FString&)
{
    using FRun=FFrontierBotRun;
    using EState=FRun::EState;
    for (int32 Position=1;Position<=FrontierMissions::Count;++Position)
    {
        const int32 Map=FrontierMissions::Id(Position);
        FRun Win;
        Win.Ticket={FGuid::NewGuid(),FGuid::NewGuid(),Map,Map%6,2,0,false};
        Win.Reward.Credits=120;
        Win.Reward.XP=300;
        Win.Budget=5;
        Win.KillXP=200;
        Win.Transit=1.f;
        Win.Enemies.Add({1,1,18.f,.1f,31.f});
        auto& Bot=Win.Bots.AddDefaulted_GetRef();
        Bot.HP=Bot.MaxHP=100;
        Bot.Lives=2;
        Bot.Hit=12;
        Bot.TalentMask=195;
        Bot.Rate=5;
        Bot.Capacity=Bot.Ammo=1;
        Bot.Reload=1;
        TestTrue(TEXT("Valid detached snapshot"),Win.Valid());
        FRun Loss=Win;
        Loss.Bots[0].HP=1.f;
        Loss.Bots[0].Lives=1;
        Loss.Bots[0].Delay=1.5f;
        Loss.Enemies[0].SpawnHP=Loss.Enemies[0].HP=1200.f;
        for(int32 Step=0;Step<5;++Step) Win.Advance();
        TestTrue(TEXT("Exit never settles immediately"),Win.State==EState::Running && !Win.Reward.bEligible);
        TArray<uint8> Bytes;
        FMemoryWriter Writer(Bytes);
        if(!TestTrue(TEXT("Save in-progress battle"),Win.Serialize(Writer))) return false;
        FMemoryReader Reader(Bytes);
        FRun Resume;
        if(!TestTrue(TEXT("Resume same ticket"),Resume.Serialize(Reader) && Resume.Ticket.Run==Win.Ticket.Run)) return false;
        TestEqual(TEXT("Resume training per combatant"),Resume.Bots[0].TalentMask,195);
        TestTrue(TEXT("Retains pre-detachment cap"),Resume.Enemies.Num()==1 && Resume.Enemies[0].SpawnHP==31.f);
        FRun Wipe=Resume;
        Wipe.Bots[0].HP=0;
        Wipe.Bots[0].Respawn=1.f;
        Wipe.Advance();
        TestTrue(TEXT("Wipe restores cap before bot respawn"),Wipe.Enemies.Num()==1 &&
            Wipe.Enemies[0].HP==31.f && Wipe.Bots[0].HP==0.f && !Wipe.Reward.bEligible);
        TArray<uint8> LegacyBytes;
        FMemoryWriter LegacyWriter(LegacyBytes);
        if(!TestTrue(TEXT("Legacy record"),Win.Serialize(LegacyWriter,1))) return false;
        FMemoryReader LegacyReader(LegacyBytes);
        FRun Legacy;
        TestTrue(TEXT("Absent training defaults to zero without scaling current HP again"),
            Legacy.Serialize(LegacyReader,1) && LegacyReader.AtEnd() && Legacy.Bots[0].TalentMask==0 &&
            Legacy.Enemies.Num()==1 && Legacy.Enemies[0].HP==Win.Enemies[0].HP);
        for(int32 Step=0;Step<100;++Step)
        {
            Win.Advance();
            Loss.Advance();
            Resume.Advance();
        }
        TestTrue(TEXT("Real defeat yields no victory loot"),Loss.State==EState::Defeat && !Loss.Reward.bEligible);
        TestTrue(TEXT("Replayed battle reaches same extraction exactly once"),
            Win.State==EState::Victory && Resume.State==Win.State && Win.Time==Resume.Time &&
            Win.Reward.Deaths==3 && Win.Reward.bEligible && Resume.Reward.bEligible &&
            Win.Reward.XP==500 && Resume.Reward.XP==500 && Win.Reward.Credits==120 &&
            Win.Defeated.Num()==1 && Resume.Defeated==Win.Defeated);
        Win.Ticket.Map=FrontierMissions::Retired;
        TestFalse(TEXT("Retired map not eligible"),Win.Valid());
    }
    return true;
}

#endif
