#include "FrontierMVP.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierMVPTest,"Frontier.Data.MVP",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)

bool FFrontierMVPTest::RunTest(const FString&)
{
    using FrontierMVP::FEntry;
    using FrontierMVP::Select;
    using FrontierMVP::EffectiveDamage;
    const auto Near=[](double A,double B) { return std::abs(A-B)<1.e-7; };
    const double NaN=std::numeric_limits<double>::quiet_NaN();
    const double Infinity=std::numeric_limits<double>::infinity();

    const FEntry Solo{7,18.,2.,0.};
    TestTrue(TEXT("Solo winner"),Select(&Solo,1).Id==7 && Near(Select(&Solo,1).Score,100.));
    TestTrue(TEXT("Missing roster or invalid count"),!Select(nullptr,1).Id && !Select(&Solo,0).Id &&
        !Select(&Solo,-1).Id && !Select(&Solo,4).Id);
    const FEntry Invalid[]={{0,10.},{-1,20.},{2,999.,1.,3.,false}};
    TestTrue(TEXT("No eligible claimant"),!Select(Invalid,3).Id);
    const FEntry Idle[]={{9},{3},{7}};
    TestTrue(TEXT("Zero activity yields one stable ID"),Select(Idle,3).Id==3 && Select(Idle,3).Score==0.);

    FEntry Squad[]={{1,900.,0.,0.},{8,100.,2.,0.},{3,0.,0.,0.}};
    TestTrue(TEXT("Missing support reweights remaining 75 points"),
        Select(Squad,3).Id==1 && Near(Select(Squad,3).Score,54.));
    Squad[1].Team=20.;
    const auto Winner=Select(Squad,3);
    TestTrue(TEXT("Objectives and team play can overtake damage"),
        Winner.Id==8 && Near(Winner.Score,59.5) && Winner.Damage==100. &&
        Winner.Objectives==2. && Winner.Team==20.);
    Squad[2]={3,100000.,100000.,100000.,false};
    TestTrue(TEXT("Forfeit excluded from both rank and totals"),
        Select(Squad,3).Id==8 && Near(Select(Squad,3).Score,59.5));

    const FEntry TiedTeam[]={{2,9.,1.,0.},{4,0.,5.,1.}};
    const FEntry TiedObjectives[]={{3,5.,0.,0.},{9,1.,1.,0.}};
    const FEntry TiedId[]={{17,2.,4.,8.},{5,2.,4.,8.}};
    TestTrue(TEXT("Equal points prefer team work"),Select(TiedTeam,2).Id==4 && Near(Select(TiedTeam,2).Score,50.));
    TestTrue(TEXT("Equal points and support prefer objectives"),Select(TiedObjectives,2).Id==9);
    TestTrue(TEXT("Equal contributions prefer lower stable ID"),Select(TiedId,2).Id==5);
    FEntry Fragments[]={{8,20.},{3,55.},{8,45.}};
    TestTrue(TEXT("One account keeps its combined credit"),Select(Fragments,3).Id==8 && Select(Fragments,3).Damage==65.);
    Fragments[0].Eligible=false;
    TestTrue(TEXT("A disqualified identity cannot reappear in another seat"),
        Select(Fragments,3).Id==3 && Near(Select(Fragments,3).Score,100.));

    const FEntry Raw[]={{4,70.,0.,1.},{3,20.,1.,6.},{1,10.,3.,2.}};
    for (int I=0; I<3; ++I)
    {
        for (int J=0; J<3; ++J)
        {
            if (J==I) continue;
            const FEntry Permuted[]={Raw[I],Raw[J],Raw[3-I-J]};
            const auto Result=Select(Permuted,3);
            TestTrue(TEXT("All six seat orders produce the same winner and score"),
                Result.Id==4 && Near(Result.Score,31.5+25./9.));
        }
    }

    const FEntry BadValues[]={{5,NaN,1.,-100.},{8,Infinity,-2.,NaN}};
    TestTrue(TEXT("Only positive finite categories count"),
        Select(BadValues,2).Id==5 && Near(Select(BadValues,2).Score,100.) &&
        Select(BadValues,2).Damage==0. && Select(BadValues,2).Team==0.);
    const double Huge=(std::numeric_limits<double>::max)();
    const FEntry Large[]={{1,Huge},{2,Huge}};
    TestTrue(TEXT("Finite extreme totals do not overflow"),Near(Select(Large,2).Score,50.));

    TestTrue(TEXT("Armor and HP reduced in the same shot"),EffectiveDamage(100.,50.,90.,0.)==60.);
    TestTrue(TEXT("No bonus for overkill or a depleted target"),
        EffectiveDamage(5.,2.,-400.,-60.)==7. && EffectiveDamage(0.,0.,-50.,0.)==0.);
    TestTrue(TEXT("No credit for healing, transfer or invalid state"),
        EffectiveDamage(3.,4.,4.,4.)==0. && EffectiveDamage(5.,4.,9.,0.)==0. &&
        EffectiveDamage(100.,0.,NaN,0.)==0. && EffectiveDamage(100.,Infinity,0.,0.)==0.);
    FEntry Pilot{7};
    FrontierMVP::AddDamage(Pilot,100.,10.,100.,5.);
    FrontierMVP::AddDamage(Pilot,100.,5.,-300.,0.);
    Pilot.Eligible=false;
    FrontierMVP::AddDamage(Pilot,20.,0.,0.,0.);
    TestTrue(TEXT("Accrue actual damage only until forfeit"),Pilot.Damage==110.);
    return !HasAnyErrors();
}
#endif
