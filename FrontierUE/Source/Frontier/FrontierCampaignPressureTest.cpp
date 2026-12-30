#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierB7Model.h"
#include "FrontierColony.h"
#include "FrontierData.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCampaignPressureTest,"Frontier.Data.CampaignPressure",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierCampaignPressureTest::RunTest(const FString&)
{
    namespace Curve=FrontierCampaignPressure;
    namespace Model=FrontierB7;

    FFrontierData Data;
    FString Problem;
    if(!Data.Load(Problem) || Data.Classes.Num()!=Model::Roles)
    {
        AddError(TEXT("Missing pressure trial data ")+Problem);
        return false;
    }

    // Same career level, skills, armour weight and role in each paired test.
    // 0=no added solo pressure, 1=bare, 2=two common, 3=green + rare gun, 4=rare + two modules.
    // 5=kit 3 with no talents, 6/7=identical veteran rare kits with zero/nine points.
    constexpr int32 Stages=8, Trials=32;
    constexpr int32 Profiles[Stages]={3,2,3,4,5,6,7,8};
    Model::Kit Outfits[Stages][Model::Roles]{};
    UFrontierCareer* Accounts[Stages][Model::Roles]{};
    for(int32 Role=0;Role<Model::Roles;++Role)
    for(int32 Stage=0;Stage<Stages;++Stage)
    {
        auto* Profile=UFrontierCareer::NewSimulatedProfile();
        Accounts[Stage][Role]=Profile;
        if(!Profile || !Profile->EquipTrial(Role,Profiles[Stage]) || !Profile->ValidStash())
        {
            AddError(FString::Printf(TEXT("Invalid campaign fixture role=%d stage=%d"),Role,Stage));
            return false;
        }
        auto Stats=Data.Classes[Role];
        Profile->ApplyLoadout(Role,Stats);
        const auto& Track=Profile->ForRole(Role);
        const float Expected=Stage==1?0.f:Stage==3 || Stage==5?.82f:Stage==4 || Stage>=6?.91f:.14f;
        const int32 Lv=Stage>=6?18:11;
        const bool Untrained=Stage==5 || Stage==6;
        if(!TestTrue(TEXT("Approved level, equipment and talents"),Track.Level==Lv &&
            FrontierTraining::Valid(Lv,Track.Talents) &&
            (Untrained ? Track.Talents==0 : FrontierTraining::Free(Lv,Track.Talents)==0) &&
            FrontierWeaponClock::Valid(Role,Stats) &&
            FMath::IsNearlyEqual(Curve::Coverage(*Profile,Role),Expected,.00001f))) return false;
        auto& Outfit=Outfits[Stage][Role];
        Outfit.role=Role; Outfit.level=Track.Level; Outfit.talents=Track.Talents;
        Outfit.hp=Stats.HP; Outfit.armor=Stats.Armor; Outfit.hit=Stats.Hit; Outfit.rate=Stats.Rate;
        Outfit.capacity=Stats.Capacity; Outfit.reload=Stats.Reload; Outfit.range=Stats.Range;
        Outfit.speed=Stats.Speed; Outfit.duration=Stats.Duration; Outfit.cooldown=Stats.Cooldown;
    }

    float Last=1.f;
    for(int32 Ord=1;Ord<=FrontierMissions::Count;++Ord)
    {
        const int32 Id=FrontierMissions::Id(Ord);
        const auto Bare=Curve::Solo(Id,0.f);
        if(!TestTrue(TEXT("Pressure rises in campaign order without a gap after 15"),
            Ord<=2?Bare.Force==1.f:Bare.Force>Last)) return false;
        Last=Bare.Force;
        const auto& Pilot=*Accounts[2][1];
        for(int32 Crew=0;Crew<=3;++Crew)
        {
            const auto Outside=Curve::Resolve(Id,Pilot,1,Crew,!Crew);
            if(!TestTrue(TEXT("Survival and co-op retain the existing cadence and attack power"),
                Outside.Impact(114.f)==114.f && Outside.Impact(15.f)==15.f &&
                Outside.Recovery==1.f && Outside.AlertCm==1550.f)) return false;
        }
        if(!TestTrue(TEXT("A single amplified attack is bounded, all six plates help"),
            Bare.Impact(36.f)<=72.f && Bare.Recovery>=.79f && Bare.AlertCm<=2200.f &&
            (Ord<=2 || (Curve::Solo(Id,Curve::Plate(0)*2).Force>Curve::Solo(Id,Curve::Plate(1)*6).Force &&
             Curve::Solo(Id,Curve::Plate(1)*6).Force>Curve::Solo(Id,Curve::Plate(2)*6).Force)))) return false;
    }
    TestTrue(TEXT("Retired map bypasses solo curve"),Curve::Solo(16,0.f).Force==1.f);
    FString Output=TEXT("map,role,stage,trials,within3,deaths,bossDeaths,small,large,shots,force,seconds,bossSeconds,exposed\n");
    int32 Count=0;
    // Pair each idealised encounter with the historical B7 exposure arm.
    // It models an extra 1.8 s per six spent regaining aim during combat,
    // a greater chance of failing to strafe and fewer successful rolls.
    for(const bool Exposed:{false,true})
    for(int32 Id:{9,10,11,14,15,17,18,19,20})
    {
        Model::Mission Mission;
        Mission.id=Id;
        const auto& Zone=Data.Maps[Id-1];
        Mission.life=Zone.HP;
        Mission.armor=Zone.Armor;
        FrontierEncounters::FPopulation Guards(Id);
        for(int32 Sector=0;Sector<FrontierEncounters::Finals[Id-1].Sectors-1;++Sector)
        {
            const auto Positions=FFrontierColony::Posts(Id,Sector);
            for(int32 I=0;I<Positions.Num();++I)
            {
                const bool High=Positions[I].Z>220.;
                const int32 Chosen=FrontierEncounters::Preferred(Id,Sector+1,I,Positions.Num());
                const int32 Kind=Guards.Select(Chosen,Id>=12 && High);
                Mission.solo.push_back({Kind,Sector,int(Mission.solo.size()),float(Positions[I].X),High});
            }
        }
        for(const auto Seconds:FFrontierColony::ObjectiveHolds(Id)) Mission.objectives.push_back(Seconds);
        if(!TestTrue(TEXT("Mission built from actual patrol and objective data"),
            !Mission.solo.empty() && !Mission.objectives.empty() &&
            int32(Mission.objectives.size())==Zone.ObjectivesPL.Num())) return false;

        int32 Lost[Stages]{},Cleared[Stages]{},BossLoss[Stages]{},Completions[Stages]{};
        double Arena[Stages]{};
        for(int32 Role=0;Role<Model::Roles;++Role)
        for(int32 Stage=0;Stage<Stages;++Stage)
        {
            if(Stage>=5 && !FrontierMilestone::IsMap(Id)) continue;
            auto& Kit=Outfits[Stage][Role];
            if(Stage) Kit.pressure=Curve::Resolve(Id,*Accounts[Stage][Role],Role,0,false);
            int32 Deaths=0,BossDeaths=0,Small=0,Large=0,Shots=0,WithinThree=0;
            double Elapsed=0.,BossSeconds=0.;
            for(int32 Trial=0;Trial<Trials;++Trial)
            {
                // A fixed initial stock of four small kits and one large kit matches
                // the real UE route bot. Alternate assisted and manual aim.
                Model::RNG Stream(20261230u^(uint32(Trial/2+1)*0x9E3779B9u)^uint32(Id*45139));
                const float Skill=.08f+.9f*Stream.unit();
                Model::Run Battle(Mission,Role,1,Stream.next(),Skill,Outfits[Stage],Trial%2==0,true,false,Exposed);
                auto& Player=Battle.a[0];
                Player.stock[0]=Player.stock[1]=2;
                Player.stock[2]=1;
                Player.initial=5;
                const bool Won=Battle.run();
                const auto& M=Player.m;
                if(!Player.valid || M.small+M.large+Player.stock[0]+Player.stock[1]+Player.stock[2]!=5 ||
                    M.small>4 || M.large>1 || M.hits>M.shots || M.shots<=0 ||
                    (!Won && M.deaths()!=Model::ResearchLimit) ||
                    (Won && (M.jobs!=Zone.ObjectivesPL.Num() || M.arena<=0.f ||
                        FMath::Abs(M.bossDmg-Mission.life-Mission.armor)>1.f)))
                {
                    AddError(FString::Printf(TEXT("Invalid pressure run map=%d role=%d stage=%d trial=%d exposed=%d won=%d jobs=%d dmg=%.4f pool=%.4f deaths=%d shots=%d"),
                        Id,Role,Stage,Trial,int32(Exposed),int32(Won),M.jobs,M.bossDmg,Mission.life+Mission.armor,M.deaths(),M.shots));
                    return false;
                }
                ++Count;
                Completions[Stage]+=int32(Won);
                WithinThree+=int32(Won && M.deaths()<3);
                Deaths+=M.deaths(); BossDeaths+=M.boss;
                Small+=M.small; Large+=M.large; Shots+=M.shots;
                Elapsed+=M.elapsed; BossSeconds+=M.arena;
            }
            Lost[Stage]+=Deaths;
            BossLoss[Stage]+=BossDeaths;
            Arena[Stage]+=BossSeconds;
            Cleared[Stage]+=WithinThree;
            Output+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.4f,%.2f,%.2f,%d\n"),
                Id,Role,Stage,Trials,WithinThree,Deaths,BossDeaths,Small,Large,Shots,
                Kit.pressure.Force,Elapsed,BossSeconds,int32(Exposed));
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_PRESSURE map=%d n=%d deaths=%d/%d/%d/%d/%d within3=%d/%d/%d/%d/%d exposed=%d"),
            Id,Trials*Model::Roles,Lost[0],Lost[1],Lost[2],Lost[3],Lost[4],
            Cleared[0],Cleared[1],Cleared[2],Cleared[3],Cleared[4],int32(Exposed));
        TestTrue(TEXT("With starter gear, more deaths than before and more than a full suit"),
            Lost[2]>Lost[0] && Lost[2]>Lost[3] && Lost[2]>Lost[4]);
        TestTrue(TEXT("Tracking loss still leaves a benefit to wearing a full suit"),
            Cleared[3]>Cleared[2] && Cleared[4]>=Cleared[3]);
        if(FrontierMilestone::IsMap(Id))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_COLOSSUS_B7 map=%d exposed=%d n=%d deaths0_6=%d/%d deaths0_9=%d/%d clears9=%d"),
                Id,int32(Exposed),Trials*Model::Roles,BossLoss[5],BossLoss[3],BossLoss[6],BossLoss[7],Completions[7]);
            TestTrue(TEXT("Both trained builds spend less time fighting the same giant"),
                Arena[3]<Arena[5] && Arena[7]<Arena[6]);
            TestTrue(TEXT("Veteran field kit completes every run inside the research limit"),
                Completions[7]==Trials*Model::Roles);
            TestTrue(TEXT("Training on the same kit reduces boss deaths"),
                BossLoss[3]<BossLoss[5] && BossLoss[7]<BossLoss[6]);
        }
        if(!Exposed)
            TestTrue(TEXT("Most pilots with rare gear can finish in three lives"),
                Cleared[4]>Trials*Model::Roles/2);
    }
    const FString Location=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("B7/Pressure.csv"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Location),true);
    TestTrue(TEXT("Export campaign comparisons"), FFileHelper::SaveStringToFile(Output,*Location,
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_PRESSURE_TOTAL samples=%d file=%s"),Count,
        *FPaths::ConvertRelativePathToFull(Location));
    return true;
}
#endif
