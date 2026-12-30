#include "FrontierDisengage.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierDisengageTest,"Frontier.Data.Disengage",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierDisengageTest::RunTest(const FString&)
{
    using namespace FrontierDisengage;
    for(int32 Hz:{10,15,30,60,90,120,144})
    {
        const float Step=1.f/Hz;
        FClock Clock;
        float HP=37.f,Armor=0.f;
        for(int32 Frame=0;Frame<5*Hz-1;++Frame)
            if(Clock.Restore(HP,Armor,95.f,19.f,Step,true,false))
                return TestTrue(TEXT("No premature reset"),false);
        TestTrue(TEXT("Restores at five simulated seconds"),
            Clock.Restore(HP,Armor,95.f,19.f,Step,true,false) && HP==95.f && Armor==19.f);
        Armor=0.f;
        for(int32 Frame=0;Frame<15*Hz;++Frame)
        {
            if(Frame% (4*Hz)==0) Clock.Contact();
            if(Clock.Restore(HP,Armor,95.f,19.f,Step,true,false))
                return TestTrue(TEXT("Ranged fire keeps the guard engaged"),false);
        }
        TestFalse(TEXT("Suspension cannot drain grace"),Clock.Expired(80.,true,false));
        TestFalse(TEXT("One ally maintains contact"),Clock.Expired(Step,true,true));
        TestEqual(TEXT("New contact clears interrupted retreat"),Clock.Idle,0.);
        Clock.Contact();
        TestTrue(TEXT("Party wipe bypasses pending contact"),
            Clock.Restore(HP,Armor,95.f,19.f,0.,false,true) && Armor==19.f);
        Armor=HP=0.f;
        TestFalse(TEXT("Dead enemies stay dead"),Clock.Restore(HP,Armor,95.f,19.f,0.,false,true));
        HP=1.f;
        TestTrue(TEXT("Unarmoured enemies gain no armour"),
            Clock.Restore(HP,Armor,95.f,0.f,0.,false,false) && HP==95.f && Armor==0.f);
        TestFalse(TEXT("A full enemy cannot retrigger recovery"),Clock.Restore(HP,Armor,95.f,0.f,0.,false,false));
    }
    TestEqual(TEXT("No MVP farming after disengagement"),
        Credit(100.,50.,-1.)+Credit(100.,70.,50.)+Credit(70.,28.,50.)+Credit(100.,0.,28.),100.);
    return true;
}

// Use the actual spawned mission, scaled guard caps, party slots and collision
// scene. Mutations are confined to a transient test world that exits this tick.
void AFrontierPilot::VerifyDisengage()
{
    if(!bCheckRun || !Career || !Career->IsTransientCareer() || !HasMissionAuthority() ||
        Link || bPractice || PilotGear->Life<=0 || CanRecordCareer())
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_DISENGAGE FAIL setup"));
        return;
    }
    auto& M=*Shared;
    const FVector Near=Feet(),Far=Near+FVector(25000.,0.,0.);
    const float Original=PilotGear->Life;
    int32 Checks=0,Errors=0;
    const auto Check=[&](bool OK,const TCHAR* Label)
    {
        ++Checks;
        if(!OK)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_DISENGAGE FAIL map=%d check=%d %s"),M.MapId,Checks,Label);
        }
    };
    const auto SimulateRetreat=[&](int32 Steps)
    {
        for(int32 I=0;I<Steps;++I) RecoverEnemies(.1f);
    };
    const auto Exercise=[&](FVector& At,float& HP,float& Armor,float FullHP,float FullArmor,
                             FrontierDisengage::FClock& Clock)
    {
        Check(FullHP>0 && FullArmor>=0,TEXT("valid spawn cap"));
        PilotGear->Life=Original;
        HP=.5f*FullHP;
        Armor=0;
        At=Near;
        SimulateRetreat(65);
        Check(HP==.5f*FullHP && Armor==0,TEXT("active encounter"));
        At=Far;
        SimulateRetreat(45);
        Clock.Contact();
        SimulateRetreat(45);
        Check(HP==.5f*FullHP && Armor==0,TEXT("a hit interrupts disengagement"));
        SimulateRetreat(6);
        Check(HP==FullHP && Armor==FullArmor,TEXT("retreat restores the scaled pools"));
        HP=.5f*FullHP;
        Armor=0;
        At=Near;
        PilotGear->Life=0;
        if(CoopSize()>1)
        {
            M.Crew.Seat[1].At=Near;
            Check(CoopAllyAlive(1),TEXT("alive squad member"));
            SimulateRetreat(65);
            Check(HP==.5f*FullHP && Armor==0,TEXT("no reset while ally fights"));
            for(int32 I=1;I<CoopSize();++I) M.Crew.Seat[I].At=Far;
            SimulateRetreat(50);
            Check(HP==FullHP && Armor==FullArmor,TEXT("whole living team retreats"));
            HP=.5f*FullHP;
            Armor=0;
            for(int32 I=1;I<CoopSize();++I)
            {
                M.Crew.Seat[I].At=Near;
                M.Crew.Seat[I].HP=0;
            }
        }
        Clock.Contact();
        RecoverEnemies(0.f);
        Check(HP==FullHP && Armor==FullArmor,TEXT("wipe in melee, no waiting for respawn"));
        HP=Armor=0;
        SimulateRetreat(60);
        Check(HP==0 && Armor==0,TEXT("dead stays dead"));
        PilotGear->Life=Original;
        for(int32 I=1;I<CoopSize();++I) M.Crew.Seat[I].HP=1.f;
    };
    if(M.bShip)
    {
        auto& Ship=M.Patrol;
        Check(Ship.Guards.Num()>=2,TEXT("ship roster"));
        for(int32 Index:{0,Ship.Guards.Num()-1})
        {
            if(!Ship.Guards.IsValidIndex(Index)) continue;
            auto& G=Ship.Guards[Index];
            Ship.Current=G.Post.Sector;
            Ship.Regent.Phase=3;
            Exercise(G.Location,G.HP.Life,G.HP.Armor,G.MaxHP,G.MaxArmor,G.Disengage);
            if(G.Post.Sector==4) Check(Ship.Regent.Phase==1,TEXT("regent phase reset"));
        }
    }
    else
    {
        auto& Arena=M.Field;
        if(M.Survival.Active)
            Check(!M.Survival.Portals.IsEmpty() && Arena.SpawnSurvivorFoe(*this),TEXT("survival spawn"));
        auto* Mob=Arena.Agents.FindByPredicate([](const auto& A){return !A.Boss && A.HP>0;});
        Check(Mob!=nullptr,TEXT("field roster"));
        if(Mob)
        {
            const float Limit=Mob->HP;
            float Embedded=0.f;
            Exercise(Mob->Feet,Mob->HP,Embedded,Limit,0.f,Mob->Disengage);
        }
        if(!M.Survival.Active)
        {
            Check(Arena.Agents.IsValidIndex(Arena.Leader),TEXT("boss exists"));
            if(Arena.Agents.IsValidIndex(Arena.Leader))
            {
                auto& A=Arena.Agents[Arena.Leader];
                auto& D=M.Duel;
                M.bCheckpoint=true;
                A.Action=true;
                A.Phase=D.Phase=3;
                Exercise(A.Feet,D.HP,D.Armor,D.MaxHP,D.MaxArmor,A.Disengage);
                Check(!A.Action && A.Phase==1 && D.Phase==1,TEXT("discard stale telegraphs and phases"));
            }
        }
    }
    if(auto* Person=M.Member(ActiveAccount()))
    {
        const double Initial=Person->Contribution.Damage;
        const FString Id=TEXT("QA_Disengage");
        M.RecordHit(ActiveAccount(),Id,100.,50.,50.);
        M.BreakContact(Id);
        M.RecordHit(ActiveAccount(),Id,100.,50.,50.);
        M.RecordHit(ActiveAccount(),Id,50.,50.,0.);
        Check(Person->Contribution.Damage==Initial+100.,TEXT("no duplicate MVP damage"));
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_DISENGAGE %s map=%d crew=%d survival=%d checks=%d errors=%d"),
        Errors?TEXT("FAIL"):TEXT("PASS"),M.MapId,CoopSize(),int32(M.Survival.Active),Checks,Errors);
}
#endif
