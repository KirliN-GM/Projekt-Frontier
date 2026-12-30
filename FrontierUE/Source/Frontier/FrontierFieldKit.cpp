#include "FrontierCareer.h"
#include "FrontierArmory.h"
#include "FrontierAffixes.h"
#include "Misc/Crc.h"

namespace FrontierIssue
{
    // One copy per mount and class. Do not let another class consuming the
    // same armour weight steal a milestone, or level-up re-roll a chest.
    constexpr int32 Levels[]={2,3,5,6,8,9,4,11};
    constexpr const TCHAR* Weapons[]={TEXT("Polaris"),TEXT("Strix"),TEXT("Volt"),
        TEXT("Prism"),TEXT("Rampart"),TEXT("Rook")};
    static_assert(UE_ARRAY_COUNT(Weapons)==FrontierStash::RoleCount);
    FString Key(int32 ClassId,int32 Piece)
    {
        return FString::Printf(TEXT("issue15-%d-%d"),ClassId,Piece);
    }
}

int32 UFrontierCareer::RackCapacity() const
{
    int32 Limit=FrontierBase::Capacity(GetColony().Levels[1]);
    for (const auto& Item:Items)
        if (!Item.bPending && Item.OnRack()) ++Limit;
    return Limit;
}

bool UFrontierCareer::EnsureFieldKit()
{
    if (bReadOnly || Tracks.Num()!=ClassCount) return false;
    const int32 Count=Items.Num();
    // Work on a small draft. No modification of existing serials, builds,
    // favourites, weapon bindings or rolls, including for a migrated career.
    TArray<FFrontierItem> Draft;
    TSet<FString> Existing;
    for (const auto& Item:Items) if (Item.IsIssued()) Existing.Add(Item.InstanceId);
    for (int32 Role=0;Role<ClassCount;++Role)
    {
        const int32 Level=Tracks[Role].Level;
        for (int32 N=0;N<UE_ARRAY_COUNT(FrontierIssue::Levels);++N)
        {
            if (Level<FrontierIssue::Levels[N]) continue;
            const FString Serial=FrontierIssue::Key(Role,N);
            if (Existing.Contains(Serial)) continue;
            const FString Id=N<6?FString::Printf(TEXT("armor-%d-%d"),N,FrontierStash::ArmorWeights[Role]):
                FString(N==6?FrontierStash::Starters[Role]:FrontierIssue::Weapons[Role]);
            const auto* Model=Library(N==7?2:1).FindByPredicate(
                [&](const FFrontierItem& Pick){return Pick.Id==Id;});
            if (!Model || !Model->FitsClass(Role) || Model->RequiredLevel>Level) return false;
            auto& Next=Draft.Add_GetRef(*Model);
            Next.InstanceId=Serial;
            Next.SourceMap=N==7?8:N==6?3:5;
            if (Next.Grade>=2) Next.BonusSeed=FMath::Max(1u,FCrc::StrCrc32(*Serial,ProfileId.A));
        }
    }
    if (!Draft.Num())
    {
        // Old saves counted the six starter guns against storage. Release
        // waiting loot as soon as the freed space becomes available.
        if (Items.ContainsByPredicate([](const FFrontierItem& I){return I.bPending;}) &&
            StorageUsed()<FrontierBase::Capacity(GetColony().Levels[1])) return Store();
        return true;
    }
    if (Count>32768-Draft.Num()) return false;
    Items.Append(MoveTemp(Draft));
    if (Store()) return true;
    Items.SetNum(Count);
    return false;
}

int32 UFrontierCareer::FieldUpgrades(int32 Role,TArray<int32>* Picks) const
{
    if (Picks) Picks->Reset();
    if (bReadOnly || !Tracks.IsValidIndex(Role) || Tracks[Role].Level<2) return 0;
    if (!Picks && IssueRole==Role && IssueRevision==Revision) return IssueCount;
    // 0..5 armour, 6 main, 7 reserve. Only fill holes or replace a plain
    // starter. Keep customised weapons, sidearm choices and preset references.
    int32 Options[8];
    for (int32& I:Options) I=INDEX_NONE;
    const FString Prefix=FString::Printf(TEXT("issue15-%d-"),Role);
    for (int32 I=0;I<Items.Num();++I)
    {
        const auto& Item=Items[I];
        if (!Item.InstanceId.StartsWith(Prefix,ESearchCase::CaseSensitive) ||
            !CanEquip(Role,I) || Item.IsEquipped(Role) || Item.IsSecondary(Role)) continue;
        if (Item.ArmorType>=0) Options[Item.ArmorType]=I;
        else if (Item.Grade==2) Options[6]=I;
        else Options[7]=I;
    }
    int32 Changes=0;
    const int32 Main=EquippedAt(Role,0);
    const bool Starter=Main==INDEX_NONE || (Items[Main].OnRack() && Items[Main].Grade<2 &&
        !Items[Main].Rank && !Items[Main].Fitting && !Items[Main].Livery && !Items[Main].bFavorite);
    if (Options[6]==INDEX_NONE && Starter && (Main==INDEX_NONE || Items[Main].Grade==0))
        Swap(Options[6],Options[7]);
    for (int32 N=0;N<8;++N)
    {
        const int32 I=Options[N];
        const int32 Prev=N<6?EquippedAt(Role,FrontierStash::ArmorBase+N):N==6?Main:SecondaryAt(Role);
        if (I==INDEX_NONE) continue;
        if (Prev!=INDEX_NONE)
        {
            const auto& Old=Items[Prev];
            if (N==7 || (N==6 && !Starter) || Old.Grade>=Items[I].Grade || Old.Rank ||
                Old.Fitting || Old.bFavorite || Old.Livery || Old.Stars || Old.SourceMap>Items[I].SourceMap) continue;
        }
        ++Changes;
        if (Picks) Picks->Add(N==7?~I:I);
    }
    if (!Picks)
    {
        IssueRole=Role;
        IssueRevision=Revision;
        IssueCount=Changes;
    }
    return Changes;
}

bool UFrontierCareer::EquipFieldKit(int32 Role)
{
    TArray<int32> Picks;
    if (!FieldUpgrades(Role,&Picks)) return false;
    const int32 Bit=1<<Role;
    const int32 OldMain=EquippedAt(Role,0);
    const int32 OldSide=SecondaryAt(Role);
    TArray<int32> OldMounts;
    for (const int32 Pick:Picks)
    {
        if (Pick<0) { Items[~Pick].SideMask|=Bit; continue; }
        const int32 Prev=EquippedAt(Role,Items[Pick].Slot());
        if (Prev>=0)
        {
            OldMounts.Add(Prev);
            Items[Prev].RoleMask&=~Bit;
        }
        Items[Pick].RoleMask|=Bit;
    }
    // When the second issue gun replaces the first, park the latter in
    // the still-empty secondary slot. Never overwrite an existing backup.
    const bool Park=OldSide<0 && OldMounts.Contains(OldMain) && Items[OldMain].IsIssued() &&
        !Picks.ContainsByPredicate([](int32 N){return N<0;});
    if (Park) Items[OldMain].SideMask|=Bit;
    IndexedRevision=IndexedBuilds=-1;
    if (Store()) return true;
    if (Park) Items[OldMain].SideMask&=~Bit;
    for (const int32 Pick:Picks)
        if (Pick<0) Items[~Pick].SideMask&=~Bit;
        else Items[Pick].RoleMask&=~Bit;
    for (const int32 Prev:OldMounts) Items[Prev].RoleMask|=Bit;
    IndexedRevision=IndexedBuilds=-1;
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierFieldKitTest,"Frontier.Data.ClassIssue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|
    EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)

bool FFrontierFieldKitTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    using namespace FrontierStash;
    for (int32 Role=0;Role<RoleCount;++Role)
    {
        auto* Pilot=C::NewSimulatedProfile();
        // Full storage must never delay the class issue, even at warehouse 0.
        Pilot->Materials.Init(500,6);
        if (!Pilot->RecordObjective(Role) || !TestEqual(TEXT("Rack is separate from cargo"),Pilot->StorageUsed(),10)) return false;
        for (int32 Level=1;Level<=11;++Level)
        {
            Pilot->Tracks[Role].Level=Level;
            if (!TestTrue(TEXT("Issue a level once"),Pilot->EnsureFieldKit() && Pilot->EnsureFieldKit())) return false;
            int32 Pieces=0;
            for (const int32 Milestone:FrontierIssue::Levels) if (Level>=Milestone) ++Pieces;
            if (!TestTrue(TEXT("Only reached milestones, no duplicates, no storage cost"),
                Pilot->Items.Num()==RoleCount+Pieces && Pilot->StorageUsed()==10)) return false;
            if (Pilot->FieldUpgrades(Role)>0)
            {
                if (!TestTrue(TEXT("One touch equips available upgrades"),
                    Pilot->EquipFieldKit(Role) && !Pilot->FieldUpgrades(Role))) return false;
            }
        }
        const int32 Main=Pilot->EquippedAt(Role,0);
        const int32 Side=Pilot->SecondaryAt(Role);
        if (!TestTrue(TEXT("Class weapon, legal backup and a real rare affix"),
            Main>=0 && Side>=0 && Pilot->Items[Main].Grade==2 && Pilot->Items[Main].BonusCount()==1 &&
            Pilot->Items[Main].FitsClass(Role) && Pilot->Items[Side].Grade==1 &&
            Pilot->Items[Side].FitsClass(Role))) return false;
        for (int32 Slot=ArmorBase;Slot<ArmorBase+6;++Slot)
        {
            const int32 At=Pilot->EquippedAt(Role,Slot);
            if (!TestTrue(TEXT("Full usable green set on this class"),
                At>=0 && !Pilot->Items[At].bPending && Pilot->Items[At].Grade==1 &&
                Pilot->Items[At].FitsClass(Role))) return false;
        }
        TArray<uint8> Image;
        if (!UGameplayStatics::SaveGameToMemory(Pilot,Image)) return false;
        auto* Back=Cast<C>(UGameplayStatics::LoadGameFromMemory(Image));
        if (!TestTrue(TEXT("Save round-trip preserves exact serials and sidearm"),
            Back && Back->PrepareStash() && Back->Valid() && Back->EnsureFieldKit() &&
            Back->Items.Num()==RoleCount+8 && Back->EquippedAt(Role,0)==Main &&
            Back->SecondaryAt(Role)==Side && Back->Items[Main].BonusSeed==Pilot->Items[Main].BonusSeed))
            return false;
    }
    auto* Old=C::NewSimulatedProfile();
    Old->Tracks[1].Level=11;
    const auto Slot=Old->SlotBase;
    Old->SlotBase.Empty();
    if (!TestTrue(TEXT("Missing slot rolls back issue"),!Old->EnsureFieldKit() && Old->Items.Num()==RoleCount)) return false;
    Old->SlotBase=Slot;
    if (!TestTrue(TEXT("Existing level eleven profile catches up without switching loadout"),
        Old->EnsureFieldKit() && Old->FieldUpgrades(1)==8 && Old->EquippedAt(1,0)==1 &&
        Old->FieldUpgrades(0)==0 && !Old->EquipFieldKit(0))) return false;
    Old->SlotBase.Empty();
    if (!TestTrue(TEXT("Missing slot rolls back all eight mounts"),
        !Old->EquipFieldKit(1) && Old->FieldUpgrades(1)==8 && Old->EquippedAt(1,0)==1 &&
        Old->EquippedAt(1,ArmorBase)<0 && Old->SecondaryAt(1)<0)) return false;
    Old->SlotBase=Slot;
    Old->Items[1].bFavorite=true;
    if (!TestTrue(TEXT("Preserve favourite and do not repeat or mint materials"),
        Old->EquipFieldKit(1) && Old->EquippedAt(1,0)==1 && Old->Items[1].bFavorite &&
        Old->SecondaryAt(1)>=0 && !Old->EquipFieldKit(1) && Old->Valid() &&
        !Old->Quote(1,RoleCount,FrontierForge::Recycle,0).Available())) return false;
    AddInfo(TEXT("FRONTIER_ISSUE PASS classes=6 levels=66 full_storage=6 old=1 rollback=2"));
    return !HasAnyErrors();
}
#endif
