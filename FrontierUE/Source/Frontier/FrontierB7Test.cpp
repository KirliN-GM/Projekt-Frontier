#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierData.h"
#include "FrontierFirstAid.h"
#include "FrontierTraining.h"
#include "FrontierWeaponClock.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Run on the shipping catalog and real in-memory careers. The native harness
// consumes the final approved stats, including any balance or catalog change.
// No SaveGame file is read or written. Only the aggregate build sheet leaves UE.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierB7Test,"Frontier.Data.B7",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

// The in-world route and paired trials share one fixture, restricted to throwaway careers.
bool UFrontierCareer::EquipTrial(int32 Role,int32 Tier)
{
    auto* Profile=this;
    if(!IsTransientCareer() || !Tracks.IsValidIndex(Role) || Tier<0 || Tier>8) return false;
    constexpr const TCHAR* Veterans[]={TEXT("Polaris"),TEXT("Strix"),TEXT("Volt"),
        TEXT("Prism"),TEXT("Rampart"),TEXT("Rook")};
    static_assert(UE_ARRAY_COUNT(Veterans)==FrontierStash::RoleCount);
    // Historical tiers 0/1 remain byte-compatible with the original B7 export.
    // 6 duplicates the level 11 green kit without talents. 7/8 are paired
    // level 18 rare kits, with no talents / all nine points invested.
    const bool Untrained=Tier==6 || Tier==7;
    const bool Green=Tier==4 || Tier==6;
    const bool Modded=Tier==5 || Tier>=7;
    const int32 Level=Tier>=7?18:Tier>=2?11:Tier?15:1;
    const int32 Pieces=Tier==2?0:(Tier==0 || Tier==3)?2:6;
    const int32 PlateGrade=Green?1:Pieces==6?2:0;
    const int32 Weight=FrontierStash::ArmorWeights[Role];
    auto& Track=Profile->Tracks[Role];
    Track.Level=Level;
    if (Tier)
    {
        // A legal warehouse for the 15 owned items, no combat research.
        Profile->SiteLevels={1,1,0,0,0,0};
        Profile->Studies.Init(0,FrontierStash::RoleCount);
        for (int32 Slot:{0,0,1,1,3,3,4,4,2})
        {
            if (Untrained || !FrontierTraining::Free(Level,Track.Talents)) break;
            if (!Profile->Train(Role,Slot)) return false;
        }
    }
    if (!FrontierTraining::Valid(Level,Track.Talents) || (Untrained?Track.Talents!=0:FrontierTraining::Free(Level,Track.Talents)!=0)) return false;

    auto Equip=[&](const FString& Id,int32 Slot,int32 Grade,int32 Source)
    {
        const auto* Pick=UFrontierCareer::Library(Grade).FindByPredicate(
            [&](const FFrontierItem& I){return I.Id==Id;});
        if (!Pick || Pick->Slot()!=Slot || !Pick->FitsClass(Role) || Pick->RequiredLevel>Level)
        {
            return false;
        }
        const int32 Index=Profile->Items.Add(*Pick);
        auto& Copy=Profile->Items[Index];
        Copy.InstanceId=FString::Printf(TEXT("b7-%d-%d"),Role,Slot);
        Copy.SourceMap=Source;
        if (Source && Grade>=2 && (Slot==0 || Slot>=FrontierStash::ArmorBase))
            Copy.BonusSeed=0x9E3779B9u+uint32(Slot+Role*23);
        if (!Profile->ToggleItem(Role,Index) || Profile->EquippedAt(Role,Slot)!=Index)
        {
            return false;
        }
        return true;
    };
    const int32 Source=Tier>=7?17:Modded?9:Green?5:0;
    if (Pieces==6 && !Equip(Veterans[Role],0,2,Green?8:Source)) return false;
    if ((Tier==1 || Modded) && (!Equip(TEXT("Magazine-002"),3,2,Source) ||
        !Equip(TEXT("Grip-009"),4,2,Source))) return false;
    for (int32 Type=0;Type<Pieces;++Type)
        if (!Equip(FString::Printf(TEXT("armor-%d-%d"),Type,Weight),FrontierStash::ArmorBase+Type,PlateGrade,Source))
            return false;

    SmallLeft=SmallRight=2;
    LargeKits=1;
    return ValidStash();
}

bool FFrontierB7Test::RunTest(const FString&)
{
    FFrontierData Data;
    FString Error;
    if (!Data.Load(Error) || Data.Classes.Num()!=FrontierStash::RoleCount)
    {
        AddError(FString(TEXT("Missing B7 campaign data "))+Error);
        return false;
    }

    FString Output=TEXT("tier,role,level,talents,weapon,grade,weight,pieces,modules,hp,armor,hit,rate,capacity,reload,range,speed,duration,cooldown\n");
    for (int32 Tier=0;Tier<2;++Tier)
    for (int32 Role=0;Role<Data.Classes.Num();++Role)
    {
        auto* Profile=UFrontierCareer::NewSimulatedProfile();
        if (!TestTrue(TEXT("Isolated profile"),Profile && Profile->IsTransientCareer() &&
            Profile->Tracks.IsValidIndex(Role))) return false;

        if (!TestTrue(TEXT("Legal B7 loadout"),Profile->EquipTrial(Role,Tier))) return false;
        const int32 Grade=Tier?2:0, Level=Tier?15:1, Pieces=Tier?6:2;
        const int32 Weight=FrontierStash::ArmorWeights[Role];
        const auto& Track=Profile->Tracks[Role];
        auto Kit=Data.Classes[Role];
        Profile->ApplyLoadout(Role,Kit);
        const int32 Gun=Profile->EquippedAt(Role,0);
        if (!TestTrue(TEXT("Server-approved loadout"),Profile->ValidStash() &&
            Profile->Items.IsValidIndex(Gun) && Profile->Items[Gun].Id==Kit.Weapon &&
            Profile->Items[Gun].Grade==Grade && FrontierWeaponClock::Valid(Role,Kit) &&
            Kit.HP>Data.Classes[Role].HP && Kit.Armor>=Data.Classes[Role].Armor)) return false;

        // Test actual debit, clamping, and replay for each pocket separately.
        Profile->SmallLeft=Profile->SmallRight=Profile->LargeKits=1;
        const FGuid Run=FGuid::NewGuid();
        for (int32 Slot=0;Slot<3;++Slot)
        {
            using FrontierPersonalLoot::EClaim;
            float Life=Kit.HP*(Slot==1?.8f:.1f);
            const float Expected=FrontierFirstAid::After(Slot,Life,Kit.HP);
            const auto Spend=[&](){return Profile->SpendKit(Profile->OwnerId(),Run,Slot+1,Slot,Life,Kit.HP);};
            if (!TestTrue(TEXT("Single actual kit debit per accepted action"),
                Spend()==EClaim::Granted && Life==Expected && Profile->Kits(Slot)==0 &&
                Spend()==EClaim::AlreadyClaimed && Life==Expected && Profile->Kits(Slot)==0)) return false;
        }
        Output+=FString::Printf(TEXT("%d,%d,%d,%d,%s,%d,%d,%d,%d,%.9g,%.9g,%.9g,%.9g,%d,%.9g,%.9g,%.9g,%.9g,%.9g\n"),
            Tier,Role,Level,Track.Talents,*Kit.Weapon,Grade,Weight,Pieces,Tier?2:0,
            Kit.HP,Kit.Armor,Kit.Hit,Kit.Rate,Kit.Capacity,Kit.Reload,Kit.Range,Kit.Speed,Kit.Duration,Kit.Cooldown);
    }
    const FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("B7/Approved.csv"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    if (!TestTrue(TEXT("Export B7 stats"),FFileHelper::SaveStringToFile(Output,*Path,
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))) return false;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_B7_EXPORT %s"),*FPaths::ConvertRelativePathToFull(Path));
    return true;
}
#endif
