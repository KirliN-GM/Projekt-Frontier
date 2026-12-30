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
    FString Output=TEXT("map,role,stage,trials,within3,deaths,bossDeaths,small,large,shots,force,seconds,bossSeconds,exposed,completed,atLimit,netBossDamage,bossPool\n");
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
        // Corresponding array cells get the same map, role, exposure, seed,
        // starting inventory and aim policy. Only the talent mask changes.
        struct FAttempt
        {
            uint32 Seed;
            float Skill;
            bool Assisted,Won;
            int32 Deaths;
            double Damage,Seconds;
        };
        FAttempt Results[Stages][Model::Roles][Trials]{};
        for(int32 Role=0;Role<Model::Roles;++Role)
        for(int32 Stage=0;Stage<Stages;++Stage)
        {
            if(Stage>=5 && !FrontierMilestone::IsMap(Id)) continue;
            auto& Kit=Outfits[Stage][Role];
            if(Stage) Kit.pressure=Curve::Resolve(Id,*Accounts[Stage][Role],Role,0,false);
            int32 Deaths=0,BossDeaths=0,Small=0,Large=0,Shots=0,WithinThree=0;
            double Elapsed=0.,BossSeconds=0.,NetDamage=0.;
            int32 Completed=0;
            for(int32 Trial=0;Trial<Trials;++Trial)
            {
                // A fixed initial stock of four small kits and one large kit matches
                // the real UE route bot. Alternate assisted and manual aim.
                Model::RNG Stream(20261230u^(uint32(Trial/2+1)*0x9E3779B9u)^uint32(Id*45139));
                const float Skill=.08f+.9f*Stream.unit();
                const uint32 Seed=Stream.next();
                const bool Assisted=Trial%2==0;
                Model::Run Battle(Mission,Role,1,Seed,Skill,Outfits[Stage],Assisted,true,false,Exposed);
                auto& Player=Battle.a[0];
                Player.stock[0]=Player.stock[1]=2;
                Player.stock[2]=1;
                Player.initial=5;
                const bool Won=Battle.run();
                const auto& M=Player.m;
                if(!Player.valid || M.small+M.large+Player.stock[0]+Player.stock[1]+Player.stock[2]!=5 ||
                    M.small>4 || M.large>1 || M.hits>M.shots || M.shots<=0 ||
                    !FMath::IsFinite(M.bossDmg) || M.bossDmg<0. || M.bossDmg>double(Mission.life)+Mission.armor+1. ||
                    (!Won && M.deaths()!=Model::ResearchLimit) ||
                    (Won && (M.jobs!=Zone.ObjectivesPL.Num() || M.arena<=0.f ||
                        FMath::Abs(M.bossDmg-Mission.life-Mission.armor)>1.f)))
                {
                    AddError(FString::Printf(TEXT("Invalid pressure run map=%d role=%d stage=%d trial=%d exposed=%d won=%d jobs=%d dmg=%.4f pool=%.4f deaths=%d shots=%d"),
                        Id,Role,Stage,Trial,int32(Exposed),int32(Won),M.jobs,M.bossDmg,Mission.life+Mission.armor,M.deaths(),M.shots));
                    return false;
                }
                Results[Stage][Role][Trial]={Seed,Skill,Assisted,Won,M.deaths(),M.bossDmg,M.arena};
                NetDamage+=M.bossDmg;
                Completed+=int32(Won);
                ++Count;
                Completions[Stage]+=int32(Won);
                WithinThree+=int32(Won && M.deaths()<3);
                Deaths+=M.deaths(); BossDeaths+=M.boss;
                Small+=M.small; Large+=M.large; Shots+=M.shots;
                Elapsed+=M.elapsed; BossSeconds+=M.arena;
            }
            Lost[Stage]+=Deaths;
            BossLoss[Stage]+=BossDeaths;
            Cleared[Stage]+=WithinThree;
            Output+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.4f,%.2f,%.2f,%d,%d,%d,%.4f,%.4f\n"),
                Id,Role,Stage,Trials,WithinThree,Deaths,BossDeaths,Small,Large,Shots,
                Kit.pressure.Force,Elapsed,BossSeconds,int32(Exposed),Completed,Trials-Completed,
                NetDamage,double(Mission.life)+Mission.armor);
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
            // A wipe now restores the entire boss. Forty deaths censor a
            // failed run, they no longer purchase a guaranteed victory. A
            // weaker kit may spend less time at the boss just by dying on
            // patrol. Compare times only where BOTH won. All attempts,
            // including failures, count towards wins, deaths and net damage.
            for(int32 Trained:{3,7})
            {
                const int32 Base=Trained==3?5:6;
                int32 Gained=0,LostWins=0,Joint=0,Fewer=0,More=0;
                double DeltaHP=0.,JointBase=0.,JointTrained=0.;
                for(int32 Role=0;Role<Model::Roles;++Role)
                {
                    int32 Before=0,After=0;
                    for(int32 Trial=0;Trial<Trials;++Trial)
                    {
                        const auto& A=Results[Base][Role][Trial];
                        const auto& B=Results[Trained][Role][Trial];
                        if(A.Seed!=B.Seed || A.Skill!=B.Skill || A.Assisted!=B.Assisted)
                        {
                            AddError(TEXT("Unpaired campaign pressure inputs"));
                            return false;
                        }
                        Before+=int32(A.Won);
                        After+=int32(B.Won);
                        Gained+=int32(!A.Won && B.Won);
                        LostWins+=int32(A.Won && !B.Won);
                        Fewer+=int32(B.Deaths<A.Deaths);
                        More+=int32(B.Deaths>A.Deaths);
                        DeltaHP+=B.Damage-A.Damage;
                        if(A.Won && B.Won)
                        {
                            ++Joint;
                            JointBase+=A.Seconds;
                            JointTrained+=B.Seconds;
                        }
                    }
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_TALENT_ROLE map=%d exposed=%d stage=%d role=%d n=%d wins=%d/%d failed=%d"),
                        Id,int32(Exposed),Trained,Role,Trials,Before,After,Trials-After);
                    if(!Exposed && Trained==7)
                        TestTrue(TEXT("Each trained veteran role can win a majority of standard runs"),After>Trials/2);
                }
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_TALENT_PAIRS map=%d exposed=%d stage=%d gained=%d lost=%d fewer=%d more=%d netDelta=%.2f joint=%d seconds=%.2f/%.2f"),
                    Id,int32(Exposed),Trained,Gained,LostWins,Fewer,More,DeltaHP,Joint,JointBase,JointTrained);
                TestTrue(TEXT("Training wins more matched trials and converts more in three lives"),
                    Gained>LostWins && Cleared[Trained]>Cleared[Base]);
                TestTrue(TEXT("Training reduces total deaths and helps more attempts than it hurts"),
                    Lost[Trained]<Lost[Base] && Fewer>More);
                TestTrue(TEXT("Training removes more non-duplicated boss HP and armour"),DeltaHP>0.);
                if(!Exposed)
                    TestTrue(TEXT("Training shortens paired successful standard encounters"),
                        Joint>0 && JointTrained<JointBase);
            }
            if(!Exposed)
                TestTrue(TEXT("At least 90 percent of trained veterans complete standard runs within the cap"),
                    Completions[7]*10>=9*Trials*Model::Roles);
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
