#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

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
        Save->SettlePvPMap(Owner,Bad,0,0,true,16,5)==EClaim::Failed &&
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
            const int32 Variant=(Map+Size)%PvPCount;
            if (!TestTrue(TEXT("PvP team sizes maintain independent exclusive chests"),
                Save->SettlePvPMap(Owner,Run,1,Variant,true,Map,Size)==EClaim::Granted &&
                Save->Items.Last().SourceMap==Map &&
                Save->Items.Last().Id==PvPId(Variant,FrontierStash::ArmorWeights[1]) &&
                Save->SettlePvPMap(Owner,Run,2,0,true,Map,Size==1?3:8-Size)==EClaim::AlreadyClaimed)) return false;
            const auto Original=Save->Items.Last();
            if (!TestTrue(TEXT("A new PvP run cannot reroll chest type or class fit"),
                Save->SettlePvPMap(Owner,FGuid::NewGuid(),4,(Variant+1)%PvPCount,true,Map,Size)==EClaim::Granted &&
                FreshCopy(Original,Save->Items.Last()))) return false;
        }
    }
    if (!TestTrue(TEXT("Exactly five templates per map and two receipts per template"),
        Save->FirstRewards.Num()==5*FrontierMissions::Count &&
        Save->PaidMatches.Num()==10*FrontierMissions::Count && Save->Valid())) return false;
    // The historical last map and all new destinations must survive a restart together.
    // The retired slot must stay empty, including the duel range.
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
        if (!TestFalse(TEXT("No retired chest"),Restart->FirstRewards.Contains(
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
    AddInfo(FString::Printf(TEXT("FRONTIER_RECURRING PASS maps=%d modes=5 first=%d repeats=%d reload=1"),
        FrontierMissions::Count,5*FrontierMissions::Count,5*FrontierMissions::Count));
    return !HasAnyErrors();
}
#endif
