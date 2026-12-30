#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierEquipmentOddsTest,"Frontier.Data.EquipmentOdds",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierEquipmentOddsTest::RunTest(const FString&)
{
    using namespace FrontierPersonalLoot;
    using C=UFrontierCareer;
    // Exact distribution, no probabilistic thresholds or flaky seeds.
    int32 Outcomes[4]={};
    for (int32 A=0;A<100;++A)
        for (int32 W=0;W<100;++W)
        {
            const auto Draw=DrawGear(A,W);
            ++Outcomes[int32(Draw.Armor)+2*int32(Draw.Weapon)];
        }
    if (!TestTrue(TEXT("Independent 90/90, including neither and both"),
        Outcomes[0]==100 && Outcomes[1]==900 && Outcomes[2]==900 && Outcomes[3]==8100)) return false;

    auto* Pilot=C::NewSimulatedProfile();
    const auto Owner=Pilot->OwnerId();
    const auto Bad=FGuid::NewGuid();
    if (!TestTrue(TEXT("Reject invalid or ineligible training without reserving any receipt"),
        Pilot->SettleTraining(Owner,Bad,0,true,0,1)==EClaim::Failed &&
        Pilot->SettleTraining(Owner,Bad,0,true,31,5)==EClaim::Failed &&
        Pilot->SettleTraining(Owner,Bad,0,true,1,2)==EClaim::Failed &&
        Pilot->SettleTraining(Owner,Owner,0,true,1,1)==EClaim::Failed &&
        Pilot->SettleTraining(FGuid::NewGuid(),Bad,0,true,1,3)==EClaim::Failed &&
        Pilot->SettleTraining(Owner,Bad,INDEX_NONE,true,1,1)==EClaim::Failed &&
        Pilot->SettleTraining(Owner,Bad,0,false,1,1)==EClaim::Ineligible &&
        Pilot->FirstRewards.IsEmpty() && Pilot->PaidMatches.IsEmpty() && Pilot->Revision==0)) return false;
    for (int32 Mask=0;Mask<4;++Mask)
    {
        TGuardValue<int32> Draw(ForcedGearMask,Mask);
        TGuardValue<FString> NoSlot(Pilot->SlotBase,FString());
        const int32 Count=Pilot->Items.Num();
        if (!TestTrue(TEXT("All outcomes roll back on failed commit, including zero and two items"),
            Pilot->SettleTraining(Owner,Bad,1,true,1,1)==EClaim::Failed &&
            Pilot->SettlePvPMap(Owner,Bad,1,2,true,1,1)==EClaim::Failed &&
            Pilot->Items.Num()==Count && !Pilot->Tracks[1].Chests && !Pilot->Tracks[1].TrainingChests &&
            !Pilot->Tracks[1].PvPChests && !Pilot->Tracks[1].Experience && !Pilot->Credits && !Pilot->Materials[0] &&
            Pilot->PaidMatches.IsEmpty() && Pilot->FirstRewards.IsEmpty())) return false;
    }

    {
        TGuardValue<int32> TooMuchMoney(Pilot->Credits,MAX_int32-TrainingCredits+1);
        if (!TestTrue(TEXT("Overflowing credit payment consumes no receipt"),
            Pilot->SettleTraining(Owner,Bad,0,true,1,1)==EClaim::Failed && !Pilot->Revision &&
            !Pilot->Materials[0] && !Pilot->Tracks[0].Experience && Pilot->PaidMatches.IsEmpty())) return false;
    }
    {
        TGuardValue<int32> FullScrap(Pilot->Materials[0],MAX_int32-TrainingScrap+1);
        if (!TestTrue(TEXT("Overflowing scrap payment consumes no receipt"),
            Pilot->SettleTraining(Owner,Bad,0,true,1,1)==EClaim::Failed && !Pilot->Revision &&
            !Pilot->Credits && !Pilot->Tracks[0].Experience && Pilot->PaidMatches.IsEmpty())) return false;
    }
    const auto TotalXP=[](FFrontierCareerStats T)
    {
        int32 Total=T.Experience;
        while (T.Level>1) { --T.Level; Total+=T.Threshold(); }
        return Total;
    };
    if (!TestTrue(TEXT("Training pays half a competitive match, two scrap and basic currency only"),
        PvPXP==50 && 2*TrainingXP==PvPXP && TrainingCredits==100 && TrainingScrap==2)) return false;
    FGuid LastRun;
    int32 Receipts=0;
    for (int32 Map=1;Map<=30;++Map)
        for (int32 Size:{1,3,5})
            for (bool Training:{false,true})
            {
                const int32 Role=(Map+Size)%FrontierStash::RoleCount;
                const int32 Variant=Map%PvPCount;
                const int32 Mask=(Map+Size+int32(Training))%4;
                TGuardValue<int32> Draw(ForcedGearMask,Mask);
                const auto Stats=Pilot->ForRole(Role);
                const int32 At=Pilot->Items.Num();
                const int32 Cash=Pilot->Credits;
                auto ExpectedMaterials=Pilot->Materials;
                if (Training) ExpectedMaterials[0]+=TrainingScrap;
                LastRun=FGuid::NewGuid();
                const auto Outcome=Training ? Pilot->SettleTraining(Owner,LastRun,Role,true,Map,Size) :
                    Pilot->SettlePvPMap(Owner,LastRun,Role,Variant,true,Map,Size);
                const auto* Chest=Pilot->ArenaReward(Map,Size,Training);
                const auto& Now=Pilot->ForRole(Role);
                ++Receipts;
                if (!TestTrue(TEXT("Settlement pays class XP, basic currency and scrap in their correct modes"),
                    Outcome==EClaim::Granted && TotalXP(Now)-TotalXP(Stats)==(Training?TrainingXP:PvPXP) &&
                    Pilot->Credits==Cash+(Training?TrainingCredits:0) && Pilot->Materials==ExpectedMaterials &&
                    !Pilot->Premium && !Pilot->Fragments && !Pilot->SmallLeft && !Pilot->SmallRight &&
                    !Pilot->LargeKits && Pilot->FirstRewards.Num()==(Receipts+1)/2 && !Pilot->LastRecycled() &&
                    Now.Chests==Stats.Chests+int32(!Training) && Now.PvPChests==Stats.PvPChests+int32(!Training) &&
                    Now.TrainingChests==Stats.TrainingChests)) return false;
                if (Training)
                {
                    if (!TestTrue(TEXT("AI cannot mint chest, gear or template, including arena numbers 10 and 20"),
                        !Chest && Pilot->Items.Num()==At &&
                        !Pilot->FirstRewards.Contains(C::ArenaSlot(Map,Size,true)))) return false;
                }
                else
                {
                    if (!TestTrue(TEXT("Competitive PvP preserves each arena's first chest"),
                        Chest && Chest->Grade==PvPGrade && Chest->PvPVariant==Variant &&
                        Chest->Models.Num()==(Mask&1)+(Mask>>1) && Pilot->Items.Num()==At+Chest->Models.Num() &&
                        Chest->SourceMap==(Map==16?15:FMath::Min(Map,21)))) return false;
                    for (int32 I=0;I<Chest->Models.Num();++I)
                    {
                        const auto& Item=Pilot->Items[At+I];
                        const bool Armor=I==0 && (Mask&1);
                        if (!TestTrue(TEXT("Actual PvP still awards gear and exclusive armor"),
                            Item.Id==Chest->Models[I] && Item.Grade==PvPGrade && Item.SourceMap==Chest->SourceMap &&
                            Item.FitsClass(Role) && (Armor ? Item.ArmorType>=0 : Item.Slot()==0) &&
                            Item.Id.StartsWith(TEXT("PVP-"))==Armor &&
                            (!Armor || Item.ArmorType==Chest->PvPVariant))) return false;
                    }
                }
                if (!TestTrue(TEXT("Run receipt cannot be claimed in another arena, format, role or mode"),
                    Pilot->SettleTraining(Owner,LastRun,0,true,16,5)==EClaim::AlreadyClaimed &&
                    Pilot->SettlePvPMap(Owner,LastRun,2,3,true,30,1)==EClaim::AlreadyClaimed &&
                    Pilot->SettleSurvival(LastRun,Role,1)==EClaim::Failed &&
                    Pilot->PaidMatches.Num()==Receipts && Pilot->CurrentRevision()==Receipts)) return false;
            }
    if (!TestTrue(TEXT("No campaign progress for arena matches"),Receipts==180 && Pilot->LastUnlockedMap()==1 &&
        !Pilot->MapReward(1,true) && !Pilot->MapReward(16,false) && !Pilot->ArenaReward(31,1))) return false;

    // Arena 4, 1v1 rolls only armour. Emulate the pre-variant save format.
    auto& Legacy=Pilot->FirstRewards.FindChecked(C::ArenaSlot(4,1,false));
    Legacy.PvPVariant=INDEX_NONE;
    // Keep two historical practice chest formats in the file. Neither may be
    // exposed by ArenaReward, converted into an actual PvP chest, or re-granted.
    FFrontierMapReward Past;
    Past.Grade=PvPGrade;
    Past.SourceMap=1;
    Past.Models={TEXT("armor-1-0"),TEXT("Vektor")};
    Pilot->FirstRewards.Add(C::ArenaSlot(3,1,true),Past);
    Past.SourceMap=4;
    Past.PvPVariant=2;
    Past.Models[0]=PvPId(2,0);
    Pilot->FirstRewards.Add(C::ArenaSlot(4,1,true),Past);
    Pilot->Tracks[1].TrainingChests=2;
    Pilot->Tracks[1].Chests+=2;
    TArray<uint8> Image;
    if (!UGameplayStatics::SaveGameToMemory(Pilot,Image)) return false;
    auto* Reload=Cast<C>(UGameplayStatics::LoadGameFromMemory(Image));
    if (!TestTrue(TEXT("Reload all arena cells and recover historical armour-only chests"),
        Reload && Reload->PrepareStash() && Reload->Valid() && Reload->ArenaReward(4,1) &&
        Reload->ArenaReward(4,1)->PvPVariant==4 && Reload->FirstRewards.Num()==92 &&
        Reload->SettleTraining(Owner,LastRun,1,true,30,5)==EClaim::AlreadyClaimed &&
        Reload->SettlePvPMap(Owner,LastRun,1,2,true,30,5)==EClaim::AlreadyClaimed)) return false;
    Reload->SlotBase=Pilot->SlotBase;
    for (int32 Map=1;Map<=4;++Map)
    {
        const auto* First=Reload->ArenaReward(Map,1);
        if (!First) return false;
        const auto Snapshot=*First;
        const int32 At=Reload->Items.Num();
        TGuardValue<int32> OppositeDraw(ForcedGearMask,3-((Map+1)%4));
        const auto NewRun=FGuid::NewGuid();
        if (!TestTrue(TEXT("Rematch after reload pays exactly the first chest, even if both rolls missed"),
            Reload->SettlePvPMap(Owner,NewRun,5,0,true,Map,1)==EClaim::Granted &&
            Reload->Items.Num()==At+Snapshot.Models.Num() &&
            Reload->ArenaReward(Map,1)->PvPVariant==Snapshot.PvPVariant)) return false;
        for (int32 I=0;I<Snapshot.Models.Num();++I)
            if (!TestEqual(TEXT("Rematch model"),Reload->Items[At+I].Id,Snapshot.Models[I])) return false;

        const FGuid Repeat=FGuid::NewGuid();
        const auto Before=Reload->ForRole(1);
        const int32 Count=Reload->Items.Num();
        const int32 Credits=Reload->Credits;
        auto Materials=Reload->Materials;
        {
            TGuardValue<FString> NoSlot(Reload->SlotBase,FString());
            if (!TestTrue(TEXT("A failed bot settlement leaves old templates and balances intact"),
                Reload->Valid() && Reload->SettleTraining(Owner,Repeat,1,true,Map,1)==EClaim::Failed &&
                Reload->Credits==Credits && Reload->Materials==Materials &&
                TotalXP(Reload->ForRole(1))==TotalXP(Before))) return false;
        }
        Materials[0]+=TrainingScrap;
        if (!TestTrue(TEXT("Practice never pays out historical templates, even after restart"),
            Reload->SettleTraining(Owner,Repeat,1,true,Map,1)==EClaim::Granted &&
            Reload->SettleTraining(Owner,Repeat,1,true,Map,1)==EClaim::AlreadyClaimed &&
            Reload->SettlePvPMap(Owner,Repeat,5,0,true,Map,1)==EClaim::AlreadyClaimed &&
            !Reload->ArenaReward(Map,1,true) && Reload->FirstRewards.Num()==92 &&
            Reload->Credits==Credits+TrainingCredits && Reload->Materials==Materials &&
            Reload->Items.Num()==Count && TotalXP(Reload->ForRole(1))==TotalXP(Before)+TrainingXP &&
            Reload->ForRole(1).PvPChests==Before.PvPChests && Reload->ForRole(1).Chests==Before.Chests &&
            Reload->ForRole(1).TrainingChests==2 && Reload->Valid())) return false;
    }
    auto& Practice=Reload->FirstRewards.FindChecked(C::ArenaSlot(4,1,true));
    if (!TestTrue(TEXT("Legacy history is immutable and cannot be used via low-level PvP"),
        Practice.Models==Past.Models && Practice.PvPVariant==Past.PvPVariant &&
        Reload->ClaimPvP(TEXT("test-bypass"),1,2,true,C::ArenaSlot(4,1,true))==EClaim::Failed)) return false;
    Practice.Models={PvPId((Practice.PvPVariant+1)%PvPCount,0)};
    if (!TestFalse(TEXT("Reject mismatched PvP chest"),Reload->Valid())) return false;
    Practice.Models={PvPId(2,0),PvPId(2,0)};
    if (!TestFalse(TEXT("Reject two armour pieces in one training chest"),Reload->Valid())) return false;
    Practice.Models={TEXT("Magazine-002")};
    if (!TestFalse(TEXT("Reject a module in an arena template"),Reload->Valid())) return false;

    auto* Ladder=C::NewSimulatedProfile();
    auto& Track=Ladder->Tracks[0];
    const int32 Start=Ladder->Items.Num();
    Track.Experience=Track.Threshold()-TrainingXP;
    if (!TestTrue(TEXT("A training level-up is XP only, before any separate class issue"),
        Ladder->SettleTraining(Ladder->OwnerId(),FGuid::NewGuid(),0,true,20,5)==EClaim::Granted &&
        Track.Level==2 && !Track.Experience && Ladder->Items.Num()==Start && !Track.Chests &&
        !Track.PvPChests && !Track.TrainingChests && !Ladder->Tracks[1].Experience &&
        Ladder->PaidMatches.Num()==1 && Ladder->FirstRewards.IsEmpty())) return false;
    Track.Level=Track.MaxLevel;
    if (!TestTrue(TEXT("At the level cap XP cannot overflow or convert to gear"),
        Ladder->SettleTraining(Ladder->OwnerId(),FGuid::NewGuid(),0,true,10,3)==EClaim::Granted &&
        Track.Level==Track.MaxLevel && !Track.Experience && Ladder->Items.Num()==Start &&
        Ladder->Credits==2*TrainingCredits && Ladder->Materials[0]==2*TrainingScrap && !Track.Chests)) return false;
    AddInfo(TEXT("FRONTIER_EQUIPMENT_ODDS PASS pairs=10000 armor=9000 weapon=9000 both=8100 neither=100 arenas=30 formats=3 templates=90 ai=90 ai_chests=0 historical_ai=2"));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRecurringTest,"Frontier.Data.RecurringRewards",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierRecurringTest::RunTest(const FString&)
{
    using namespace FrontierPersonalLoot;
    using C=UFrontierCareer;
    const auto FreshCopy=[](const FFrontierItem& A,const FFrontierItem& B)
    {
        return A.SourceMap==B.SourceMap && A.BonusSeed==B.BonusSeed &&
            A.InstanceId!=B.InstanceId && !B.InstanceId.IsEmpty() && A.Id==B.Id &&
            A.Grade==B.Grade && A.Stars==B.Stars && A.ArmorType==B.ArmorType &&
            A.Weight==B.Weight && A.RequiredLevel==B.RequiredLevel && A.Livery==B.Livery &&
            !B.RoleMask && !B.SideMask && !B.Rank && !B.Fitting && !B.bFavorite;
    };
    const auto TotalXP=[](FFrontierCareerStats T)
    {
        int32 Total=T.Experience;
        while (T.Level>1) { --T.Level; Total+=T.Threshold(); }
        return Total;
    };
    auto* Save=C::NewSimulatedProfile();
    const auto Owner=Save->OwnerId();
    const auto Bad=FGuid::NewGuid();
    if (!TestTrue(TEXT("Invalid or ineligible PvP never establishes a first chest"),
        Save->SettlePvPMap(FGuid::NewGuid(),Bad,0,0,true,1,3)==EClaim::Failed &&
        Save->SettlePvPMap(Owner,Bad,0,0,true,31,5)==EClaim::Failed &&
        Save->SettlePvPMap(Owner,Bad,0,0,true,1,2)==EClaim::Failed &&
        Save->SettlePvPMap(Owner,Bad,0,0,false,1,1)==EClaim::Ineligible &&
        Save->SettlePvPMap(Owner,Bad,0,0,true,1,4)==EClaim::Failed &&
        Save->SettlePvPMap(Owner,Bad,0,0,false,1,3)==EClaim::Ineligible &&
        Save->FirstRewards.IsEmpty() && Save->Revision==0)) return false;
    for (int32 Position=1;Position<=FrontierMissions::Count;++Position)
    {
        const int32 Map=FrontierMissions::Id(Position);
        for (bool Solo:{true,false})
        {
            const int32 Mask=(Position+int32(Solo))%4;
            TGuardValue<int32> ForceOutcome(ForcedGearMask,Mask);
            FExtraction R;
            R.Match=FGuid::NewGuid().ToString();
            R.Map=Map;
            const FFrontierSoloRun RunStats{3,0,500.,12.};
            R.Role=1;
            R.Players=Solo?1:2;
            R.XP=Map+(Solo?10:20);
            R.Credits=Map*100;
            R.Supplies=4;
            R.bEligible=true;
            const auto FirstIndex=Save->Items.Num();
            const auto FirstXP=TotalXP(Save->ForRole(R.Role));
            const auto FirstCredits=Save->Credits;
            const auto FirstPremium=Save->Premium;
            const auto FirstSmall=Save->SmallLeft+Save->SmallRight;
            const auto FirstLarge=Save->LargeKits;
            const auto FirstMaterials=Save->Materials;
            const int32 FirstFragments=Save->Fragments;
            if (!TestTrue(TEXT("First chest committed for this owner, mode and map"),
                !Save->MapReward(Map,Solo) && Save->Settle(Owner,R,{0,0},Solo,Solo?&RunStats:nullptr)==EClaim::Granted &&
                Save->MapReward(Map,Solo) && TotalXP(Save->ForRole(R.Role))==FirstXP+R.XP)) return false;
            const FFrontierMapReward Snapshot=*Save->MapReward(Map,Solo);
            if (!TestTrue(TEXT("First PvE chest freezes map and seed"),
                Snapshot.SourceMap==Map && Snapshot.BonusSeed!=0)) return false;
            const auto SecondIndex=Save->Items.Num();
            int32 Armors=0,Weapons=0;
            for (int32 I=FirstIndex;I<SecondIndex;++I)
            {
                const auto& Gear=Save->Items[I];
                Armors+=int32(Gear.ArmorType>=0);
                Weapons+=int32(Gear.Slot()==0);
                if (!TestEqual(TEXT("Gear retains chest rarity"),Gear.Grade,Snapshot.Grade)) return false;
            }
            if (!TestTrue(TEXT("Independent armour and weapon; separate module roll"),
                Armors==(Mask&1) && Weapons==(Mask>>1) && Snapshot.PvPVariant==INDEX_NONE)) return false;
            ForcedGearMask=3-Mask;
            const auto SecondCredits=Save->Credits;
            const auto SecondPremium=Save->Premium;
            const auto SecondSmall=Save->SmallLeft+Save->SmallRight;
            const auto SecondLarge=Save->LargeKits;
            const auto SecondMaterials=Save->Materials;
            const int32 SecondFragments=Save->Fragments;
            R.Match=FGuid::NewGuid().ToString();
            R.Role=4;
            R.Players=Solo?1:3;
            R.XP=999;
            R.Credits=65000;
            R.Supplies=46;
            R.Deaths=Solo?0:3;
            const auto SecondXP=TotalXP(Save->ForRole(R.Role));
            if (!TestTrue(TEXT("A new run pays the same contents to the new class exactly once"),
                Save->Settle(Owner,R,{},Solo,Solo?&RunStats:nullptr)==EClaim::Granted &&
                Save->Settle(Owner,R,{},Solo,Solo?&RunStats:nullptr)==EClaim::AlreadyClaimed &&
                TotalXP(Save->ForRole(R.Role))==SecondXP+Snapshot.XP &&
                TotalXP(Save->ForRole(1))==FirstXP+Snapshot.XP &&
                Save->Credits-SecondCredits==SecondCredits-FirstCredits &&
                Save->Premium-SecondPremium==SecondPremium-FirstPremium &&
                Save->SmallLeft+Save->SmallRight-SecondSmall==SecondSmall-FirstSmall &&
                Save->LargeKits-SecondLarge==SecondLarge-FirstLarge &&
                SecondIndex-FirstIndex==Snapshot.Models.Num() &&
                Save->Items.Num()-SecondIndex==Snapshot.Models.Num() &&
                SecondFragments==(FirstFragments+1)%5 && Save->Fragments==(SecondFragments+1)%5)) return false;
            for (int32 I=0;I<6;++I)
            {
                if (!TestTrue(TEXT("Only every fifth fragment converts, outside the chest"),
                    SecondMaterials[I]-FirstMaterials[I]==Snapshot.Materials[I]+int32(I==5 && FirstFragments==4) &&
                    Save->Materials[I]-SecondMaterials[I]==Snapshot.Materials[I]+int32(I==5 && SecondFragments==4)))
                    return false;
            }
            for (int32 I=0;I<Snapshot.Models.Num();++I)
                if (!TestTrue(TEXT("Equipment matches the original with a new serial"),
                    Save->Items[FirstIndex+I].SourceMap==Map &&
                    FreshCopy(Save->Items[FirstIndex+I],Save->Items[SecondIndex+I]))) return false;
        }
        for (int32 Size:{1,3,5})
        {
            const auto Run=FGuid::NewGuid();
            TGuardValue<int32> ArmorOnly(ForcedGearMask,1);
            const int32 Variant=(Map+Size)%PvPCount;
            if (!TestTrue(TEXT("PvP team sizes maintain independent exclusive chests"),
                Save->SettlePvPMap(Owner,Run,1,Variant,true,Map,Size)==EClaim::Granted &&
                Save->Items.Last().SourceMap==Map &&
                Save->Items.Last().Id==PvPId(Variant,FrontierStash::ArmorWeights[1]) &&
                Save->SettlePvPMap(Owner,Run,2,0,true,Map,Size==1?3:8-Size)==EClaim::AlreadyClaimed)) return false;
            const auto Original=Save->Items.Last();
            ForcedGearMask=2;
            if (!TestTrue(TEXT("A new PvP run cannot reroll chest type or class fit"),
                Save->SettlePvPMap(Owner,FGuid::NewGuid(),4,(Variant+1)%PvPCount,true,Map,Size)==EClaim::Granted &&
                FreshCopy(Original,Save->Items.Last()))) return false;
        }
    }
    if (!TestTrue(TEXT("Exactly five templates per map and two receipts per template"),
        Save->FirstRewards.Num()==5*FrontierMissions::Count &&
        Save->PaidMatches.Num()==10*FrontierMissions::Count && Save->Valid())) return false;
    // This fixture visits only IDs also in the campaign. PvP 16 has its own test.
    TArray<uint8> Image;
    if (!TestTrue(TEXT("Serialize the complete campaign"),UGameplayStatics::SaveGameToMemory(Save,Image))) return false;
    auto* Restart=Cast<C>(UGameplayStatics::LoadGameFromMemory(Image));
    if (!TestTrue(TEXT("Reopen the campaign without losing receipts"),Restart &&
        Restart->PrepareStash() && Restart->Valid() && Restart->OwnerId()==Owner &&
        Restart->PaidMatches.Num()==Save->PaidMatches.Num() &&
        Restart->FirstRewards.Num()==Save->FirstRewards.Num())) return false;
    for (auto Mode:{C::ERewardMode::Solo,C::ERewardMode::Coop,C::ERewardMode::PvP1,
        C::ERewardMode::PvP3,C::ERewardMode::PvP5})
    {
        if (!TestFalse(TEXT("No unvisited chest"),Restart->FirstRewards.Contains(
            C::RewardSlot(FrontierMissions::Retired,Mode)))) return false;
        for (int32 Map:{15,17,18,19,20,21})
        {
            const int32 Key=C::RewardSlot(Map,Mode);
            const auto* Original=Save->FirstRewards.Find(Key);
            const auto* Restored=Restart->FirstRewards.Find(Key);
            if (!TestTrue(TEXT("The model, map scale and bonus seed survive reload"),
                Original && Restored && Restored->SourceMap==Map &&
                Restored->BonusSeed==Original->BonusSeed && Restored->Grade==Original->Grade &&
                Restored->Models==Original->Models)) return false;
        }
    }
    for (int32 Page=41;Page<48;++Page)
        if (!TestEqual(TEXT("Campaign bosses never overwrite the retired or variant pages"),
            Restart->Sighting(Page),0)) return false;
    auto& Corrupt=Save->FirstRewards.FindChecked(C::RewardSlot(1,C::ERewardMode::Solo));
    Corrupt.SourceMap=2;
    if (!TestFalse(TEXT("Reject a chest scaled for a different map"),Save->Valid())) return false;
    Corrupt.SourceMap=1;
    Corrupt.Models={PvPId(1,1)};
    Corrupt.Grade=PvPGrade;
    if (!TestFalse(TEXT("Reject a PvP item injected into a PvE chest"),Save->Valid())) return false;

    // Real save slots exercise serialization and stale writers in isolation.
    const FString Base=FString(TEXT("FrontierRepeatQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const TArray<FString> Slots={Base+TEXT("_A"),Base+TEXT("_B"),Base+TEXT("_Journal")};
    for (const auto& Slot:Slots)
        if (!TestFalse(TEXT("Disposable slots only"),UGameplayStatics::DoesSaveGameExist(Slot,0))) return false;
    ON_SCOPE_EXIT
    {
        for (const auto& Slot:Slots)
            if (UGameplayStatics::DoesSaveGameExist(Slot,0))
                TestTrue(TEXT("Remove isolated reward fixture"),UGameplayStatics::DeleteGameInSlot(Slot,0));
    };
    auto* Local=C::ReadSlot(Base);
    const auto Identity=Local->OwnerId();
    if (!TestTrue(TEXT("Persist owner before exit"),Local->EnsureSavedOwner())) return false;
    auto* Stale=C::ReadSlot(Base);
    FExtraction R;
    R.Map=1; R.Role=1; R.Players=2; R.XP=37; R.Credits=200; R.bEligible=true;
    R.Match=FGuid::NewGuid().ToString();
    auto* Guest=C::NewSimulatedProfile();
    auto Other=R;
    Other.XP=17;
    if (!TestTrue(TEXT("The same run has independent per-profile rewards"),
        Local->Settle(Identity,R,{0})==EClaim::Granted &&
        Guest->Settle(Guest->OwnerId(),Other,{})==EClaim::Granted &&
        Guest->MapReward(1,false) && Guest->MapReward(1,false)->XP==17 &&
        Stale->Settle(Identity,Other,{})==EClaim::Failed &&
        Stale->FirstRewards.IsEmpty() && Stale->PaidMatches.IsEmpty() && !Stale->Credits)) return false;
    const auto FirstCash=Local->Credits;
    const auto FirstItemCount=Local->Items.Num();
    Local=C::ReadSlot(Base);
    if (!TestTrue(TEXT("Disk reload preserves the first payout and receipt together"),
        Local->Settle(Identity,R,{0})==EClaim::AlreadyClaimed &&
        Local->MapReward(1,false) && Local->MapReward(1,false)->XP==37)) return false;
    R.Match=FGuid::NewGuid().ToString();
    R.XP=900;
    R.Role=4;
    Local->Credits=MAX_int32;
    if (!TestTrue(TEXT("Overflow does not consume a repeat receipt or change inventory"),
        Local->Settle(Identity,R,{})==EClaim::Failed && Local->PaidMatches.Num()==1 &&
        Local->Items.Num()==FirstItemCount && !Local->ForRole(R.Role).Experience)) return false;
    Local=C::ReadSlot(Base);
    if (!TestTrue(TEXT("Retry after restart reuses the saved outcome"),
        Local->Settle(Identity,R,{})==EClaim::Granted && Local->Credits==2*FirstCash &&
        Local->ForRole(R.Role).Experience==37 && Local->PaidMatches.Num()==2)) return false;
    TGuardValue<int32> BothGearTypes(ForcedGearMask,3);
    const auto DuelRun=FGuid::NewGuid();
    if (!TestTrue(TEXT("Duel saves keep legacy slots and use new per-map receipts"),
        C::RewardSlot(1,C::ERewardMode::Solo)==4 && C::RewardSlot(15,C::ERewardMode::PvP5)==63 &&
        Local->SettlePvPMap(Identity,DuelRun,2,2,true,1,1)==EClaim::Granted)) return false;
    const auto DuelItem=Local->Items.Last();
    Local=C::ReadSlot(Base);
    if (!TestTrue(TEXT("Duel receipt and first reward survive reload independently of co-op"),
        Local->SettlePvPMap(Identity,DuelRun,2,2,true,1,1)==EClaim::AlreadyClaimed &&
        Local->SettlePvPMap(Identity,FGuid::NewGuid(),1,4,true,1,1)==EClaim::Granted &&
        FreshCopy(DuelItem,Local->Items.Last()) && Local->MapReward(1,false) &&
        Local->MapReward(1,false)->XP==37 && Local->PaidMatches.Num()==4)) return false;
    // Real disk transactions, not just serialized snapshots. An older copy
    // must not write a second payment over this one.
    const FGuid PracticeRun=FGuid::NewGuid();
    const int32 CountBeforePractice=Local->Items.Num();
    const int32 CashBeforePractice=Local->Credits;
    const int32 PremiumBeforePractice=Local->Premium;
    const int32 ShardsBeforePractice=Local->Fragments;
    auto StockBeforePractice=Local->Materials;
    auto* OldPractice=C::ReadSlot(Base);
    if (!TestTrue(TEXT("A stale writer cannot grant bot earnings twice"),
        Local->SettleTraining(Identity,PracticeRun,5,true,20,5)==EClaim::Granted &&
        OldPractice->SettleTraining(Identity,PracticeRun,5,true,20,5)==EClaim::Failed &&
        OldPractice->Credits==CashBeforePractice && OldPractice->Materials==StockBeforePractice &&
        !OldPractice->ForRole(5).Experience && OldPractice->PaidMatches.Num()==4)) return false;
    Local=C::ReadSlot(Base);
    auto ExpectedStock=StockBeforePractice;
    ExpectedStock[0]+=TrainingScrap;
    if (!TestTrue(TEXT("A bot match survives restart with exactly one receipt, no chest or extra gear"),
        Local->SettleTraining(Identity,PracticeRun,5,true,20,5)==EClaim::AlreadyClaimed &&
        Local->SettlePvPMap(Identity,PracticeRun,1,1,true,1,1)==EClaim::AlreadyClaimed &&
        Local->Credits==CashBeforePractice+TrainingCredits && Local->Premium==PremiumBeforePractice &&
        Local->Fragments==ShardsBeforePractice && Local->Materials==ExpectedStock &&
        Local->ForRole(5).Experience==TrainingXP && !Local->ForRole(5).Chests &&
        !Local->ArenaReward(20,5,true) && Local->PaidMatches.Num()==5 &&
        Local->Items.Num()==CountBeforePractice)) return false;
    AddInfo(FString::Printf(TEXT("FRONTIER_RECURRING PASS maps=%d modes=5 first=%d repeats=%d reload=1"),
        FrontierMissions::Count,5*FrontierMissions::Count,5*FrontierMissions::Count));
    return !HasAnyErrors();
}
#endif
