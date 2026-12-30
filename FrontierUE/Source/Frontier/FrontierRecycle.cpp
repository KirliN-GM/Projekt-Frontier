#include "FrontierRecycle.h"
#include "FrontierAffixes.h"
#include "FrontierCareer.h"

int32 UFrontierCareer::AutoRecycleRules() const
{
    return FrontierRecycle::Safe(RecyclePolicy);
}

bool UFrontierCareer::ConfigureAutoRecycle(int32 Rules,int64 ExpectedRevision)
{
    if (bReadOnly || Revision!=ExpectedRevision || !FrontierRecycle::Valid(Rules)) return false;
    if (Rules==RecyclePolicy) return true;
    const int32 Previous=RecyclePolicy;
    RecyclePolicy=Rules;
    if (Store()) return true;
    RecyclePolicy=Previous;
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRecycleTest, "Frontier.Data.AutoRecycle",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierRecycleTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    namespace R=FrontierRecycle;
    using FrontierPersonalLoot::EClaim;
    constexpr int32 Rules=R::All & ~R::KeepTwo;
    constexpr int32 Role=1;
    auto* Save=C::NewSimulatedProfile();
    const int32 At=Save->Items.Num();
    FFrontierMapReward Gear;
    Gear.Grade=1;
    Gear.SourceMap=4;
    Gear.Models={TEXT("armor-1-0"),TEXT("Vektor")};
    if (!TestTrue(TEXT("Old careers default to off, no retroactive changes"),
        !(Save->AutoRecycleRules() & R::Enabled) && Save->GrantModels(Gear) && Save->GrantModels(Gear) &&
        Save->Items.Num()==At+4 && !Save->LastRecycled() && !Save->Materials[1] &&
        !Save->ConfigureAutoRecycle(R::Enabled,0) && !Save->ConfigureAutoRecycle(256,0) &&
        !Save->ConfigureAutoRecycle(Rules,1) && Save->ConfigureAutoRecycle(Rules,0) &&
        Save->Items.Num()==At+4 && Save->Revision==1)) return false;
    auto Chestplate=Save->Items[At];
    auto Weapon=Save->Items[At+1];
    Chestplate.InstanceId=TEXT("new-plate");
    Weapon.InstanceId=TEXT("new-rifle");
    Chestplate.bPending=Weapon.bPending=true;
    for (int32 Flags=0;Flags<=R::All;++Flags)
    {
        TGuardValue<int32> Policy(Save->RecyclePolicy,Flags);
        const bool Expected=R::Valid(Flags) && (Flags & R::Enabled) && (Flags & R::Uncommon) && (Flags & R::IncludeEqual);
        if (!TestTrue(TEXT("All 256 masks, including invalid rules, fail closed"),
            Save->CanAutoRecycle(Chestplate)==bool(Expected && (Flags & R::Armor)) &&
            Save->CanAutoRecycle(Weapon)==bool(Expected && (Flags & R::Weapons)))) return false;
    }

    // Only the fresh object from GrantModels may be intercepted. Simulate
    // each protection on a fresh roll with a guaranteed stronger copy.
    FFrontierItem Candidate=Weapon;
    Candidate.InstanceId=TEXT("new-drop");
    Candidate.bPending=true;
    Candidate.SourceMap=2;
    if (!TestTrue(TEXT("Weaker duplicate"),Save->CanAutoRecycle(Candidate))) return false;
    for (int32 I=0;I<10;++I)
    {
        auto Protected=Candidate;
        switch(I)
        {
        case 0: Protected.RoleMask=1; break;
        case 1: Protected.SideMask=1; break;
        case 2: Protected.bFavorite=true; break;
        case 3: Protected.Fitting=1; break;
        case 4: Protected.Livery=1; break;
        case 5: Protected.Rank=1; break;
        case 6: Protected.Stars=1; break;
        case 7: Protected.InstanceId=TEXT("issue15-test"); break;
        case 8: Protected.bPending=false; break;
        case 9: Protected.SourceMap=5; break;
        }
        if (!TestFalse(TEXT("Protect serial, ownership and improvements"),Save->CanAutoRecycle(Protected))) return false;
    }
    const auto ProtectedSerial=Save->Items[At].InstanceId;
    Save->Items[At].bFavorite=true;
    {
        TGuardValue<int32> Policy(Save->RecyclePolicy,Rules | R::KeepTwo);
        TGuardValue<FString> Issued(Save->Items[At].InstanceId,FString(TEXT("issue15-existing")));
        if (!TestFalse(TEXT("Issued copies cannot supply a missing duplicate"),Save->CanAutoRecycle(Chestplate))) return false;
    }
    if (!TestTrue(TEXT("Only newly rolled duplicates become materials, never old favorites"),
        Save->GrantModels(Gear) && Save->LastRecycled()==2 && Save->Materials[1]==4 &&
        Save->Items.Num()==At+4 && Save->Items[At].InstanceId==ProtectedSerial && Save->Items[At].bFavorite)) return false;
    {
        TGuardValue<int32> Full(Save->Materials[1],MAX_int32-1);
        if (!TestTrue(TEXT("Keep the item if material storage would overflow"),
            Save->GrantModels(Gear) && Save->Items.Num()==At+6 && !Save->LastRecycled() &&
            Save->Materials[1]==MAX_int32-1)) return false;
    }
    Gear.Grade=2;
    Gear.BonusSeed=231;
    if (!TestTrue(TEXT("Do not strip future level gear"),
        Save->GrantModels(Gear) && !Save->LastRecycled() && Save->GrantModels(Gear) && !Save->LastRecycled())) return false;
    Save->Tracks[Role].Level=11;
    if (!TestTrue(TEXT("Matching rare perk accepted at level"),
        Save->GrantModels(Gear) && Save->LastRecycled()==2 && Save->Materials[2]==4)) return false;
    auto Alternative=Save->Items.Last();
    Alternative.InstanceId=TEXT("second-perk");
    const auto Current=FrontierAffixes::Roll(2,false,Alternative.BonusSeed).Entries[0].Stat;
    Alternative.BonusSeed=1;
    if (FrontierAffixes::Roll(2,false,1).Entries[0].Stat==Current) Alternative.BonusSeed=0x9E3779B9u;
    if (!TestTrue(TEXT("Keep a different bonus on the same rare weapon"),
        FrontierAffixes::Roll(2,false,Alternative.BonusSeed).Entries[0].Stat!=Current &&
        !Save->CanAutoRecycle(Alternative))) return false;
    Gear.Grade=3;
    Save->Tracks[Role].Level=35;
    if (!TestTrue(TEXT("Protect epic and higher tiers"),
        Save->GrantModels(Gear) && Save->GrantModels(Gear) && !Save->LastRecycled())) return false;
    Gear.Grade=1;
    Gear.Models={FrontierPersonalLoot::PvPId(1,0)};
    if (!TestTrue(TEXT("Protect PvP armor duplicates"),
        Save->GrantModels(Gear) && Save->GrantModels(Gear) && !Save->LastRecycled())) return false;

    auto* Pilot=C::NewSimulatedProfile();
    const auto Owner=Pilot->OwnerId();
    if (!Pilot->ConfigureAutoRecycle(Rules,0)) return false;
    Gear.Models={TEXT("armor-1-0"),TEXT("Vektor")};
    Gear.Credits=200;
    Gear.Materials.Init(0,6);
    Gear.Materials[0]=1;
    Pilot->FirstRewards.Add(C::RewardSlot(4,C::ERewardMode::Coop),Gear);
    FrontierPersonalLoot::FExtraction Win;
    Win.Map=4; Win.Role=Role; Win.Players=2; Win.bEligible=true;
    Win.Match=FGuid::NewGuid().ToString();
    if (!TestTrue(TEXT("First owned copy of each type survives"),
        Pilot->Settle(Owner,Win,{})==EClaim::Granted && !Pilot->LastRecycled() && Pilot->Items.Num()==At+2)) return false;
    Win.Match=FGuid::NewGuid().ToString();
    {
        TGuardValue<FString> NoSlot(Pilot->SlotBase,FString());
        if (!TestTrue(TEXT("Failed grant cannot pay, discard or spend a receipt"),
            Pilot->Settle(Owner,Win,{})==EClaim::Failed && !Pilot->LastRecycled() &&
            Pilot->Materials[1]==0 && Pilot->PaidMatches.Num()==1 && Pilot->Items.Num()==At+2 &&
            !Pilot->ConfigureAutoRecycle(0,Pilot->Revision) && Pilot->AutoRecycleRules()==Rules)) return false;
    }
    if (!TestTrue(TEXT("One grant and no payout duplication"),
        Pilot->Settle(Owner,Win,{})==EClaim::Granted && Pilot->LastRecycled()==2 &&
        Pilot->Settle(Owner,Win,{})==EClaim::AlreadyClaimed && Pilot->Materials[1]==4 &&
        Pilot->Items.Num()==At+2 && Pilot->MapReward(4,false)->Models==Gear.Models)) return false;
    TArray<uint8> Bytes;
    if (!UGameplayStatics::SaveGameToMemory(Pilot,Bytes)) return false;
    auto* Restored=Cast<C>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestTrue(TEXT("Rules and materials survive reload, transient display counter does not"),
        Restored && Restored->PrepareStash() && Restored->Valid() && Restored->AutoRecycleRules()==Rules &&
        !Restored->LastRecycled() && Restored->Settle(Owner,Win,{})==EClaim::AlreadyClaimed &&
        Restored->Materials[1]==4 && Restored->Items.Num()==At+2)) return false;
    Restored->SlotBase=Pilot->SlotBase;
    FFrontierMapReward Duel;
    Duel.SourceMap=4; Duel.Grade=1; Duel.PvPVariant=1;
    Duel.Models={FrontierPersonalLoot::PvPId(1,0),TEXT("Vektor")};
    Restored->FirstRewards.Add(C::ArenaSlot(4,3,true),Duel);
    const auto Run=FGuid::NewGuid();
    {
        TGuardValue<FString> NoSlot(Restored->SlotBase,FString());
        if (!TestTrue(TEXT("Restore bot arena materials after failed save"),
            Restored->SettleTraining(Owner,Run,Role,true,4,3)==EClaim::Failed &&
            Restored->Items.Num()==At+2 && Restored->Materials[1]==4 && !Restored->LastRecycled())) return false;
    }
    return TestTrue(TEXT("Keep PvP armor and recycle matching weapon exactly once"),
        Restored->SettleTraining(Owner,Run,Role,true,4,3)==EClaim::Granted &&
        Restored->SettleTraining(Owner,Run,Role,true,4,3)==EClaim::AlreadyClaimed &&
        Restored->Materials[1]==6 && Restored->Items.Num()==At+3 && Restored->LastRecycled()==1 &&
        Restored->Items.Last().Id==Duel.Models[0] && Restored->Valid());
}
#endif

bool UFrontierCareer::CanAutoRecycle(const FFrontierItem& Pick) const
{
    using namespace FrontierRecycle;
    const int32 Policy=AutoRecycleRules();
    if (!(Policy & Enabled) || !Pick.bPending || Pick.OnRack() || Pick.Id.StartsWith(TEXT("PVP-")) ||
        Pick.bFavorite || Pick.RoleMask || Pick.SideMask || Pick.Rank || Pick.Stars || Pick.Fitting || Pick.Livery ||
        Pick.Grade<0 || Pick.Grade>2 || !(Policy & (Common<<Pick.Grade))) return false;
    const bool IsArmor=Pick.ArmorType>=0;
    if (!(Policy & (IsArmor ? Armor : Weapons)) || (!IsArmor && Pick.Slot()!=0)) return false;
    // Keep future equipment until at least one compatible class can use it.
    bool Usable=false;
    for (const auto& Track:Tracks)
        if (Track.Level>=Pick.RequiredLevel && Pick.FitsClass(Track.ClassId)) { Usable=true; break; }
    if (!Usable) return false;

    // Compare the same set, slot, weight and model. A rare drop with a
    // different perk is a new option even when its base power is lower.
    const auto Roll=FrontierAffixes::Roll(Pick.Grade,IsArmor,Pick.BonusSeed);
    if (Roll.Num!=FrontierAffixes::Count(Pick.Grade)) return false;
    const int32 Power=FrontierAffixes::MapPct(Pick.SourceMap);
    int32 Required=(Policy & KeepTwo) ? 2 : 1;
    for (const auto& Owned:Items)
    {
        if (Owned.Grade!=Pick.Grade || Owned.ArmorType!=Pick.ArmorType || Owned.Weight!=Pick.Weight ||
            Owned.Id!=Pick.Id || Owned.OnRack() || Owned.SourceMap<=0 ||
            Owned.RequiredLevel>Pick.RequiredLevel || Owned.InstanceId==Pick.InstanceId) continue;
        const int32 OtherPower=FrontierAffixes::MapPct(Owned.SourceMap);
        if (OtherPower<Power || (OtherPower==Power && !(Policy & IncludeEqual))) continue;
        if (Roll.Num)
        {
            const auto Other=FrontierAffixes::Roll(Owned.Grade,IsArmor,Owned.BonusSeed);
            if (Other.Num!=1 || Other.Entries[0].Stat!=Roll.Entries[0].Stat ||
                Other.Entries[0].Value<Roll.Entries[0].Value) continue;
        }
        // A copy in transit belongs to the player too. Do not remove it,
        // reorder the queue or consume the serial referenced by a preset.
        if (--Required==0) return true;
    }
    return false;
}
