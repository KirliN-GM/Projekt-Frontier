#include "FrontierCareer.h"
#include "FrontierEncounterRules.h"
#include "FrontierFirstAid.h"

using FrontierPersonalLoot::EClaim;
using FrontierPersonalLoot::FExtraction;

namespace
{
    // Match keys were GUIDs in digits format before careers had an owner.
    // Normalize textual variations before consulting the original receipt set.
    FString ReceiptKey(const FGuid& Run) { return Run.ToString(EGuidFormats::Digits); }
}

bool UFrontierCareer::ValidLedger() const
{
    // Older saves have receipts but no way to recover the actual draws. Keep
    // those receipts closed and establish the first snapshot on the next win.
    if (!ProfileId.IsValid() && (KitActions.Num() || FirstRewards.Num())) return false;
    if (FirstRewards.Num()>PaidMatches.Num() || !ValidRewards() || !ValidCampaign()) return false;
    int64 Remaining=Revision;
    for (const auto& Entry:KitActions)
    {
        if (!Entry.Key.IsValid() || Entry.Value<=0 || Entry.Value>Remaining) return false;
        Remaining-=Entry.Value;
    }
    int64 Stages[ClassCount]={};
    for (const auto& Entry:SurvivalReceipts)
    {
        const auto& Ticket=Entry.Value;
        if (!ProfileId.IsValid() || !Entry.Key.IsValid() || PaidMatches.Contains(ReceiptKey(Entry.Key)) ||
            Ticket.Role<0 || Ticket.Role>=ClassCount || Ticket.Stage<=0 || Ticket.Stage>Remaining) return false;
        Remaining-=Ticket.Stage;
        Stages[Ticket.Role]+=Ticket.Stage;
    }
    if (Tracks.Num()!=ClassCount) return false;
    for (int32 Role=0;Role<ClassCount;++Role)
        if (Tracks[Role].SurvivalChests!=Stages[Role]) return false;
    return Remaining>=PaidMatches.Num();
}

EClaim UFrontierCareer::SpendKit(const FGuid& Owner,const FGuid& Run,int64 Action,int32 Slot,float& HP,float MaxHP)
{
    if (!Owner.IsValid() || Owner!=ProfileId || !Run.IsValid() || Action<=0) return EClaim::Failed;
    const int64 Done=KitActions.FindRef(Run);
    if (Action<=Done) return EClaim::AlreadyClaimed;
    // The local authority numbers successful uses contiguously, across all
    // three slots. An old action never heals twice, even after a later use.
    if (Action-1!=Done || PaidMatches.Contains(ReceiptKey(Run)) || bReadOnly ||
        Kits(Slot)<=0 || Slot<0 || Slot>2 || !FMath::IsFinite(HP) || !FMath::IsFinite(MaxHP) ||
        !(FrontierFirstAid::After(Slot,HP,MaxHP)>HP)) return EClaim::Failed;
    KitActions.Add(Run,Action);
    if (UseKit(Slot,HP,MaxHP)) return EClaim::Granted;
    if (Done) KitActions.Add(Run,Done);
    else KitActions.Remove(Run);
    return EClaim::Failed;
}

EClaim UFrontierCareer::Settle(const FGuid& Owner,const FExtraction& Result,
    const TArray<int32>& Defeated,bool bSolo,const FFrontierSoloRun* RunStats)
{
    FGuid Run;
    if (!Owner.IsValid() || Owner!=ProfileId || !FGuid::Parse(Result.Match,Run) || !Run.IsValid())
        return EClaim::Failed;
    if (!Result.bEligible) return EClaim::Ineligible;
    FExtraction Canonical=Result;
    Canonical.Match=ReceiptKey(Run);
    if (PaidMatches.Contains(Canonical.Match)) return EClaim::AlreadyClaimed;
    if (bReadOnly || !FrontierMissions::Playable(Result.Map) || Result.XP<0 || Result.Credits<0 ||
        Result.Supplies<0 || Result.Supplies>46)
        return EClaim::Failed;
    if (SurvivalReceipts.Contains(Run)) return EClaim::Failed;
    if (!bSolo) return RunStats?EClaim::Failed:ClaimCoop(Canonical,Defeated);

    // In solo, kills, deaths and objectives are already recorded as they happen.
    if (Result.Players!=1 || Result.Deaths!=0 || Result.Objectives<0 || Defeated.Num()>1024)
        return EClaim::Failed;
    for (int32 Id:Defeated)
        if (!FrontierEncounters::IsDrop(Id)) return EClaim::Failed;
    if (!RunStats || !SoloUnlocked(Result.Map) || RunStats->Kills<1 || RunStats->Respawns<0 ||
        !FMath::IsFinite(RunStats->Damage) || RunStats->Damage<0. || RunStats->Damage>=double(MAX_int64) ||
        !FMath::IsFinite(RunStats->Seconds) || RunStats->Seconds<=0. || RunStats->Seconds>MAX_int32) return EClaim::Failed;
    const auto Before=CampaignStats.FindRef(Result.Map);
    if (Before.Completions==MAX_int32) return EClaim::Failed;
    auto& Stats=CampaignStats.FindOrAdd(Result.Map);
    ++Stats.Completions;
    Stats.Kills=RunStats->Kills;
    Stats.Respawns=RunStats->Respawns;
    Stats.Damage=FMath::RoundToInt64(RunStats->Damage);
    Stats.Seconds=float(RunStats->Seconds);
    if (Stats.BestSeconds<=0.f || Stats.Seconds<Stats.BestSeconds) Stats.BestSeconds=Stats.Seconds;
    PaidMatches.Add(Canonical.Match);
    if (Record(Result.Role,EEvent::Evacuation,Result.XP,Result.Credits,Result.Map,&Defeated,
        Result.Supplies,RewardSlot(Result.Map,ERewardMode::Solo)))
        return EClaim::Granted;
    PaidMatches.Remove(Canonical.Match);
    if (Before.Completions) Stats=Before;
    else CampaignStats.Remove(Result.Map);
    return EClaim::Failed;
}

EClaim UFrontierCareer::SettlePvP(const FGuid& Owner,const FGuid& Run,int32 Role,int32 Variant,bool bEligible)
{
    if (!Owner.IsValid() || Owner!=ProfileId || !Run.IsValid() || SurvivalReceipts.Contains(Run)) return EClaim::Failed;
    return ClaimPvP(ReceiptKey(Run),Role,Variant,bEligible);
}

EClaim UFrontierCareer::SettlePvPMap(const FGuid& Owner,const FGuid& Run,int32 Role,int32 Variant,
    bool bEligible,int32 Map,int32 TeamSize)
{
    if (!Owner.IsValid() || Owner!=ProfileId || !Run.IsValid() || Run==Owner ||
        SurvivalReceipts.Contains(Run) || !FrontierPersonalLoot::ValidArena(Map,TeamSize)) return EClaim::Failed;
    return ClaimPvP(ReceiptKey(Run),Role,Variant,bEligible,ArenaSlot(Map,TeamSize,false));
}

EClaim UFrontierCareer::SettleTraining(const FGuid& Owner,const FGuid& Run,int32 Role,
    bool bEligible,int32 Map,int32 TeamSize)
{
    if (!Owner.IsValid() || Owner!=ProfileId || !Run.IsValid() || Run==Owner ||
        SurvivalReceipts.Contains(Run) || !FrontierPersonalLoot::ValidArena(Map,TeamSize)) return EClaim::Failed;
    if (!bEligible) return EClaim::Ineligible;
    if (!Tracks.IsValidIndex(Role)) return EClaim::Failed;
    const FString Match=ReceiptKey(Run);
    if (PaidMatches.Contains(Match)) return EClaim::AlreadyClaimed;

    // A flat payment outside the chest pipeline. Never draw equipment, claim
    // old training templates, convert fragments, recycle or touch PvP counters.
    using namespace FrontierPersonalLoot;
    if (bReadOnly || Materials.Num()!=6 || Credits>MAX_int32-TrainingCredits ||
        Materials[0]>MAX_int32-TrainingScrap) return EClaim::Failed;
    auto& Track=Tracks[Role];
    const auto Before=Track;
    const int32 PriorRecycled=RecycledAtGrant;
    Track.AddExperience(TrainingXP);
    Credits+=TrainingCredits;
    Materials[0]+=TrainingScrap;
    RecycledAtGrant=0;
    PaidMatches.Add(Match);
    if (Store()) return EClaim::Granted;
    PaidMatches.Remove(Match);
    Track=Before;
    Credits-=TrainingCredits;
    Materials[0]-=TrainingScrap;
    RecycledAtGrant=PriorRecycled;
    return EClaim::Failed;
}

const FFrontierMapReward* UFrontierCareer::ArenaReward(int32 Map,int32 TeamSize,bool bTraining) const
{
    if (bTraining || !FrontierPersonalLoot::ValidArena(Map,TeamSize)) return nullptr;
    return FirstRewards.Find(ArenaSlot(Map,TeamSize,false));
}

const FFrontierMapReward* UFrontierCareer::MapReward(int32 Map,bool bSolo) const
{
    if (!FrontierMissions::Playable(Map)) return nullptr;
    return FirstRewards.Find(RewardSlot(Map,bSolo?ERewardMode::Solo:ERewardMode::Coop));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierLedgerTest,"Frontier.Data.CareerLedger",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierLedgerTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    const TArray<int32> Kills={0,0};
    int32 Trials=0;
    for (int32 Position=1;Position<=FrontierMissions::Count;++Position)
    for (int32 Role=0;Role<6;++Role)
    for (int32 Size=1;Size<=3;++Size)
    {
        const int32 Map=FrontierMissions::Id(Position);
        const FGuid Run=FGuid::NewGuid();
        const auto Other=FGuid::NewGuid();
        auto* Save=C::NewSimulatedProfile();
        const FGuid Owner=Save->OwnerId();
        float HP=1.f;
        FExtraction R;
        R.Match=Run.ToString(EGuidFormats::DigitsWithHyphens).ToLower();
        R.Map=Map;
        R.Players=Size;
        R.Role=Role;
        R.XP=37;
        R.Credits=170;
        R.Supplies=4;
        R.Objectives=2;
        R.Deaths=Size>1?1:0;
        const bool Solo=Size==1;
        const FFrontierSoloRun Complete{3,0,500.,12.};
        if (Solo && !Save->CompletePriorForTests(Map)) return false;
        Save->SmallLeft=Save->SmallRight=Save->LargeKits=2;
        const int32 OtherChests=Save->ForRole((Role+1)%6).Chests;
        const int64 Base=Save->Revision;
        const int32 Previous=Save->PaidMatches.Num();
        const int32 OldChests=Save->ForRole(Role).Chests;
        if (!TestTrue(TEXT("Ownership, eligibility and ordering before any write"),
            Save->IsTransientCareer() && Save->Settle(Owner,R,Kills,Solo,Solo?&Complete:nullptr)==EClaim::Ineligible &&
            Save->SpendKit(Other,Run,1,1,HP,100)==EClaim::Failed &&
            Save->SpendKit(Owner,Run,2,1,HP,100)==EClaim::Failed &&
            Save->SpendKit(Owner,Run,1,-1,HP,100)==EClaim::Failed &&
            Save->Revision==Base+0 && Save->KitActions.IsEmpty() && HP==1)) return false;
        for (int32 Slot=0;Slot<3;++Slot)
        {
            HP=1.f;
            if (!TestTrue(TEXT("Exactly one debit and one heal per confirmed command"),
                Save->SpendKit(Owner,Run,Slot+1,Slot,HP,100)==EClaim::Granted &&
                HP==(Slot==2?81.f:51.f) && Save->Kits(Slot)==1 && Save->Revision==Base+Slot+1)) return false;
            HP=5.f;
            if (!TestTrue(TEXT("Reordered, modified duplicate cannot heal or charge another slot"),
                Save->SpendKit(Owner,Run,1,(Slot+1)%3,HP,100)==EClaim::AlreadyClaimed &&
                HP==5 && Save->Revision==Base+Slot+1)) return false;
        }
        R.bEligible=true;
        Save->Credits=MAX_int32;
        if (!TestTrue(TEXT("Rejected rewards cannot close a run or change counters"),
            Save->Settle(Other,R,Kills,Solo,Solo?&Complete:nullptr)==EClaim::Failed &&
            Save->Settle(Owner,R,Kills,Solo,Solo?&Complete:nullptr)==EClaim::Failed && Save->Revision==Base+3 &&
            Save->PaidMatches.Num()==Previous && Save->ForRole(Role).Chests==OldChests && !Save->ForRole(Role).Bosses &&
            Save->Sighting(0)==0 && Save->GetCredits()==MAX_int32)) return false;
        Save->Credits=0;
        if (!TestTrue(TEXT("Retry after rollback produces a complete grant"),
            Save->Settle(Owner,R,Kills,Solo,Solo?&Complete:nullptr)==EClaim::Granted && Save->Revision==Base+4 &&
            Save->ForRole(Role).Chests==1+OldChests && Save->ForRole(Role).Experience==37 &&
            Save->ForRole(Role).Deaths==R.Deaths && Save->ForRole(Role).Objectives==(Solo?0:2) &&
            Save->GetCredits()>=170 && Save->HasSavedOwner() &&
            Save->Sighting(FrontierMissions::BossPage(Map))==(Solo?0:2))) return false;
        const int32 Credits=Save->Credits,Premium=Save->Premium,Items=Save->Items.Num();
        const auto Mats=Save->Materials;
        const int32 Left=Save->Kits(0);
        R.Match=ReceiptKey(Run);
        R.Role=(Role+1)%6;
        R.XP=100000;
        if (!TestTrue(TEXT("Changing mode, format or class does not mint another reward"),
            Save->Settle(Owner,R,Kills,Solo,Solo?&Complete:nullptr)==EClaim::AlreadyClaimed &&
            Save->SettlePvP(Owner,Run,R.Role,0,true)==EClaim::AlreadyClaimed &&
            Save->SpendKit(Owner,Run,4,0,HP,100)==EClaim::Failed &&
            Save->Revision==Base+4 && Save->PaidMatches.Num()==Previous+1 && Save->GetCredits()==Credits &&
            Save->Premium==Premium && Save->Materials==Mats && Save->Items.Num()==Items &&
            Save->Kits(0)==Left && HP==5 && Save->ForRole(R.Role).Chests==OtherChests)) return false;
        ++Trials;
    }
    if (!TestEqual(TEXT("All map, class and party combinations"),Trials,FrontierMissions::Count*6*3)) return false;
    AddInfo(FString::Printf(TEXT("FRONTIER_LEDGER PASS cases=%d maps=%d roles=6 sizes=3"),Trials,FrontierMissions::Count));
    return true;
}
#endif
