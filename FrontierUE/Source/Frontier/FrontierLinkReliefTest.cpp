#include "FrontierLink.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierLinkReliefTest,"Frontier.A3.Contributions",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierLinkReliefTest::RunTest(const FString&)
{
    FFrontierLink Link;
    auto& World=Link.World;
    Link.Expedition=Link.Authority=true;
    Link.Now=12.;
    World.Run=FGuid::NewGuid();
    World.Joined=World.Count=3;
    World.Route.ReadyMask=7;
    for(int32 I=0;I<3;++I)
    {
        auto& S=Link.Seats[I];
        S.Owner=FGuid::NewGuid();
        S.Key=FGuid::NewGuid();
        S.Last=Link.Now;
        S.ReadyToPlay=true;
        World.Rows[I].HP=100;
    }
    const auto Original=Link.Seats[1].Key;
    Link.ChooseLeader();
    TestTrue(TEXT("Leader selected from active seats"),World.Leader==1 && Link.Replaceable());
    World.Route.Gear=1;
    TestFalse(TEXT("Equipment-locked seats cannot be replaced"),Link.Replaceable());
    World.Route.Gear=0;
    Link.Vacate(0);
    TestTrue(TEXT("No phantom ready, no reassignment of another pilot"), World.Vacant==1 &&
        World.Route.ReadyMask==6 && !Link.Seats[0].Key.IsValid() && World.Leader==2 &&
        Link.Seats[1].Key==Original && Link.Seats[1].ReadyToPlay);
    World.Vacant=0;
    World.Started=1;
    World.Rows[0].Online=1;
    World.Rows[0].HP=100;
    Link.Seats[0].Last=Link.Now;
    Link.Seats[0].Key=FGuid::NewGuid();
    Link.Seats[0].Owner=FGuid::NewGuid();
    Link.Vacate(1);
    TestTrue(TEXT("Combat seats are immutable"),!Link.Replaceable() && !World.Vacant && Link.Seats[1].Key==Original);
    Link.Seats[1].Last=Link.Now-1;
    Link.ChooseLeader();
    TestTrue(TEXT("Silence transfers leadership but retains ownership, lives and eligibility"),
        World.Leader==1 && Link.AwaitingReturn() && !Link.Seats[1].Departed &&
        Link.Seats[1].Key==Original && World.Rows[1].Lives==3);
    Link.Seats[1].Last=Link.Now;
    Link.ChooseLeader();
    TestTrue(TEXT("Reconnect does not displace the new leader"),World.Leader==1 && !Link.AwaitingReturn());
    Link.ExtractionFrame=20;
    Link.ExtractionLimit=Link.Now+30.;
    for(int32 I=0;I<3;++I) Link.Seats[I].Seen=I==1?19:20;
    TestTrue(TEXT("Final settlement waits for the surviving pilot"),Link.AwaitingReturn());
    Link.Now=Link.ExtractionLimit-.001;
    Link.Seats[1].Last=Link.Now;
    TestFalse(TEXT("Late snapshot still has the full reconnect grace"),Link.ExtractionStalled(1));
    Link.Now=Link.ExtractionLimit;
    for(int32 I=0;I<3;++I) Link.Seats[I].Last=Link.Now;
    TestTrue(TEXT("Stale acknowledgements cannot hold other pilots indefinitely"),
        Link.ExtractionStalled(1) && !Link.ExtractionStalled(0));
    World.Rows[1].Lives=0;
    TestFalse(TEXT("Departed spectator never blocks the personal awards"),Link.ExtractionStalled(1) || Link.AwaitingReturn());
    World.Rows[1].Lives=3;
    Link.Seats[1].Seen=20;
    TestFalse(TEXT("Everyone has the last state"),Link.AwaitingReturn());
    auto& Boss=World.Rows[FFrontierLink::Max];
    Boss.HP=90;
    Boss.Armor=30;
    Link.Ledger.Remaining[0]=120;
    const float Opening[]={40,0,0};
    const float Shares[]={0,300,0};
    Link.CreditStrike(FFrontierLink::Max,Opening,40,40);
    Link.CreditStrike(FFrontierLink::Max,Opening,40,40);
    TestTrue(TEXT("Replaying an already damaged phase gives no extra points"),
        Link.Ledger.Players[0].Damage==40 && Link.Ledger.Remaining[0]==80);
    Link.CreditStrike(FFrontierLink::Max,Shares,300,300);
    Link.CreditStrike(FFrontierLink::Max,Shares,300,300);
    const auto& Players=Link.Ledger.Players;
    TestTrue(TEXT("The finisher earns the remaining damage after regeneration"),
        Players[0].Damage==40 && Players[1].Damage==80 && Players[2].Damage==0);
    Link.Ledger.Remaining[1]=120;
    auto& Guard=World.Rows[FFrontierLink::Max+1];
    Guard.HP=90; Guard.Armor=30;
    const float Volley[]={100,200,0};
    Link.CreditStrike(FFrontierLink::Max+1,Volley,300,300);
    TestTrue(TEXT("Overkill is shared proportionally between concurrent hits"),
        Players[0].Damage==80 && Players[1].Damage==160);
    Link.Ledger.Players[0].Goals=3;
    Link.Ledger.Players[0].Support=100;
    Link.Ledger.Players[2].Goals=2;
    Link.Ledger.Players[2].Support=.5;
    World.Rows[2].Lives=0;
    TestTrue(TEXT("Observer leaves with their result intact"), Link.DepartSeat(2) && World.Rows[2].Lives==0);
    TestTrue(TEXT("Forfeit cannot erase a life or emit two departures"), Link.DepartSeat(0) &&
        Link.DepartSeat(0) && World.Rows[0].Lives==3 && !World.Rows[0].Online && Link.HostExits==1 &&
        World.Leader==2 && !Link.AwaitingReturn());
    Link.CloseLedger();
    TestTrue(TEXT("Voluntary forfeiter excluded, observer eligible for objectives and support"), World.MVP==3);
    Link.Ledger.Players[1].Goals=100;
    Link.Ledger.Players[1].Support=100;
    Link.CloseLedger();
    TestTrue(TEXT("Replay cannot change the award"),World.MVP==3);
    return true;
}
#endif
