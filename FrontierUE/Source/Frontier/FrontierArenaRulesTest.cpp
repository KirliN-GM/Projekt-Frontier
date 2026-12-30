#include "FrontierArenaRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierArenaRulesTest,"Frontier.Data.ArenaRules",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierArenaRulesTest::RunTest(const FString& Parameters)
{
    using namespace FrontierArena;
    const FGuid Pilot(1,2,3,4),OtherPilot(5,6,7,8);
    int32 Rolls=0,Rounds=0;
    for(int32 Size:{1,3,5})
    {
        FParty Squad;
        Squad.Pick=Sites;
        TestTrue(TEXT("form party"),Squad.Roll(Pilot,Size,0,6));
        for(int32 K=1;K<=128;++K)
        {
            const FParty Before=Squad;
            if(!Squad.Roll(Pilot,Size,K%6,6) || Squad.Owner!=Pilot || Squad.Allies[0]!=Pilot ||
                Squad.Roles[0]!=K%6 || Squad.Last==Before.Last || Squad.Pick!=Sites ||
                Squad.Last<1 || Squad.Last>FrontierArenas::Count || Squad.Size!=Size)
            {
                AddError(TEXT("rematch lost the pilot, size, mode, role or drew the previous arena"));
                return false;
            }
            for(int32 I=0;I<Size*2;++I)
            {
                if(Squad.Roles[I]<0 || Squad.Roles[I]>=6) { AddError(TEXT("invalid class"));return false; }
                if(I>0 && I%2==0)
                {
                    if(Squad.Roles[I]!=Before.Roles[I] || !Squad.Allies[I/2].IsValid() ||
                       Squad.Allies[I/2]!=Before.Allies[I/2])
                    {
                        AddError(TEXT("ally or ally role changed on rematch"));
                        return false;
                    }
                    for(int32 J=0;J<I/2;++J) TestTrue(TEXT("different teammates"),Squad.Allies[I/2]!=Squad.Allies[J]);
                }
            }
            const int32 Picked=DrawMode(EMode::Random);
            TestTrue(TEXT("random resolves to a playable mode"),Picked>=Flags && Picked<=Deathmatch);
            ++Rolls;
        }
        const FParty Before=Squad;
        TestFalse(TEXT("invalid pilot"),Squad.Roll(FGuid(),Size,0,6));
        TestFalse(TEXT("unsupported team size"),Squad.Roll(Pilot,4,0,6));
        TestFalse(TEXT("negative role"),Squad.Roll(Pilot,Size,-1,6));
        TestFalse(TEXT("unknown role"),Squad.Roll(Pilot,Size,6,6));
        TestTrue(TEXT("rejected changes leave roster untouched"),Squad.Owner==Before.Owner &&
                 Squad.Last==Before.Last && Squad.Size==Before.Size && Squad.Roles[0]==Before.Roles[0]);
        TestTrue(TEXT("change of pilot"),Squad.Roll(OtherPilot,Size,2,6));
        for(int32 I=0;I<Size;++I)TestTrue(TEXT("fresh identities on owner change"),Squad.Allies[I]!=Before.Allies[I]);
        const int32 NewSize=Size==5?3:5;
        TestTrue(TEXT("team size change"),Squad.Roll(OtherPilot,NewSize,4,6));
        TestTrue(TEXT("new size and owner match"),Squad.Size==NewSize && Squad.Allies[0]==OtherPilot);
        for(int32 I=0;I<NewSize;++I)TestTrue(TEXT("complete resized party"),Squad.Allies[I].IsValid());
    }

    // Reject malformed snapshots before applying them to the scoreboard.
    FBoard Valid;
    Valid.Mode=Flags;Valid.Id=30;Valid.Carrier[0]=9;Valid.Carrier[1]=0;
    TestTrue(TEXT("valid flag snapshot"),Valid.Valid(10));
    TestFalse(TEXT("stale 5v5 carrier in a duel"),Valid.Valid(2));
    auto Reject=[&](const TCHAR* Name,auto Amend)
    {
        FBoard Changed=Valid;
        Amend(Changed);
        TestFalse(Name,Changed.Valid(10));
    };
    Reject(TEXT("ally carrying own flag"),[](FBoard& B){B.Carrier[0]=2;});
    Reject(TEXT("unresolved random mode"),[](FBoard& B){B.Mode=0;});
    Reject(TEXT("mode changed after selection"),[](FBoard& B){B.Pick=Deathmatch;});
    Reject(TEXT("carriers in sector mode"),[](FBoard& B){B.Mode=Centre;});
    Reject(TEXT("unknown arena"),[](FBoard& B){B.Id=31;});
    Reject(TEXT("uninitialised arena"),[](FBoard& B){B.Id=0;});
    Reject(TEXT("fifth burst bit"),[](FBoard& B){B.Bursts=16;});
    Reject(TEXT("fourth capture site"),[](FBoard& B){B.Contested=8;});
    Reject(TEXT("third faction"),[](FBoard& B){B.Owner[0]=2;});
    Reject(TEXT("capture beyond one hundred"),[](FBoard& B){B.Progress[2]=-101;});
    Reject(TEXT("excess time"),[](FBoard& B){B.Time=181;});

    struct FRow
    {
        int32 HP=100,Lives=3;
        bool Online=true;
        FVector Feet=FVector::ZeroVector;
        FVector At() const {return Feet;}
    };
    for(int32 N=1;N<=FrontierArenas::Count;++N)
    {
        FMatch Match;
        Match.Layout.Build(N);
        const auto& L=Match.Layout;
        for(int32 Size:{1,3,5})
        for(int32 Team:{0,1})
        for(int32 Mode=int32(Flags);Mode<=int32(Deathmatch);++Mode)
        {
            const int32 Opp=1-Team,Count=2*Size;
            const FString Case=FString::Printf(TEXT("map %d, %dv%d, team %d, mode %d: "),N,Size,Size,Team,Mode);
            FRow Players[10];
            for(int32 J=0;J<Count;++J)Players[J].Feet=L.Spawn(J%2,J/2);
            for(float& V:Match.Capture)V=0.f;
            for(float& H:Match.Held)H=0.f;
            FBoard Board;
            Board.Id=uint8(N);
            Board.Mode=uint8(DrawMode(Mode));
            Board.Pick=uint8(Mode);
            const int32 Hero=Count-2+Team,Rival=Count-2+Opp;
            FRow& A=Players[Hero];
            FRow& B=Players[Rival];
            double Elapsed=0.;
            auto Step=[&](float Dt)
            {
                Elapsed+=Dt;
                const int32 Result=Match.Tick(Board,Players,Count,Dt,Elapsed);
                if(!Board.Valid(Count)) AddError(Case+TEXT("invalid snapshot after tick"));
                return Result;
            };
            TestTrue(Case+TEXT("correct mode on first tick"),Step(.25f)==-1 && Board.Mode==Mode && Board.Time==180);
            TestTrue(Case+TEXT("whole second countdown"),Step(.75f)==-1 && Board.Time==179);
            if(Mode==Flags)
            {
                A.Feet=L.Flag(Opp)+FVector(0,FlagRadius+1.,0);
                TestTrue(Case+TEXT("out of reach"),Step(.25f)==-1 && Board.Carrier[Opp]==-1);
                A.Feet=L.Flag(Opp);
                B.Feet=L.Flag(Team);
                TestTrue(Case+TEXT("simultaneous theft"),Step(.25f)==-1 &&
                         Board.Carrier[Opp]==Hero && Board.Carrier[Team]==Rival);
                A.Feet=L.Flag(Team);
                B.Feet=L.Flag(Opp);
                TestTrue(Case+TEXT("must recover own flag"),Step(.25f)==-1 && Board.Score[0]==0 && Board.Score[1]==0);
                B.HP=0;
                TestTrue(Case+TEXT("dead carrier returns flag"),Step(.25f)==-1 &&
                         Board.Carrier[0]==-1 && Board.Carrier[1]==-1 && Board.Score[Team]==1);
                A.Feet=L.Flag(Opp);
                Step(.25f);
                A.Online=false;
                TestTrue(Case+TEXT("disconnect returns flag"),Step(.25f)==-1 && Board.Carrier[Opp]==-1);
                A.Online=true;
                for(int32 Goal=2;Goal<=FlagGoal;++Goal)
                {
                    A.Feet=L.Flag(Opp);
                    TestTrue(Case+TEXT("new flag pickup"),Step(.25f)==-1 && Board.Carrier[Opp]==Hero);
                    A.Feet=L.Flag(Team);
                    TestTrue(Case+TEXT("return scores once"),Step(.25f)==(Goal==FlagGoal?Team:-1) &&
                             Board.Score[Team]==Goal && Board.Score[Opp]==0 && Board.Time>0);
                }
            }
            else if(Mode==Centre)
            {
                A.Feet=L.Point(0);
                Step(.5f);
                TestTrue(Case+TEXT("side sites disabled"),Board.Owner[0]==-1 && Board.Progress[0]==0);
                A.Feet=L.Point(1);
                B.Feet=A.Feet;
                Step(.5f);
                TestTrue(Case+TEXT("opponents block capture"),Board.Contested==2 && Board.Progress[1]==0);
                B.Lives=0;
                for(int32 I=0;I<10;++I)Step(.25f);
                TestTrue(Case+TEXT("centre captured"),Board.Owner[1]==Team &&
                         Board.Progress[1]==(Team?-100:100) && Board.Contested==0);
                const float Saved=Match.Held[Team];
                B.Lives=1;
                Step(.5f);
                TestTrue(Case+TEXT("contested centre freezes timer"),Board.Contested==2 && Match.Held[Team]==Saved);
                B.Online=false;
                int32 Result=-1;
                for(int32 I=0;I<=SectorGoal*4 && Result<0;++I)Result=Step(.25f);
                TestTrue(Case+TEXT("ninety seconds of control wins"),Result==Team &&
                         Board.Score[Team]==SectorGoal && Board.Score[Opp]==0 && Board.Time>0);
            }
            else if(Mode==Sites)
            {
                A.Feet=L.Point(0);
                B.Feet=L.Point(2);
                for(int32 I=0;I<10;++I)Step(.25f);
                TestTrue(Case+TEXT("split control"),Board.Score[0]==1 && Board.Score[1]==1 &&
                         Board.Owner[0]==Team && Board.Owner[2]==Opp);
                A.Feet=L.Point(2);
                Step(.5f);
                TestTrue(Case+TEXT("contested C"),Board.Contested==4 && Board.Owner[2]==Opp);
                B.Feet=L.Spawn(Opp,0);
                for(int32 I=0;I<11;++I)Step(.25f);
                TestTrue(Case+TEXT("neutral before transfer"),Board.Owner[2]==-1 && Board.Score[Opp]==0);
                for(int32 I=0;I<10;++I)Step(.25f);
                TestTrue(Case+TEXT("control switches sides"),Board.Owner[2]==Team && Board.Score[Team]==2);
                A.Feet=L.Point(1);
                for(int32 I=0;I<10;++I)Step(.25f);
                A.Feet=L.Spawn(Team,0);
                TestTrue(Case+TEXT("all sites do not end early"),Step(float(Duration-Elapsed-.25))==-1 &&
                         Board.Score[Team]==3 && Board.Time==1);
                TestTrue(Case+TEXT("majority when time runs out"),Step(.25f)==Team && Board.Time==0);
                Board.Owner[0]=int8(Opp);Board.Owner[1]=-1;
                TestTrue(Case+TEXT("held time breaks equal final scores"),Step(0.f)==Team);
                Match.Held[0]=Match.Held[1];
                TestTrue(Case+TEXT("equal time and scores draw"),Step(0.f)==2);
            }
            else
            {
                // Eliminations are assigned by the authority. The board decides
                // the winner and never awards a frag just for occupying a site.
                A.Feet=L.Point(1);
                Board.Score[Team]=7;Board.Score[Opp]=6;
                TestTrue(Case+TEXT("no early win on frags"),Step(178.75f)==-1 && Board.Time==1 &&
                         Board.Score[Team]==7 && Board.Owner[1]==-1);
                TestTrue(Case+TEXT("frag leader wins"),Step(.25f)==Team && Board.Time==0);
                Board.Score[Opp]=7;
                TestTrue(Case+TEXT("frag draw and clock clamped"),Step(1.f)==2 && Board.Time==0);
            }
            ++Rounds;
        }
    }
    TestEqual(TEXT("30 yards, 3 sizes, 2 sides, 4 modes"),Rounds,720);
    AddInfo(FString::Printf(TEXT("FRONTIER_RULES_QA rounds=%d rematches=%d"),Rounds,Rolls));
    return true;
}
#endif
