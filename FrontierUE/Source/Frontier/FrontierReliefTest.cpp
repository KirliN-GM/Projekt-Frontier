#include "FrontierSquad.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierReliefTest,"Frontier.A1.Relief",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierReliefTest::RunTest(const FString&)
{
    FFrontierSquad S;
    TestTrue(TEXT("Distinct principals"), S.Register(1,TEXT("Kora")) && S.Register(2,TEXT("Mira")) &&
        S.Register(3,TEXT("Atlas")) && S.Register(4,TEXT("Żmija")) && S.Register(5,TEXT("Reserved")));
    TestTrue(TEXT("Private owner"),S.Create(1,1,2,TEXT("007")) && S.Friend(1,2) &&
        S.SetGuild(1,11) && S.SetGuild(3,11));
    const int32 Room=S.RoomOf(1);
    TestTrue(TEXT("PIN and one-use invitations"),!S.Join(3,Room,2,TEXT("000")) && S.InviteFriend(1,2) &&
        S.Join(2,Room,2) && !S.Invited(Room,2) && S.InviteGuild(1,3));
    for(const TCHAR* Alias:{TEXT("Mira"),TEXT("Mira02"),TEXT("Mira0202"),TEXT("Mira")})
    {
        const FString Expected=FString(Alias)==TEXT("Mira")?TEXT("Mira02"):TEXT("Mira");
        TestTrue(TEXT("Recompute all aliases without changing accounts or invitations"),
            S.SetLocalCallsign(Alias) && S.Member(1).Name==Alias && S.Member(2).Name==Expected &&
            S.Member(2).Role==2 && S.RoomOf(2)==Room && S.Room(Room).Host==1 &&
            S.Invited(Room,3) && S.Names.Num()==5 && S.Accounts.FindChecked(1).Friends.Contains(2));
    }
    TestTrue(TEXT("Third-party conflict rolls back entire change"), !S.SetLocalCallsign(TEXT("RESERVED")) &&
        S.Member(1).Name==TEXT("Mira") && S.Member(2).Name==TEXT("Mira02") && S.Invited(Room,3));
    TestTrue(TEXT("Kick survives succession"),S.Join(3,Room,2) && !S.Join(4,Room,2,TEXT("007")) &&
        S.Kick(1,3) && !S.Join(3,Room,2,TEXT("007")) && S.Join(4,Room,2,TEXT("007")));
    if(!TestTrue(TEXT("Repeated classes allowed"),S.Start(1) && S.Room(Room).Members.Num()==3)) return false;
    const auto First=S.Room(Room).Run;
    TestTrue(TEXT("Checkpoint and grace"), First.IsValid() && S.Checkpoint(Room,1) && S.Disconnect(1));
    S.Tick(29.75);
    TestTrue(TEXT("Reconnect keeps same run"), !S.CanAct(1) && S.Die(1) && S.Reconnect(1) &&
        S.Member(1).Lives==2 && S.Room(Room).Run==First && S.Room(Room).Host==1 && S.Disconnect(1));
    S.Tick(30);
    const auto After=S.Room(Room);
    TestTrue(TEXT("At deadline leadership changes but no combat seat moves"),
        !S.Reconnect(1) && S.Ban(1)==180 && After.Host==2 && After.Run==First &&
        After.Stage==1 && After.Members.Num()==3 && After.Members[0].Id==1 && After.Members[1].Id==2);
    TestTrue(TEXT("One result, no forfeiter"),S.Checkpoint(Room,2) && S.Checkpoint(Room,3) &&
        S.Finish(Room,true) && !S.Finish(Room,true) && !S.Eligible(Room,1) && S.Eligible(Room,2) && S.Eligible(Room,4));
    TestTrue(TEXT("Wrong pilot, token or retired map cannot consume the result"),
        !S.Relaunch(1,1,First) && !S.Relaunch(4,1,First) && !S.Relaunch(2,16,First) &&
        !S.Relaunch(2,2,FGuid::NewGuid()) && S.Room(Room).Run==First && S.Room(Room).bWon);
    TestTrue(TEXT("Leader starts exactly one new run"),S.Relaunch(2,2,First) && !S.Relaunch(2,2,First));
    const auto Second=S.Room(Room);
    TestTrue(TEXT("Same private group in correct seats"),Second.Run.IsValid() && Second.Run!=First &&
        Second.bPrivate && Second.Members.Num()==2 && Second.Members[0].Id==2 &&
        Second.Map==2 && !Second.Stage && S.Member(2).Lives==3 && S.Member(4).Lives==3);
    TestTrue(TEXT("Stale continue cannot retire a later result"),S.Finish(Room,false) &&
        !S.Relaunch(2,3,First) && S.Room(Room).Run==Second.Run && S.Regroup(2));
    TestTrue(TEXT("PIN kept, kick retained after succession"),!S.Join(3,Room,2,TEXT("007")) &&
        !S.Join(5,Room,2,TEXT("000")) && S.Join(5,Room,2,TEXT("007")));
    FFrontierSquad Restarted;
    if(!Restarted.Register(1,TEXT("Mira"))) return false;
    Restarted.RestorePenalty(1,S.Ban(1));
    Restarted.Tick(179);
    TestTrue(TEXT("Restart cannot bypass ban"),Restarted.Ban(1)==1 && !Restarted.Create(1,1,0));
    Restarted.Tick(1);
    TestTrue(TEXT("Ban ends on the boundary"),Restarted.Create(1,1,0));
    return true;
}
#endif
