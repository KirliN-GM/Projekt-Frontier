#include "FrontierCareer.h"
#include "FrontierFirstAid.h"
#include "FrontierCargo.h"
#include "FrontierEncounterRules.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#endif

namespace
{
    constexpr int32 MaxCareerBytes = 32 * 1024 * 1024;
    // The rendered menu probe always starts fresh, including on repeated runs. Native
    // persistence tests exercise real file writes separately under unique test names.
    bool IsMemoryCareer(const FString& Base)
    {
#if !UE_BUILD_SHIPPING
        return Base==TEXT("FrontierCareer_FrontierMenuTest");
#else
        return false;
#endif
    }
    FString CareerSlotBase()
    {
#if !UE_BUILD_SHIPPING
        for (const TCHAR* Mode : { TEXT("FrontierMenuTest"), TEXT("FrontierVerify"), TEXT("FrontierStickTest") })
            if (FParse::Param(FCommandLine::Get(), Mode)) return FString(TEXT("FrontierCareer_")) + Mode;
#endif
        return TEXT("FrontierCareer");
    }

    // Reject torn writes before passing variable-length fields to the engine's save reader.
    bool StoreCareerCopy(UFrontierCareer* Career, const FString& Slot)
    {
        TArray<uint8> Bytes;
        if (!UGameplayStatics::SaveGameToMemory(Career, Bytes) || Bytes.IsEmpty()
            || Bytes.Num() > MaxCareerBytes - int32(sizeof(uint32))) return false;
        const uint32 Checksum = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
        Bytes.Append(reinterpret_cast<const uint8*>(&Checksum), sizeof(Checksum));
        if (!UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0)) return false;
        TArray<uint8> Check;
        return UGameplayStatics::LoadDataFromSlot(Check, Slot, 0) && Check == Bytes;
    }

    UFrontierCareer* LoadCareerCopy(const FString& Slot)
    {
        TArray<uint8> Bytes;
        if (!UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) || Bytes.Num() < 12 || Bytes.Num() > MaxCareerBytes)
            return nullptr;
        const int32 Size = Bytes.Num() - int32(sizeof(uint32));
        uint32 Stored = 0;
        FMemory::Memcpy(&Stored, Bytes.GetData() + Size, sizeof(Stored));
        if (FCrc::MemCrc32(Bytes.GetData(), Size) != Stored) return nullptr;
        Bytes.SetNum(Size);
        return Cast<UFrontierCareer>(UGameplayStatics::LoadGameFromMemory(Bytes));
    }
}

int32 FFrontierCareerStats::Threshold() const
{
    // Match Campaign/Scripts/PlayerProgression.cs, including midpoint-to-even rounding.
    return Level >= MaxLevel ? 0 : int32(FMath::RoundHalfToEven(100.0 * FMath::Pow(1.08, double(Level - 1))));
}

bool UFrontierCareer::Valid() const
{
    if (!FrontierFirstAid::Valid(SmallLeft,SmallRight,LargeKits)) return false;
    if (Version != CurrentVersion || Revision <= 0 || Credits < 0 || Tracks.Num() != ClassCount) return false;
    for (int32 I = 0; I < ClassCount; ++I)
    {
        const auto& T = Tracks[I];
        if (T.ClassId != I || T.Deaths < 0 || T.Objectives < 0 || T.Bosses < 0 ||
            T.Chests < 0 || T.Evacuations < T.Chests || T.Level < 1 || T.Level > T.MaxLevel ||
            T.Experience < 0 || (T.Level == T.MaxLevel ? T.Experience != 0 : T.Experience >= T.Threshold()))
            return false;
    }
    if (!Encounters.IsEmpty() && Encounters.Num()!=42) return false;
    for (int32 Value:Encounters) if (Value<0) return false;
    return ValidStash() && ValidBase() && ValidBuilds();
}

UFrontierCareer* UFrontierCareer::ReadSlot(const FString& Base)
{
    UFrontierCareer* Best = nullptr;
    bool Damaged = false, Newer = false;
    for (const TCHAR* Suffix : { TEXT("_A"), TEXT("_B") })
    {
        if (IsMemoryCareer(Base)) break;
        const FString Name = Base + Suffix;
        if (!UGameplayStatics::DoesSaveGameExist(Name, 0)) continue;
        auto* Copy = LoadCareerCopy(Name);
        if (Copy && Copy->Version > CurrentVersion) Newer = true;
        else if (!Copy || !Copy->PrepareStash() || !Copy->Valid()) Damaged = true;
        else if (!Best || Copy->Revision > Best->Revision) Best = Copy;
    }
    const bool Recovered = Best && Damaged;
    bool ReadOnly = Newer || (!Best && Damaged);
    if (!Best)
    {
        Best = NewObject<UFrontierCareer>();
        Best->Tracks.SetNum(ClassCount);
        for (int32 I = 0; I < ClassCount; ++I) Best->Tracks[I].ClassId = I;
        if (!Best->PrepareStash()) ReadOnly = true;
    }
    Best->SlotBase = Base;
    Best->bReadOnly = ReadOnly;
    Best->bRecovered = Recovered;
    return Best;
}

UFrontierCareer* UFrontierCareer::Read()
{
    return ReadSlot(CareerSlotBase());
}

const FFrontierCareerStats& UFrontierCareer::ForRole(int32 RoleIndex) const
{
    static const FFrontierCareerStats Empty;
    return Tracks.IsValidIndex(RoleIndex) ? Tracks[RoleIndex] : Empty;
}

bool UFrontierCareer::Store()
{
    if (bReadOnly || SlotBase.IsEmpty() || Revision == MAX_int64) return false;
    // Never let an old instance replace a newer snapshot after travel or another PIE session.
    const bool Memory=IsMemoryCareer(SlotBase);
    const auto* OnDisk = Memory?nullptr:ReadSlot(SlotBase);
    if (OnDisk && (OnDisk->IsReadOnly() || OnDisk->Revision != Revision))
    {
        bReadOnly = true;
        return false;
    }
    if (Materials.Num()!=6 || (!Shelves.IsEmpty() && Shelves.Num()!=6)) return false;
    const auto Before=Shelves;
    const bool Next=bArmorNext;
    if (Shelves.IsEmpty()) Shelves.Init(0,6);
    TArray<int32> Released;
    FrontierCargo::Settle(Items,Items.Num(),Shelves,Materials,bArmorNext,FrontierBase::Capacity(GetColony().Levels[1]),
        [&](int32 Pick){Released.Add(Pick);});
    ++Revision;
    // A and B alternate. The previous good generation is untouched even on a failed write.
    const FString Target = SlotBase + ((Revision % 2) ? TEXT("_A") : TEXT("_B"));
    const auto Persist=[&]()
    {
        if (!Memory) return StoreCareerCopy(this,Target);
        TArray<uint8> Bytes;
        if (!UGameplayStatics::SaveGameToMemory(this,Bytes) || Bytes.Num()>MaxCareerBytes-int32(sizeof(uint32))) return false;
        auto* Loaded=Cast<UFrontierCareer>(UGameplayStatics::LoadGameFromMemory(Bytes));
        return Loaded && Loaded->Revision==Revision && Loaded->PrepareStash() && Loaded->Valid();
    };
    if (!Valid() || !Persist())
    {
        --Revision;
        for (int32 Pick:Released) Items[Pick].bPending=true;
        Shelves=Before;
        bArmorNext=Next;
        return false;
    }
    bLogDirty=false;
    return true;
}

void UFrontierCareer::Observe(int32 Id,bool bKill)
{
    if (bReadOnly || Id<0 || Id>=42) return;
    if (Id>=26) Observe(FrontierEncounters::Finals[Id-26].Boss,bKill);
    if (Encounters.IsEmpty()) Encounters.Init(0,42);
    int32& Value=Encounters[Id];
    if (Value==MAX_int32 || (Value && !bKill)) return;
    Value=FMath::Max(1,Value)+(bKill?1:0);
    bLogDirty=true;
}

bool UFrontierCareer::Record(int32 ClassId, EEvent Event, int32 XP, int32 CreditsEarned, int32 MapId, const TArray<int32>* Defeated,int32 Supplies)
{
    if (bReadOnly || !Tracks.IsValidIndex(ClassId) || XP < 0 || CreditsEarned < 0
        || CreditsEarned > MAX_int32 - Credits) return false;
    auto& T = Tracks[ClassId];
    const FFrontierCareerStats Before = T;
    const int32 OldCount = Items.Num(), OldCredits = Credits, OldPremium = Premium;
    const int32 OldFragments = Fragments;
    const int32 OldLeft=SmallLeft,OldRight=SmallRight,OldLarge=LargeKits;
    const TArray<int32> OldMaterials = Materials;
    int32* Count = nullptr;
    switch (Event)
    {
    case EEvent::Death: Count = &T.Deaths; break;
    case EEvent::Objective: Count = &T.Objectives; break;
    case EEvent::Boss: Count = &T.Bosses; break;
    case EEvent::Evacuation: Count = &T.Evacuations; break;
    }
    if (!Count || *Count == MAX_int32) return false;
    ++(*Count);
    if (Event==EEvent::Evacuation) ++T.Chests;
    Credits += CreditsEarned;
    int64 Total = int64(T.Experience) + XP;
    while (T.Level < T.MaxLevel && Total >= T.Threshold())
    {
        Total -= T.Threshold();
        ++T.Level;
    }
    T.Experience = T.Level == T.MaxLevel ? 0 : int32(Total);
    const bool Granted=Event!=EEvent::Evacuation ||
        (AwardLoot(ClassId,T.Level,MapId,Defeated,Supplies) &&
         FrontierFirstAid::Add(SmallLeft,SmallRight,LargeKits,
            FrontierFirstAid::Open([](int A,int B){return FMath::RandRange(A,B);})));
    if (Granted && Store()) return true;
    SmallLeft=OldLeft; SmallRight=OldRight; LargeKits=OldLarge;
    Items.SetNum(OldCount);
    Credits = OldCredits;
    Premium = OldPremium;
    Fragments = OldFragments;
    Materials = OldMaterials;
    T = Before;
    return false;
}

bool UFrontierCareer::UseKit(int32 Slot,float& HP,float MaxHP)
{
    const float Next=FrontierFirstAid::After(Slot,HP,MaxHP);
    if (bReadOnly || Kits(Slot)<=0 || !(Next>HP)) return false;
    int32& Stock=Slot==0?SmallLeft:Slot==1?SmallRight:LargeKits;
    --Stock;
    if (!Store()) { ++Stock; return false; }
    HP=Next;
    return true;
}

bool UFrontierCareer::RecordDeath(int32 RoleIndex)
{
    return Record(RoleIndex, EEvent::Death);
}

bool UFrontierCareer::RecordObjective(int32 RoleIndex)
{
    return Record(RoleIndex, EEvent::Objective);
}

bool UFrontierCareer::RecordBoss(int32 RoleIndex,int32 Mission)
{
    if (!Mission) return Record(RoleIndex,EEvent::Boss);
    if (!FrontierMissions::Playable(Mission)) return false;
    const auto Old=Encounters;
    const bool Dirty=bLogDirty;
    Observe(25+Mission,true);
    if (Record(RoleIndex,EEvent::Boss)) return true;
    Encounters=Old;
    bLogDirty=Dirty;
    return false;
}

bool UFrontierCareer::RecordEvacuation(int32 RoleIndex, int32 XP, int32 CreditsEarned, int32 MapId, const TArray<int32>* Defeated,int32 Supplies)
{
    if (!FrontierMissions::Playable(MapId)) return false;
    return Record(RoleIndex, EEvent::Evacuation, XP, CreditsEarned, MapId, Defeated,Supplies);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCareerTest, "Frontier.Data.Career",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierCareerTest::RunTest(const FString&)
{
    const FString Base = FString(TEXT("FrontierCareerQA_")) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Primary = Base + TEXT("_A"), Secondary = Base + TEXT("_B");
    if (UGameplayStatics::DoesSaveGameExist(Primary, 0) || UGameplayStatics::DoesSaveGameExist(Secondary, 0))
    {
        AddError(TEXT("Temporary career already exists"));
        return false;
    }
    auto* Pilot = UFrontierCareer::ReadSlot(Base);
    auto* Stale = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("New career"), !Pilot->IsReadOnly() && Pilot->ForRole(0).Threshold() == 100);
    auto* Legacy = UFrontierCareer::ReadSlot(Base);
    Legacy->Revision = 1;
    Legacy->Version = 1;
    Legacy->Tracks.SetNum(5);
    Legacy->Items.Reset();
    Legacy->Materials.Reset();
    Legacy->Tracks[3].Experience = 57;
    TestTrue(TEXT("Write isolated legacy fixture"), StoreCareerCopy(Legacy,Primary));
    const auto* Migrated = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Upgrade v1 without duplicating starter gear"), !Migrated->IsReadOnly() &&
        Migrated->ForRole(3).Experience == 57 && Migrated->GetItems().Num() == 6 &&
        Migrated->EquippedAt(5,0)==5 && UFrontierCareer::ReadSlot(Base)->GetItems().Num() == 6);
    const auto* Original = LoadCareerCopy(Primary);
    TestTrue(TEXT("No migration writes on read"), Original && Original->Version == 1);
    TestTrue(TEXT("Remove isolated v1 fixture"), UGameplayStatics::DeleteGameInSlot(Primary,0));
    auto* Prior = UFrontierCareer::ReadSlot(Base);
    if (!TestEqual(TEXT("Starter count"),Prior->Items.Num(),6)) return false;
    Prior->Tracks.SetNum(5);
    Prior->Items.SetNum(5);
    Prior->Version=3;
    Prior->Revision=7;
    Prior->Items[3].Id=TEXT("Atlas");
    Prior->Items[3].Rank=7;
    Prior->Items[3].bFavorite=true;
    Prior->Items[4].RoleMask=0;
    Prior->Items[4].SideMask=16;
    auto& Laser=Prior->Items.AddDefaulted_GetRef();
    Laser.Id=TEXT("Spectra");
    Laser.InstanceId=TEXT("legacy-laser");
    Laser.RoleMask=16;
    Prior->Builds.SetNum(15);
    auto& SupportKit=Prior->Builds[9].Serials;
    SupportKit.SetNum(FFrontierBuildInfo::Mounts);
    SupportKit[0]=Prior->Items[3].InstanceId;
    auto& HeavyKit=Prior->Builds[12].Serials;
    HeavyKit.SetNum(FFrontierBuildInfo::Mounts);
    HeavyKit[0]=Laser.InstanceId;
    HeavyKit[FFrontierBuildInfo::Side]=Prior->Items[4].InstanceId;
    TestTrue(TEXT("Write isolated v3 fixture"),StoreCareerCopy(Prior,Primary));
    auto* Updated=UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Migrate primary, reserve, builds and upgraded spare in memory"),
        Updated->Valid() && Updated->Items.Num()==7 && Updated->Items[3].RoleMask==0 &&
        Updated->Items[3].InstanceId==TEXT("starter-3") && Updated->Items[3].Id==TEXT("Atlas") &&
        Updated->Items[3].Rank==7 && Updated->Items[3].bFavorite &&
        Updated->EquippedAt(3,0)==5 && Updated->EquippedAt(4,0)==4 && Updated->SecondaryAt(4)==INDEX_NONE &&
        Updated->InspectBuild(3,0).bActive && Updated->InspectBuild(4,0).bActive &&
        Updated->EquippedAt(5,0)==6 && Updated->Items[6].Id==TEXT("Breach"));
    const auto* Unchanged=LoadCareerCopy(Primary);
    TestTrue(TEXT("Only persist migration on successful action"),
        Unchanged && Unchanged->Version==3 && Updated->RecordObjective(3) &&
        UFrontierCareer::ReadSlot(Base)->GetItems().Num()==7);
    TestTrue(TEXT("Remove isolated v3 fixture"),UGameplayStatics::DeleteGameInSlot(Primary,0));
    TestTrue(TEXT("Remove upgraded fixture"),UGameplayStatics::DeleteGameInSlot(Secondary,0));
    auto* PriorFour=UFrontierCareer::ReadSlot(Base);
    PriorFour->Version=4;
    PriorFour->Revision=3;
    PriorFour->Tracks.SetNum(5);
    PriorFour->Items.SetNum(5);
    PriorFour->SiteLevels={20,10,10,10,10,0};
    PriorFour->Studies={0,0,0,0,65};
    PriorFour->Tracks[4].Level=5;
    PriorFour->Tracks[4].Talents=65;
    PriorFour->Tracks[4].Experience=33;
    PriorFour->Builds.SetNum(15);
    auto& SavedKit=PriorFour->Builds[14];
    SavedKit.Serials.SetNum(FFrontierBuildInfo::Mounts);
    SavedKit.Serials[0]=PriorFour->Items[4].InstanceId;
    SavedKit.Talents=65;
    TestTrue(TEXT("Write five-class v4 fixture"),StoreCareerCopy(PriorFour,Primary));
    auto* NewCareer=UFrontierCareer::ReadSlot(Base);
    if (!TestTrue(TEXT("Preserve Titan lab, perk, XP, C preset and gear"),NewCareer->Valid() &&
        NewCareer->ForRole(4).Experience==33 && NewCareer->ForRole(4).Talents==65 &&
        NewCareer->InspectBuild(4,2).bActive && NewCareer->GetColony().Research[4]==65 &&
        NewCareer->Items.Num()==6 && NewCareer->EquippedAt(5,0)==5 && NewCareer->Items[5].Id==TEXT("Breach") &&
        NewCareer->ForRole(5).Level==1 && !NewCareer->ForRole(5).Talents && !NewCareer->GetColony().Research[5] &&
        !NewCareer->InspectBuild(5,2).bSaved)) return false;
    TestTrue(TEXT("New class saves independently"),NewCareer->RecordEvacuation(5,106,32));
    auto* SavedSix=UFrontierCareer::ReadSlot(Base);
    int32 StarterCopies=0;
    for (const auto& Item:SavedSix->Items) if (Item.InstanceId==TEXT("starter-5")) ++StarterCopies;
    TestTrue(TEXT("New class XP and one starter persist"),SavedSix->ForRole(5).Level==2 &&
        SavedSix->ForRole(5).Experience==6 && SavedSix->ForRole(4).Experience==33 &&
        SavedSix->EquippedAt(5,0)==5 && SavedSix->InspectBuild(4,2).bActive &&
        StarterCopies==1);
    TestTrue(TEXT("Remove isolated v4 fixture"),UGameplayStatics::DeleteGameInSlot(Primary,0));
    TestTrue(TEXT("Remove v5 fixture"),UGameplayStatics::DeleteGameInSlot(Secondary,0));
    {
        auto* Belt=UFrontierCareer::ReadSlot(Base);
        float Health=25;
        TestTrue(TEXT("Legacy inventory starts empty"),!Belt->Kits(0) && !Belt->Kits(1) && !Belt->Kits(2));
        TestFalse(TEXT("Empty slot"),Belt->UseKit(0,Health,200));
        Belt->SmallLeft=2; Belt->SmallRight=1; Belt->LargeKits=1;
        TestTrue(TEXT("Small heals half of max"),Belt->UseKit(1,Health,200) && Health==125);
        auto* Old=UFrontierCareer::ReadSlot(Base);
        TestTrue(TEXT("Large saturates"),Belt->UseKit(2,Health,200) && Health==200);
        TestFalse(TEXT("Full HP"),Belt->UseKit(0,Health,200));
        Health=10;
        TestTrue(TEXT("Lost revision rolls back both"),!Old->UseKit(0,Health,200) && Health==10 && Old->Kits(0)==2);
        auto* SavedBelt=UFrontierCareer::ReadSlot(Base);
        TestTrue(TEXT("Distinct pockets persist"),SavedBelt->Kits(0)==2 && SavedBelt->Kits(1)==0 && SavedBelt->Kits(2)==0);
        TestTrue(TEXT("Remove kit fixture A"),UGameplayStatics::DeleteGameInSlot(Primary,0));
        TestTrue(TEXT("Remove kit fixture B"),UGameplayStatics::DeleteGameInSlot(Secondary,0));
    }
    TestFalse(TEXT("Unknown class"), Pilot->RecordDeath(6));
    TestFalse(TEXT("Invalid payout"), Pilot->RecordEvacuation(4, -1, 0));
    TestTrue(TEXT("Death"), Pilot->RecordDeath(4));
    TestFalse(TEXT("Reject stale snapshot"), Stale->RecordObjective(0));
    TestTrue(TEXT("Objective"), Pilot->RecordObjective(4));
    TestTrue(TEXT("Boss"), Pilot->RecordBoss(4));
    TestTrue(TEXT("Victory"), Pilot->RecordEvacuation(4, 211, 475));
    const int32 Payout = Pilot->GetCredits();
    TestTrue(TEXT("Chest credits"), Payout >= 575 && Payout <= 1475);
    auto* Reloaded = UFrontierCareer::ReadSlot(Base);
    const auto& Titan = Reloaded->ForRole(4);
    TestTrue(TEXT("Class progress"), Titan.Deaths == 1 && Titan.Objectives == 1 && Titan.Bosses == 1 &&
        Titan.Evacuations == 1 && Titan.Chests == 1 && Titan.Level == 3 && Titan.Experience == 3);
    TestTrue(TEXT("Shared credits, distinct class"), Reloaded->GetCredits() == Payout &&
        Reloaded->ForRole(0).Level == 1 && Reloaded->ForRole(0).Deaths == 0);
    TestTrue(TEXT("Level cap"), Reloaded->RecordEvacuation(0, MAX_int32) &&
        Reloaded->ForRole(0).Level == 100 && Reloaded->ForRole(0).Experience == 0);

    const TArray<uint8> Torn = {1, 2, 3};
    TestTrue(TEXT("Truncated latest generation"), UGameplayStatics::SaveDataToSlot(Torn, Primary, 0));
    auto* Recovered = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Last valid generation"), Recovered->UsedBackup() && Recovered->GetCredits() == Payout &&
        Recovered->ForRole(0).Level == 1 && Recovered->ForRole(4).Evacuations == 1);
    TestTrue(TEXT("Repair on next action"), Recovered->RecordDeath(2) &&
        UFrontierCareer::ReadSlot(Base)->ForRole(2).Deaths == 1);
    ++Recovered->Version;
    TestTrue(TEXT("Newer save"), StoreCareerCopy(Recovered, Primary));
    auto* Locked = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Protect future format"), Locked->IsReadOnly() && !Locked->RecordDeath(4));
    const auto* Future = LoadCareerCopy(Primary);
    TestTrue(TEXT("Original preserved"), Future && Future->Version == Recovered->Version);
    TestTrue(TEXT("Damage first slot"), UGameplayStatics::SaveDataToSlot(Torn, Primary, 0));
    TestTrue(TEXT("Damage second slot"), UGameplayStatics::SaveDataToSlot(Torn, Secondary, 0));
    TestTrue(TEXT("Never replace both failed slots"), UFrontierCareer::ReadSlot(Base)->IsReadOnly());
    TestTrue(TEXT("Remove test A"), UGameplayStatics::DeleteGameInSlot(Primary, 0));
    TestTrue(TEXT("Remove test B"), UGameplayStatics::DeleteGameInSlot(Secondary, 0));
    return true;
}
#endif
