#include "FrontierCareer.h"

void UFrontierCareer::PrepareCampaign()
{
    if (OriginalAccess!=0) return;
    // Recover evidence of old clears, never a blanket permission to skip levels.
    OriginalAccess=1;
    if (Revision<=0) return;
    for (int32 I=1;I<=FrontierMissions::Count;++I)
    {
        const int32 Id=FrontierMissions::Id(I);
        if (!MapReward(Id,true) || CampaignStats.Contains(Id)) continue;
        auto& Proof=CampaignStats.Add(Id);
        Proof.Completions=1;
        Proof.bEarlierCompletionsUnknown=true;
    }
}

const FFrontierSoloStats* UFrontierCareer::SoloStats(int32 Map) const
{
    return FrontierMissions::Playable(Map)?CampaignStats.Find(Map):nullptr;
}

int32 UFrontierCareer::LastUnlockedMap() const
{
    // Imported and pre-v7 saves can have legitimate, non-contiguous history.
    // Preserve those records, but a gap blocks every subsequent launch.
    int32 Map=1;
    while (Map!=FrontierMissions::Last && CampaignStats.Contains(Map) && MapReward(Map,true))
        Map=FrontierMissions::Next(Map);
    return Map;
}

bool UFrontierCareer::SoloUnlocked(int32 Map) const
{
    return FrontierMissions::Playable(Map) && Map<=LastUnlockedMap();
}

bool UFrontierCareer::ValidCampaign() const
{
    if ((OriginalAccess!=1 && OriginalAccess!=FrontierMissions::Retired-1 &&
        OriginalAccess!=FrontierMissions::Last) || CampaignStats.Num()>FrontierMissions::Count) return false;
    int64 Proofs=0;
    for (const auto& Pair:CampaignStats)
    {
        const auto& Run=Pair.Value;
        if (!FrontierMissions::Playable(Pair.Key) || !MapReward(Pair.Key,true) || Run.Completions<1 || Run.Kills<0 ||
            Run.Damage<0 || Run.Respawns<0 || !FMath::IsFinite(Run.Seconds) || !FMath::IsFinite(Run.BestSeconds) ||
            Run.Seconds<0 || Run.BestSeconds<0 || Run.BestSeconds>Run.Seconds) return false;
        if (Run.Seconds==0.f)
        {
            if (!Run.bEarlierCompletionsUnknown || Run.Completions!=1 || Run.Kills || Run.Respawns || Run.Damage)
                return false;
        }
        else if (!Run.Kills || Run.BestSeconds<=0.f) return false;
        Proofs+=Run.Completions;
    }
    for (const auto& Reward:FirstRewards)
    {
        if (Reward.Key>=DuelSlotBase || Reward.Key%4!=int32(ERewardMode::Solo)) ++Proofs;
        else if (!CampaignStats.Contains(RewardMap(Reward.Key))) return false;
    }
    return Proofs<=PaidMatches.Num();
}

#if WITH_DEV_AUTOMATION_TESTS
bool UFrontierCareer::CompletePriorForTests(int32 Target)
{
    if (!IsTransientCareer() || !FrontierMissions::Playable(Target)) return false;
    const FFrontierSoloRun Sample{1,0,100.,120.};
    for (int32 N=1;N<FrontierMissions::Ordinal(Target);++N)
    {
        const int32 Map=FrontierMissions::Id(N);
        if (SoloStats(Map)) continue;
        FrontierPersonalLoot::FExtraction Win;
        Win.Map=Map;
        Win.Match=FGuid::NewGuid().ToString();
        Win.Players=1;
        Win.Role=0;
        Win.bEligible=true;
        if (Settle(OwnerId(),Win,{},true,&Sample)!=FrontierPersonalLoot::EClaim::Granted) return false;
    }
    return ValidCampaign() && SoloUnlocked(Target);
}
#endif

FFrontierSurvivalReward UFrontierCareer::SurvivalReward(int32 Stage)
{
    if (Stage<=0) return {};
    // Scale currency and XP continuously after the last campaign power tier.
    // Use real campaign IDs for the item curve, including its retired slot.
    FFrontierSurvivalReward Reward;
    Reward.XP=int32(FMath::Min<int64>(MAX_int32,90LL*Stage));
    Reward.Credits=int32(FMath::Min<int64>(MAX_int32,140LL*Stage));
    Reward.Grade=FMath::Min(5,(Stage-1)/4);
    Reward.SourceMap=FrontierMissions::Id(FMath::Min(Stage,FrontierMissions::Count));
    Reward.Materials=1+(Stage-1)/2;
    return Reward;
}

bool UFrontierCareer::DrawEquippedModels(FFrontierMapReward& Chest,int32 Role)
{
    using namespace FrontierPersonalLoot;
    const auto Equipment=RollGear();
    if (Equipment.Armor)
    {
        const int32 Weight=FrontierStash::ArmorWeights[Role];
        Chest.Models.Add(Chest.PvPVariant!=INDEX_NONE ? PvPId(Chest.PvPVariant,Weight) :
            FString::Printf(TEXT("armor-%d-%d"),FMath::RandRange(0,5),Weight));
    }
    if (Equipment.Weapon)
    {
        TArray<const FFrontierItem*> Pool;
        for (const auto& Item:Library(Chest.Grade))
            if (Item.Slot()==0 && Item.FitsClass(Role) && !Item.Id.StartsWith(TEXT("PVP-"))) Pool.Add(&Item);
        if (Pool.IsEmpty()) return false;
        Chest.Models.Add(Pool[FMath::RandHelper(Pool.Num())]->Id);
    }
    return true;
}

FrontierPersonalLoot::EClaim UFrontierCareer::SettleSurvival(const FGuid& Run,int32 Role,int32 Stage)
{
    using FrontierPersonalLoot::EClaim;
    if (!Run.IsValid() || !OwnerId().IsValid() || !Tracks.IsValidIndex(Role) || Stage<1 ||
        PaidMatches.Contains(Run.ToString(EGuidFormats::Digits))) return EClaim::Failed;
    const auto* Previous=SurvivalReceipts.Find(Run);
    if (Previous && Previous->Role!=Role) return EClaim::Failed;
    const int32 Last=Previous?Previous->Stage:0;
    if (Stage<=Last) return EClaim::AlreadyClaimed;
    if (bReadOnly || Stage-1!=Last) return EClaim::Failed;

    const auto Scale=SurvivalReward(Stage);
    FFrontierMapReward Chest;
    Chest.XP=Scale.XP;
    Chest.Credits=Scale.Credits;
    Chest.SourceMap=Scale.SourceMap;
    Chest.Grade=Scale.Grade;
    Chest.Materials.Init(0,6);
    Chest.Materials[Scale.Grade]=Scale.Materials;
    Chest.BonusSeed=FMath::Max(1u,FGuid::NewGuid().A);

    if (!DrawEquippedModels(Chest,Role)) return EClaim::Failed;
    // One high water mark per run allows kit debits between waves. Never
    // conflate survival chests with an evacuation or a solo first reward.
    auto& Marker=SurvivalReceipts.FindOrAdd(Run);
    Marker.Role=Role;
    Marker.Stage=Stage;
    if (Record(Role,EEvent::Survival,Chest.XP,Chest.Credits,Chest.SourceMap,nullptr,0,INDEX_NONE,&Chest,Stage))
        return EClaim::Granted;
    if (Last) Marker.Stage=Last;
    else SurvivalReceipts.Remove(Run);
    return EClaim::Failed;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCampaignProgressTest,"Frontier.Data.SoloProgress",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|
    EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)

bool FFrontierCampaignProgressTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    using namespace FrontierPersonalLoot;
    auto* Save=C::NewSimulatedProfile();
    const auto Reload=[](C* Original)->C*
    {
        TArray<uint8> Bytes;
        if (!UGameplayStatics::SaveGameToMemory(Original,Bytes)) return nullptr;
        auto* Loaded=Cast<C>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if (!Loaded || !Loaded->PrepareStash() || !Loaded->Valid()) return nullptr;
        Loaded->SlotBase=Original->SlotBase;
        return Loaded;
    };
    const auto Owner=Save->OwnerId();
    if (!TestTrue(TEXT("Fresh campaign starts on the first mission only"),
        Save->SoloUnlocked(1) && Save->LastUnlockedMap()==1 && !Save->SoloStats(1) &&
        !Save->SoloUnlocked(0) && !Save->SoloUnlocked(2) && !Save->SoloUnlocked(16) &&
        !Save->SoloUnlocked(FrontierMissions::Last+1))) return false;
    FExtraction Win;
    Win.Match=FGuid::NewGuid().ToString();
    Win.Players=1;Win.Role=3;Win.Map=2;Win.XP=12;Win.Credits=54;Win.bEligible=true;
    const FFrontierSoloRun Sample{21,2,312345.7,240.25};
    if (!TestTrue(TEXT("Reject a jump over a locked mission"),
        Save->Settle(Owner,Win,{},true,&Sample)==EClaim::Failed && Save->Revision==0)) return false;
    // A one-seat co-op room can play the whole library. It has a separate
    // reward pool and must never unlock maps or overwrite a campaign run.
    auto* LoneHost=C::NewSimulatedProfile();
    if (!TestTrue(TEXT("A lone co-op host receives a co-op chest only"),
        LoneHost->Settle(LoneHost->OwnerId(),Win,{},false)==EClaim::Granted &&
        LoneHost->MapReward(2,false) && !LoneHost->MapReward(2,true) &&
        !LoneHost->SoloStats(2) && !LoneHost->SoloUnlocked(2) &&
        LoneHost->Settle(LoneHost->OwnerId(),Win,{},true,&Sample)==EClaim::AlreadyClaimed)) return false;
    LoneHost=Reload(LoneHost);
    if (!TestTrue(TEXT("A co-op chest still cannot start a campaign after reload"),
        LoneHost && LoneHost->LastUnlockedMap()==1 && !LoneHost->SoloStats(2))) return false;
    Win.Map=1;
    auto Invalid=Sample;
    Invalid.Seconds=0.;
    if (!TestTrue(TEXT("No settlement with missing or zero-time results"),
        Save->Settle(Owner,Win,{},true)==EClaim::Failed &&
        Save->Settle(Owner,Win,{},true,&Invalid)==EClaim::Failed && !Save->SoloStats(1))) return false;
    Invalid=Sample;Invalid.Damage=-1.;
    if (!TestTrue(TEXT("Negative damage cannot generate a completion"),
        Save->Settle(Owner,Win,{},true,&Invalid)==EClaim::Failed)) return false;
    Save->Credits=MAX_int32;
    if (!TestTrue(TEXT("A failed first chest leaves every map record untouched"),
        Save->Settle(Owner,Win,{},true,&Sample)==EClaim::Failed && Save->Revision==0 &&
        !Save->SoloStats(1) && !Save->SoloUnlocked(2) && Save->PaidMatches.IsEmpty())) return false;
    Save->Credits=0;
    for (int32 I=1;I<=FrontierMissions::Count;++I)
    {
        const int32 Map=FrontierMissions::Id(I);
        Win.Map=Map;
        const FGuid Match=FGuid::NewGuid();
        Win.Match=Match.ToString(EGuidFormats::DigitsWithHyphens);
        if (!TestTrue(TEXT("Only real completion advances the frontier"),Save->LastUnlockedMap()==Map &&
            Save->Settle(Owner,Win,{0},true,&Sample)==EClaim::Granted &&
            Save->LastUnlockedMap()==(Map==FrontierMissions::Last?Map:FrontierMissions::Next(Map)) &&
            !Save->SoloUnlocked(16))) return false;
        const auto* Info=Save->SoloStats(Map);
        if (!TestTrue(TEXT("All values are from the same completed run"),
            Info && Info->Completions==1 && Info->Kills==21 && Info->Damage==312346 &&
            Info->Respawns==2 && Info->Seconds==240.25f && Info->BestSeconds==240.25f &&
            !Info->bEarlierCompletionsUnknown)) return false;
        const int32 Paid=Save->MapReward(Map,true)->Credits;
        const int32 Before=Save->Credits;
        const FFrontierSoloRun Second{14,0,180123.,315.5};
        Win.Match=Match.ToString(EGuidFormats::Digits);
        if (!TestTrue(TEXT("A rewritten duplicate does not update stats or pay"),
            Save->Settle(Owner,Win,{},true,&Second)==EClaim::AlreadyClaimed &&
            Save->SoloStats(Map)->Kills==21 && Save->Credits==Before &&
            Save->SettleSurvival(Match,Win.Role,1)==EClaim::Failed)) return false;
        Win.Match=FGuid::NewGuid().ToString();
        Win.Credits+=53;
        if (!TestTrue(TEXT("A new run reuses the chest, replacing all four measurements"),
            Save->Settle(Owner,Win,{},true,&Second)==EClaim::Granted &&
            Save->Credits==Before+Paid)) return false;
        Save=Reload(Save);
        if (!TestNotNull(TEXT("Save round-trip after every mission"),Save)) return false;
        Info=Save->SoloStats(Map);
        if (!TestTrue(TEXT("Restart keeps the latest results and the faster time separately"),
            Info && Info->Completions==2 && Info->Kills==14 && Info->Damage==180123 &&
            Info->Respawns==0 && Info->Seconds==315.5f && Info->BestSeconds==240.25f)) return false;
    }
    const FFrontierSoloRun Quick{11,1,99500.,201.5};
    Win.Map=1;
    Win.Match=FGuid::NewGuid().ToString();
    Save->Credits=MAX_int32;
    if (!TestTrue(TEXT("A failed replay restores all four previous fields and the previous record"),
        Save->Settle(Owner,Win,{},true,&Quick)==EClaim::Failed &&
        Save->SoloStats(1)->BestSeconds==240.25f && Save->SoloStats(1)->Seconds==315.5f &&
        Save->SoloStats(1)->Completions==2 && Save->SoloStats(1)->Respawns==0 &&
        Save->SoloStats(1)->Damage==180123 && Save->SoloStats(1)->Kills==14)) return false;
    Save->Credits=0;
    if (!TestTrue(TEXT("Retrying the rejected run advances the record without resetting the frontier"),
        Save->Settle(Owner,Win,{},true,&Quick)==EClaim::Granted &&
        Save->SoloStats(1)->BestSeconds==201.5f && Save->SoloStats(2)->BestSeconds==240.25f &&
        Save->LastUnlockedMap()==FrontierMissions::Last)) return false;
    // v6 recorded chest provenance but no individual counts or time.
    Save->CampaignStats.Reset();
    Save->OriginalAccess=0;
    Save->Version=6;
    Save=Reload(Save);
    if (!TestTrue(TEXT("Old chests imply a lower bound, never fabricate measured results"),
        Save && Save->SoloStats(1) && Save->SoloStats(1)->Completions==1 &&
        Save->SoloStats(1)->bEarlierCompletionsUnknown && Save->SoloStats(1)->Seconds==0.f &&
        Save->SoloStats(1)->Damage==0 && Save->LastUnlockedMap()==FrontierMissions::Last)) return false;
    Win.Match=FGuid::NewGuid().ToString();
    if (!TestTrue(TEXT("First measured replay after migration"),
        Save->Settle(Owner,Win,{},true,&Quick)==EClaim::Granted && Save->SoloStats(1)->Completions==2 &&
        Save->SoloStats(1)->BestSeconds==201.5f && Save->SoloStats(1)->bEarlierCompletionsUnknown)) return false;
    Save->CampaignStats.FindChecked(1).BestSeconds=999.f;
    if (!TestFalse(TEXT("Reject a best time slower than the latest run"),Save->Valid())) return false;
    auto* Old=C::NewSimulatedProfile();
    if (!TestTrue(TEXT("Legacy profile without receipts"),
        Old->RecordObjective(0))) return false;
    Old->OriginalAccess=0;
    Old=Reload(Old);
    if (!TestTrue(TEXT("Legacy migration does not need an explicit version tag"),
        Old && !Old->SoloUnlocked(21) && !Old->SoloStats(21) && !Old->SoloUnlocked(16))) return false;
    // Simulate the former unrestricted entitlement with a real completion on 19
    // but no earlier wins. The player keeps the reward without unlocking 19 or 20.
    auto* Gap=C::NewSimulatedProfile();
    if (!Gap->CompletePriorForTests(20)) return false;
    Gap->OriginalAccess=FrontierMissions::Last;
    for (int32 M=1;M<19;++M)
    {
        Gap->CampaignStats.Remove(M);
        Gap->FirstRewards.Remove(C::RewardSlot(M,C::ERewardMode::Solo));
    }
    Gap=Reload(Gap);
    if (!TestTrue(TEXT("Sparse historical wins survive reload but do not bypass the chain"),
        Gap && Gap->SoloStats(19) && Gap->LastUnlockedMap()==1 &&
        !Gap->SoloUnlocked(19) && !Gap->SoloUnlocked(20))) return false;
    Win.Map=19;
    Win.Match=FGuid::NewGuid().ToString();
    if (!TestTrue(TEXT("Reject a stale launch and recover historical wins once gaps close"),
        Gap->Settle(Gap->OwnerId(),Win,{},true,&Quick)==EClaim::Failed &&
        Gap->CompletePriorForTests(17) && Gap->LastUnlockedMap()==17 &&
        Gap->CompletePriorForTests(19) && Gap->LastUnlockedMap()==20 &&
        Gap->SoloStats(19)->Completions==1 && !Gap->SoloUnlocked(21))) return false;
    AddInfo(TEXT("FRONTIER_SOLO_PROGRESS PASS maps=20 measured=40 reloads=20 legacy=1 rollback=1"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierSurvivalLootTest,"Frontier.Data.SurvivalLoot",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|
    EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierSurvivalLootTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    using namespace FrontierPersonalLoot;
    for (int32 Role=0;Role<FrontierStash::RoleCount;++Role)
    {
        auto* Pilot=C::NewSimulatedProfile();
        const auto Run=FGuid::NewGuid();
        const auto Owner=Pilot->OwnerId();
        if (!TestTrue(TEXT("Stage zero, missing first stage or unknown role cannot grant a chest"),
            Pilot->SettleSurvival(Run,Role,0)==EClaim::Failed &&
            Pilot->SettleSurvival(Run,Role,2)==EClaim::Failed &&
            Pilot->SettleSurvival(Run,-1,1)==EClaim::Failed &&
            Pilot->SettleSurvival(FGuid(),Role,1)==EClaim::Failed && Pilot->Revision==0)) return false;
        Pilot->Credits=MAX_int32;
        if (!TestTrue(TEXT("Failed stage can be retried"),
            Pilot->SettleSurvival(Run,Role,1)==EClaim::Failed && Pilot->SurvivalReceipts.IsEmpty() &&
            !Pilot->Tracks[Role].Chests && !Pilot->Tracks[Role].Experience)) return false;
        Pilot->Credits=0;
        for (int32 Stage=1;Stage<=24;++Stage)
        {
            const auto Spec=C::SurvivalReward(Stage);
            const auto Before=C::SurvivalReward(Stage-1);
            const int32 Balance=Pilot->Credits,Items=Pilot->Items.Num();
            const int32 Mask=(Stage-1)%4;
            TGuardValue<int32> ForceOutcome(ForcedGearMask,Mask);
            const int32 Count=(Mask&1)+(Mask>>1);
            if (!TestTrue(TEXT("All four gear outcomes preserve stage rewards and progression"),
                Spec.XP>Before.XP && Spec.Credits>Before.Credits && Spec.Grade>=Before.Grade &&
                Spec.Materials>=Before.Materials && FrontierMissions::Playable(Spec.SourceMap) &&
                Pilot->SettleSurvival(Run,Role,Stage)==EClaim::Granted && Pilot->Credits==Balance+Spec.Credits &&
                Pilot->Items.Num()==Items+Count && Pilot->Tracks[Role].SurvivalChests==Stage &&
                Pilot->Tracks[Role].Chests==Stage && !Pilot->Tracks[Role].Evacuations &&
                !Pilot->Tracks[Role].PvPChests && Pilot->FirstRewards.IsEmpty() &&
                Pilot->LastUnlockedMap()==1 && Pilot->SurvivalReceipts.Num()==1)) return false;
            for (int32 I=0;I<Count;++I)
            {
                const auto& Item=Pilot->Items[Items+I];
                const bool Armor=(Mask&1) && I==0;
                if (!TestTrue(TEXT("Independent survival provenance and power, no PvP item"),
                    Item.FitsClass(Role) && !Item.Id.StartsWith(TEXT("PVP-")) && Item.Grade==Spec.Grade &&
                    Item.SourceStage==Stage && Item.SourceMap==Spec.SourceMap &&
                    (Armor ? Item.ArmorType>=0 : Item.Slot()==0) && Item.ScaleLabel(true).Contains(TEXT("Survival"))))
                    return false;
            }
            if (Stage==12)
            {
                TArray<uint8> Bytes;
                if (!UGameplayStatics::SaveGameToMemory(Pilot,Bytes)) return false;
                const FString OriginalSlot=Pilot->SlotBase;
                Pilot=Cast<C>(UGameplayStatics::LoadGameFromMemory(Bytes));
                if (!TestTrue(TEXT("Reload survival rewards"),Pilot && Pilot->PrepareStash() &&
                    Pilot->Valid() && Pilot->OwnerId()==Owner)) return false;
                Pilot->SlotBase=OriginalSlot;
            }
            const int64 Revision=Pilot->CurrentRevision();
            if (!TestTrue(TEXT("Replay, skip, role swap and PvP cross-claim cannot duplicate the grant"),
                Pilot->SettleSurvival(Run,Role,Stage)==EClaim::AlreadyClaimed &&
                Pilot->SettleSurvival(Run,Role,1)==EClaim::AlreadyClaimed &&
                Pilot->SettleSurvival(Run,Role,Stage+2)==EClaim::Failed &&
                Pilot->SettleSurvival(Run,(Role+1)%6,Stage+1)==EClaim::Failed &&
                Pilot->SettlePvPMap(Owner,Run,Role,0,true,1,3)==EClaim::Failed &&
                Pilot->CurrentRevision()==Revision && Pilot->Credits==Balance+Spec.Credits)) return false;
        }
        if (!TestTrue(TEXT("New run with the same role can start at stage one"),
            Pilot->SettleSurvival(FGuid::NewGuid(),Role,1)==EClaim::Granted &&
            Pilot->SurvivalReceipts.Num()==2 && Pilot->Valid())) return false;
        Pilot->SurvivalReceipts.FindChecked(Run).Stage=30;
        if (!TestFalse(TEXT("Receipt count must match the stage chests"),Pilot->Valid())) return false;
    }
    AddInfo(TEXT("FRONTIER_SURVIVAL_LOOT PASS classes=6 stages=24 reloads=6 replay=1 rollback=1"));
    return true;
}
#endif
