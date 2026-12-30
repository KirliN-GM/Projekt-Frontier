#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierAffixes.h"
#include "FrontierArmory.h"
#include "FrontierData.h"
#include "FrontierWeaponClock.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierLootTest,"Frontier.Data.ScaledLoot",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierLootTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    using FrontierPersonalLoot::EClaim;
    using namespace FrontierAffixes;
    FFrontierData Data;
    FString Error;
    if (!TestTrue(TEXT("Campaign and all six classes"),Data.Load(Error) &&
        Data.Classes.Num()==FrontierStash::RoleCount)) return false;

    const auto ReadBack=[](C* Save) -> C*
    {
        TArray<uint8> Bytes;
        if (!UGameplayStatics::SaveGameToMemory(Save,Bytes)) return nullptr;
        C* Reopened=Cast<C>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if (!Reopened || !Reopened->PrepareStash() || !Reopened->Valid()) return nullptr;
        Reopened->SlotBase=Save->SlotBase;
        return Reopened;
    };
    // Full histogram per active map, with the original threat bonus.
    for (int32 Position=1;Position<=FrontierMissions::Count;++Position)
    {
        const int32 Map=FrontierMissions::Id(Position);
        int32 Counts[6]={};
        for (int32 Ticket=0;Ticket<10000;++Ticket)
            ++Counts[FrontierStash::Tier(Ticket,Map,1,8)];
        const bool Major=Map%10==0;
        if (!TestTrue(TEXT("Milestone minimum is rare, without flattening higher rarities"),
            Counts[0]==(Major?0:1900) && Counts[1]==(Major?0:5252) &&
            Counts[2]==(Major?8852:1700) && Counts[3]==780 && Counts[4]==302 && Counts[5]==66)) return false;
    }

    // Real ledger + serialization exercise both existing profiles and new
    // extractions. A template upgrade only affects future copies.
    for (const int32 Map:{10,20})
    for (const bool Solo:{false,true})
    {
        auto* Career=C::NewSimulatedProfile();
        if (Solo && !Career->CompletePriorForTests(Map)) return false;
        FrontierPersonalLoot::FExtraction Win;
        Win.Map=Map;
        Win.Players=Solo?1:3;
        Win.Role=1;
        Win.XP=17;
        Win.Credits=340;
        Win.bEligible=true;
        const FFrontierSoloRun Sample{1,0,100.,120.};
        const auto Extract=[&](C* Pilot)
        {
            Win.Match=FGuid::NewGuid().ToString();
            return Pilot->Settle(Pilot->OwnerId(),Win,{},Solo,Solo?&Sample:nullptr);
        };
        TGuardValue<int32> Both(FrontierPersonalLoot::ForcedGearMask,3);
        if (!TestTrue(TEXT("New milestone extraction awards at least a blue chest"),
            Extract(Career)==EClaim::Granted && Career->MapReward(Map,Solo) &&
            Career->MapReward(Map,Solo)->Grade>=2)) return false;
        auto& Blueprint=Career->FirstRewards.FindChecked(C::RewardSlot(Map,Solo?C::ERewardMode::Solo:C::ERewardMode::Coop));
        Blueprint.Models={TEXT("Vektor"),TEXT("armor-1-0")};
        const int32 At=Career->Items.Num();
        const auto Previous=Career->Items.Last();
        for (int32 Grade=0;Grade<=5;++Grade)
        {
            Blueprint.Grade=Grade;
            auto* Loaded=ReadBack(Career);
            if (!Loaded || !Loaded->MapReward(Map,Solo)) return false;
            const auto& Kept=*Loaded->MapReward(Map,Solo);
            const int32 Floor=FMath::Max(2,Grade);
            if (!TestTrue(TEXT("Only the template minimum changes, not rolls, XP, currencies or existing gear"),
                Kept.Grade==Floor && Kept.BonusSeed==Blueprint.BonusSeed && Kept.Models==Blueprint.Models &&
                Kept.XP==Blueprint.XP && Kept.Credits==Blueprint.Credits && Kept.Premium==Blueprint.Premium &&
                Kept.Materials==Blueprint.Materials && Kept.Small==Blueprint.Small && Kept.Large==Blueprint.Large &&
                Loaded->Items.Num()==At && Loaded->Items.Last().InstanceId==Previous.InstanceId &&
                Loaded->Items.Last().Grade==Previous.Grade && Loaded->PaidMatches.Num()==Career->PaidMatches.Num())) return false;
            if (!TestTrue(TEXT("Replay after migration pays the elevated grade once, with its normal affixes"),
                Extract(Loaded)==EClaim::Granted &&
                Loaded->Settle(Loaded->OwnerId(),Win,{},Solo,Solo?&Sample:nullptr)==EClaim::AlreadyClaimed &&
                Loaded->Items.Num()==At+2 && Loaded->Items[At].Grade==Floor && Loaded->Items.Last().Grade==Floor &&
                Loaded->Items[At].BonusCount()==Floor-1 && Loaded->Items.Last().BonusCount()==Floor-1 &&
                Loaded->Items[At].SourceMap==Map && Loaded->Items.Last().SourceMap==Map)) return false;
        }
    }
    AddInfo(TEXT("FRONTIER_MILESTONE_LOOT PASS maps=10,20 modes=2 legacy=24 tickets=200000"));

    // Exercise the same catalog, grant, equipment and stat pipeline as the game.
    // Hold affixes constant to isolate the map multiplier from other modifiers.
    for (int32 Role=0;Role<Data.Classes.Num();++Role)
    {
        auto* Profile=C::NewSimulatedProfile();
        Profile->Tracks[Role].Level=35;
        const FString ArmorId=FString::Printf(TEXT("armor-0-%d"),FrontierStash::ArmorWeights[Role]);
        const FString WeaponId=FrontierStash::Starters[Role];
        FFrontierMapReward Reward;
        Reward.Models={WeaponId,ArmorId,TEXT("Magazine-002")};
        Reward.BonusSeed=0x5D93CC17u;
        int32 Trials=0;
        for (int32 G=0;G<6;++G)
        {
            Reward.Grade=G;
            float PriorHit=0.f,PriorArmor=0.f;
            for (int32 Position=1;Position<=FrontierMissions::Count;++Position)
            {
                const int32 Map=FrontierMissions::Id(Position);
                Reward.SourceMap=Map;
                const int32 At=Profile->Items.Num();
                if (!TestTrue(TEXT("Three valid catalog models"),Profile->GrantModels(Reward))) return false;
                const auto& W=Profile->Items[At];
                const auto& A=Profile->Items[At+1];
                const auto& M=Profile->Items[At+2];
                if (!TestTrue(TEXT("Only armor and weapons receive 0/0/1/2/3/4 bonuses"),
                    W.SourceMap==Map && A.SourceMap==Map && M.SourceMap==Map &&
                    W.BonusCount()==Count(G) && A.BonusCount()==Count(G) && !M.BonusCount() &&
                    !W.ScaleLabel(false).IsEmpty() && !A.ScaleLabel(true).IsEmpty() &&
                    !M.ScaleLabel(false).IsEmpty() && W.BonusLabel(-1,true).IsEmpty() &&
                    A.BonusLabel(Count(G),false).IsEmpty())) return false;
                for (int32 I=0;I<Count(G);++I)
                    if (!TestTrue(TEXT("Readable bilingual bonus labels"),
                        !W.BonusLabel(I,true).IsEmpty() && !W.BonusLabel(I,false).IsEmpty() &&
                        !A.BonusLabel(I,true).IsEmpty() && !A.BonusLabel(I,false).IsEmpty())) return false;
                const auto Base=Data.Classes[Role];
                auto Gun=Base,Plate=Base,Part=Base;
                if (!TestTrue(TEXT("Higher map increases base damage and armor without changing the model"),
                    Profile->Inspect(Role,W,Gun) && Profile->Inspect(Role,A,Plate) && Profile->Inspect(Role,M,Part) &&
                    Gun.Hit>PriorHit && Plate.Armor>PriorArmor && Part.Capacity>Base.Capacity &&
                    FrontierWeaponClock::Valid(Role,Gun) && Gun.HP==Part.HP && Gun.Speed==Part.Speed &&
                    Gun.Duration==Part.Duration && Gun.Cooldown==Part.Cooldown)) return false;
                PriorHit=Gun.Hit;
                PriorArmor=Plate.Armor;
                Profile->Items.SetNum(At);
                ++Trials;
            }
        }
        if (!TestEqual(TEXT("Every map and grade per class"),Trials,6*FrontierMissions::Count)) return false;
        Reward.SourceMap=10;
        Reward.Grade=3;
        const int32 Pick=Profile->Items.Num();
        if (!TestTrue(TEXT("Store an epic drop"),Profile->GrantModels(Reward) && Profile->Store() &&
            Profile->ToggleItem(Role,Pick+1) && Profile->ToggleItem(Role,Pick+2))) return false;
        auto Preview=Data.Classes[Role],Live=Preview;
        if (!TestTrue(TEXT("Equip epic weapon"),Profile->PreviewLoadout(Role,Pick,Preview) &&
            Profile->ToggleItem(Role,Pick))) return false;
        Profile->ApplyLoadout(Role,Live);
        auto* Reopened=ReadBack(Profile);
        if (!TestTrue(TEXT("Serialization preserves preview, equipment, map and affixes"),
            Reopened && Reopened->EquippedAt(Role,0)==Pick &&
            Reopened->Items[Pick].SourceMap==10 && Reopened->Items[Pick].BonusSeed!=0 &&
            Reopened->Items[Pick].BonusSeed==Profile->Items[Pick].BonusSeed &&
            Reopened->Items[Pick+1].BonusLabel(0,false)==Profile->Items[Pick+1].BonusLabel(0,false) &&
            FrontierWeaponClock::Matches(Live,Preview) && Live.HP==Preview.HP && Live.Armor==Preview.Armor &&
            Live.Duration==Preview.Duration && Live.Cooldown==Preview.Cooldown && Live.Speed==Preview.Speed)) return false;
        Reopened->Items[Pick].SourceMap=FrontierMissions::Retired;
        if (!TestFalse(TEXT("Reject forged source map"),Reopened->Valid())) return false;
    }

    // Inject known blueprints into a volatile first chest to make the replay
    // and v5 migration assertions independent of the random item count.
    auto* Save=C::NewSimulatedProfile();
    FrontierPersonalLoot::FExtraction Mission;
    Mission.Map=1;
    const FFrontierSoloRun RunStats{1,0,400.,114.};
    Mission.Role=0;
    Mission.Players=1;
    Mission.bEligible=true;
    Mission.Match=FGuid::NewGuid().ToString();
    if (!TestTrue(TEXT("First chest"),Save->Settle(Save->OwnerId(),Mission,{},true,&RunStats)==EClaim::Granted)) return false;
    auto& Snapshot=Save->FirstRewards.FindChecked(C::RewardSlot(1,C::ERewardMode::Solo));
    Snapshot.Grade=5;
    Snapshot.Models={TEXT("Horizon"),TEXT("armor-1-1"),TEXT("Magazine-002")};
    const int32 Start=Save->Items.Num();
    Mission.Match=FGuid::NewGuid().ToString();
    if (!TestTrue(TEXT("First map can pay mythic items and modules at level one"),
        Save->Settle(Save->OwnerId(),Mission,{},true,&RunStats)==EClaim::Granted &&
        Save->Items[Start].BonusCount()==4 && Save->Items[Start+1].BonusCount()==4 &&
        !Save->Items[Start+2].BonusCount() && Save->Items[Start].RequiredLevel==35 &&
        !Save->CanEquip(0,Start))) return false;
    auto* Restored=ReadBack(Save);
    Mission.Match=FGuid::NewGuid().ToString();
    if (!TestTrue(TEXT("Replay with a different mission ID survives reload"),
        Restored && Restored->Settle(Restored->OwnerId(),Mission,{},true,&RunStats)==EClaim::Granted &&
        Restored->Items.Num()==Start+6)) return false;
    for (int32 I=Start;I<Start+3;++I)
    {
        const auto& A=Restored->Items[I];
        const auto& B=Restored->Items[I+3];
        if (!TestTrue(TEXT("Independent serials, preserved map power and affixes"),
            A.InstanceId!=B.InstanceId && A.SourceMap==B.SourceMap && A.BonusSeed==B.BonusSeed &&
            A.BonusLabel(3,true)==B.BonusLabel(3,true))) return false;
    }
    Save->Version=5;
    Snapshot.SourceMap=0;
    Snapshot.BonusSeed=0;
    for (auto& Item:Save->Items) { Item.SourceMap=0; Item.BonusSeed=0; }
    auto* Migrated=ReadBack(Save);
    auto* SecondRead=ReadBack(Save);
    if (!TestTrue(TEXT("Idempotent v5 migration preserves serials, does not invent an inventory source map"),
        Migrated && SecondRead && Migrated->Version==C::CurrentVersion &&
        Migrated->Items[Start].InstanceId==Save->Items[Start].InstanceId &&
        !Migrated->Items[Start].SourceMap && Migrated->Items[Start].BonusCount()==4 &&
        Migrated->Items[Start].BonusSeed==SecondRead->Items[Start].BonusSeed &&
        Migrated->MapReward(1,true) && SecondRead->MapReward(1,true) &&
        Migrated->MapReward(1,true)->SourceMap==1 && Migrated->MapReward(1,true)->BonusSeed!=0 &&
        Migrated->MapReward(1,true)->BonusSeed==SecondRead->MapReward(1,true)->BonusSeed)) return false;
    AddInfo(FString::Printf(TEXT("FRONTIER_SCALED_LOOT PASS tiers=%d map_grade_class=%d affixes=22 migration=5 replay=1"),
        FrontierMissions::Count*10000,FrontierMissions::Count*6*Data.Classes.Num()));
    return true;
}
#endif
