#include "FrontierCareer.h"
#include "FrontierFirstAid.h"
#include "FrontierCargo.h"
#include "FrontierEncounterRules.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Guid.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
    constexpr int32 MaxCareerBytes = 32 * 1024 * 1024;
    constexpr const TCHAR* SimulatedSlot=TEXT("FrontierCareer_VolatileGuest");
    bool ValidMatch(const FString& Id)
    {
        return !Id.IsEmpty() && Id.Len()<=96 && Id.TrimStartAndEnd()==Id;
    }
    // The rendered menu probe always starts fresh, including on repeated runs. Native
    // persistence tests exercise real file writes separately under unique test names.
    bool IsMemoryCareer(const FString& Base)
    {
        if (Base==SimulatedSlot) return true;
#if !UE_BUILD_SHIPPING
        return Base==TEXT("FrontierCareer_FrontierMenuTest");
#else
        return false;
#endif
    }
    FString CareerSlotBase()
    {
#if !UE_BUILD_SHIPPING
        for (const TCHAR* Mode : { TEXT("FrontierMenuTest"), TEXT("FrontierVerify"), TEXT("FrontierStickTest"), TEXT("FrontierLobbyTest") })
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
            T.PvPChests < 0 || T.Chests < T.PvPChests || T.Evacuations < T.Chests-T.PvPChests ||
            T.Level < 1 || T.Level > T.MaxLevel ||
            T.Experience < 0 || (T.Level == T.MaxLevel ? T.Experience != 0 : T.Experience >= T.Threshold()))
            return false;
    }
    if (!Encounters.IsEmpty() && Encounters.Num()!=42) return false;
    for (int32 Value:Encounters) if (Value<0) return false;
    for (const FString& Id:PaidMatches) if (!ValidMatch(Id)) return false;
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

UFrontierCareer* UFrontierCareer::NewSimulatedProfile()
{
    // Each simulated seat gets a new in-memory object, never the owner's slot.
    return ReadSlot(SimulatedSlot);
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
    if (!Count || *Count == MAX_int32 || (Event==EEvent::Evacuation && T.Chests==MAX_int32)) return false;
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

FrontierPersonalLoot::EClaim UFrontierCareer::ClaimCoop(const FrontierPersonalLoot::FExtraction& Result,
    const TArray<int32>& Defeated)
{
    using FrontierPersonalLoot::EClaim;
    if (!Result.bEligible) return EClaim::Ineligible;
    if (!ValidMatch(Result.Match) || !Tracks.IsValidIndex(Result.Role) || !FrontierMissions::Playable(Result.Map)
        || Result.Players<1 || Result.Players>3 || Result.Objectives<0 || Result.Deaths<0 || Result.Deaths>3
        || Defeated.Num()>1024) return EClaim::Failed;
    if (PaidMatches.Contains(Result.Match)) return EClaim::AlreadyClaimed;
    auto& Track=Tracks[Result.Role];
    if (bReadOnly || Track.Bosses==MAX_int32 || Track.Objectives>MAX_int32-Result.Objectives ||
        Track.Deaths>MAX_int32-Result.Deaths) return EClaim::Failed;
    for (int32 Id:Defeated)
        if (Id<0 || Id>=26 || FrontierEncounters::Species[Id].Rank==3) return EClaim::Failed;

    // Co-op counters and field notes are deferred until the participant is
    // eligible. The claim key is persisted in the very same write as the loot.
    const FFrontierCareerStats Before=Track;
    const auto Journal=Encounters;
    const bool Dirty=bLogDirty;
    ++Track.Bosses;
    Track.Objectives+=Result.Objectives;
    Track.Deaths+=Result.Deaths;
    for (int32 Id:Defeated) Observe(Id,true);
    Observe(25+Result.Map,true);
    PaidMatches.Add(Result.Match);
    if (Record(Result.Role,EEvent::Evacuation,Result.XP,Result.Credits,Result.Map,&Defeated,
        Result.Supplies)) return EClaim::Granted;
    PaidMatches.Remove(Result.Match);
    Track=Before;
    Encounters=Journal;
    bLogDirty=Dirty;
    return EClaim::Failed;
}

FrontierPersonalLoot::EClaim UFrontierCareer::ClaimPvP(const FString& Match,int32 Role,int32 Variant,bool bEligible)
{
    using namespace FrontierPersonalLoot;
    if (!bEligible) return EClaim::Ineligible;
    if (!ValidMatch(Match) || !Tracks.IsValidIndex(Role) || !IsPvPIndex(Variant)) return EClaim::Failed;
    if (PaidMatches.Contains(Match)) return EClaim::AlreadyClaimed;
    auto& Track=Tracks[Role];
    if (bReadOnly || Track.Chests==MAX_int32 || Items.Num()>=32768) return EClaim::Failed;
    // This is a match-owner entry point. Browsing the gallery, solo and PvE
    // cannot grant an exclusive item or progress a PvP chest counter.
    const FString Model=PvPId(Variant,FrontierStash::ArmorWeights[Role]);
    const auto* Template=Library(PvPGrade).FindByPredicate(
        [&Model](const FFrontierItem& Pick){ return Pick.Id==Model; });
    if (!Template) return EClaim::Failed;
    auto& Item=Items.Emplace_GetRef(*Template);
    Item.bPending=true;
    Item.InstanceId=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ++Track.Chests;
    ++Track.PvPChests;
    PaidMatches.Add(Match);
    if (Store()) return EClaim::Granted;
    PaidMatches.Remove(Match);
    --Track.PvPChests;
    --Track.Chests;
    Items.Pop();
    return EClaim::Failed;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierPersonalLootTest, "Frontier.Data.PersonalLoot",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierPersonalLootTest::RunTest(const FString&)
{
    using namespace FrontierPersonalLoot;
    const TArray<int32> Kills={0,0,0};
    const auto Salvage=[](const UFrontierCareer* Career)
    {
        int32 Total=0;
        for (int32 Value:Career->GetMaterials()) Total+=Value;
        return Total;
    };
    const auto NoPvP=[](const UFrontierCareer* Career)
    {
        return !Career->GetItems().ContainsByPredicate(
            [](const FFrontierItem& Pick){ return Pick.Id.StartsWith(TEXT("PVP-")); });
    };
    FExtraction R;
    R.Match=TEXT("team-0001");
    R.Role=5;
    R.Map=1; // Map 1 guarantees one material drop per defeated enemy.
    R.Players=1;
    R.XP=130;
    R.Credits=27;
    R.Supplies=4;
    R.Objectives=2;
    R.Deaths=3;
    auto* Solo=UFrontierCareer::NewSimulatedProfile();
    TestTrue(TEXT("Solo extraction retains normal loot"),
        Solo->RecordEvacuation(R.Role,R.XP,R.Credits,R.Map,&Kills,R.Supplies) &&
        Salvage(Solo)==8 && Solo->ForRole(R.Role).Chests==1 && NoPvP(Solo));
    auto* Left=UFrontierCareer::NewSimulatedProfile();
    TestTrue(TEXT("Leavers get no chest in either mode"),
        Left->ClaimCoop(R,Kills)==EClaim::Ineligible && Left->ClaimPvP(R.Match,0,1,false)==EClaim::Ineligible);
    R.bEligible=true;
    auto Bad=R;
    Bad.Match.Reset();
    TestTrue(TEXT("No anonymous results"),Left->ClaimCoop(Bad,Kills)==EClaim::Failed);
    Bad=R;
    Bad.Players=4;
    TestTrue(TEXT("No oversized squad"),Left->ClaimCoop(Bad,Kills)==EClaim::Failed);
    Bad=R;
    Bad.Map=FrontierMissions::Retired;
    TestTrue(TEXT("No retired map"),Left->ClaimCoop(Bad,Kills)==EClaim::Failed);
    Bad=R;
    Bad.Deaths=4;
    TestTrue(TEXT("No extra lives"),Left->ClaimCoop(Bad,Kills)==EClaim::Failed);
    Bad=R;
    Bad.Supplies=47;
    TestTrue(TEXT("Invalid salvage rolls back the full extraction"),
        Left->ClaimCoop(Bad,Kills)==EClaim::Failed && Left->CurrentRevision()==0 &&
        Left->ForRole(R.Role).Bosses==0 && Left->ForRole(R.Role).Deaths==0 &&
        Left->ForRole(R.Role).Objectives==0 && Left->ForRole(R.Role).Chests==0 &&
        Left->GetCredits()==0 && Salvage(Left)==0 && Left->Sighting(0)==0 && Left->PaidMatches.IsEmpty());
    for (int32 Size=1;Size<=3;++Size)
    {
        R.Players=Size;
        for (int32 Seat=0;Seat<Size;++Seat)
        {
            auto* Player=UFrontierCareer::NewSimulatedProfile();
            const int32 ItemsBefore=Player->GetItems().Num();
            TestTrue(TEXT("Same run and class, each seat gets a chest"),Player->ClaimCoop(R,Kills)==EClaim::Granted);
            const auto& T=Player->ForRole(R.Role);
            TestTrue(TEXT("Owner counters and battle log are recorded once"),
                T.Chests==1 && T.Evacuations==1 && T.PvPChests==0 && T.Bosses==1 && T.Objectives==2 &&
                T.Deaths==3 && T.Level==2 && T.Experience==30 && Player->Sighting(26)==2);
            TestTrue(TEXT("One material per kill, supply and boss in each personal chest"),
                Salvage(Player)==Salvage(Solo) && Player->GetFragments()==1 && NoPvP(Player));
            TestTrue(TEXT("Map one allows at most one armor and one weapon per seat"),
                Player->GetItems().Num()-ItemsBefore<=2);
            const int32 Small=Player->Kits(0)+Player->Kits(1);
            TestTrue(TEXT("Single chest roll for each player's kits and credits"),
                (!Small || (Small>=3 && Small<=5)) && Player->Kits(2)<=2 &&
                Player->GetCredits()>=127 && Player->GetCredits()<=1027);
            auto Changed=R;
            Changed.Role=0;
            TestTrue(TEXT("Changing class or mode does not duplicate a chest"),
                Player->ClaimCoop(Changed,Kills)==EClaim::AlreadyClaimed &&
                Player->ClaimPvP(R.Match,0,0,true)==EClaim::AlreadyClaimed &&
                Player->CurrentRevision()==1 && Player->ForRole(0).Chests==0 && Salvage(Player)==8);
        }
        auto* BossOnly=UFrontierCareer::NewSimulatedProfile();
        auto BossResult=R;
        BossResult.Supplies=0;
        TestTrue(TEXT("A boss without minions always yields one material per player"),
            BossOnly->ClaimCoop(BossResult,{})==EClaim::Granted && Salvage(BossOnly)==1);
    }

    // Exercise UE serialization and stale writers in two disposable slots.
    const FString Base=FString(TEXT("FrontierLootQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A=Base+TEXT("_A"),B=Base+TEXT("_B");
    if (UGameplayStatics::DoesSaveGameExist(A,0) || UGameplayStatics::DoesSaveGameExist(B,0))
    {
        AddError(TEXT("Temporary loot career already exists"));
        return false;
    }
    auto* Owner=UFrontierCareer::ReadSlot(Base);
    // The starter base has ten storage slots, six already used by weapons.
    // Give this fixture a warehouse before testing all six outfits at once.
    auto Colony=Owner->GetColony();
    Colony.Levels[1]=1;
    TestTrue(TEXT("Prepare warehouse for equipment checks"),Owner->CommitBase(Colony));
    auto* Stale=UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Commit one co-op extraction"),Owner->ClaimCoop(R,Kills)==EClaim::Granted);
    TestTrue(TEXT("Stale co-op writer keeps no claim, loot or counters"),
        Stale->ClaimCoop(R,Kills)==EClaim::Failed && Stale->PaidMatches.IsEmpty() &&
        Stale->GetCredits()==0 && Salvage(Stale)==0 && Stale->ForRole(R.Role).Chests==0 &&
        Stale->ForRole(R.Role).Bosses==0 && Stale->Sighting(26)==0 && Stale->GetFragments()==0);
    Stale=Owner;
    Owner=UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Reload remembers extraction"),
        Owner->ClaimCoop(R,Kills)==EClaim::AlreadyClaimed && Owner->ForRole(R.Role).Chests==1);
    TestTrue(TEXT("Reject unknown PvP variant and role"),
        Owner->ClaimPvP(TEXT("pvp-bad"),0,PvPCount,true)==EClaim::Failed &&
        Owner->ClaimPvP(TEXT("pvp-bad"),INDEX_NONE,0,true)==EClaim::Failed);
    TSet<FString> Titles;
    for (int32 I=0;I<PvPCount;++I)
    {
        const FString Match=FString::Printf(TEXT("pvp-%d"),I);
        const int32 Index=Owner->GetItems().Num();
        const FString Title=PvPChest(I,false);
        Titles.Add(Title);
        TestTrue(TEXT("PvP chest is visibly marked"),Title.StartsWith(TEXT("PVP")) && PvPChest(I,true).StartsWith(TEXT("PVP")));
        TestTrue(TEXT("One exclusive item per match"),Owner->ClaimPvP(Match,I,I,true)==EClaim::Granted &&
            Owner->GetItems().Num()==Index+1);
        if (!Owner->GetItems().IsValidIndex(Index)) break;
        const auto& Pick=Owner->GetItems()[Index];
        TestTrue(TEXT("Exclusive label, mount and armor weight"),
            Pick.Id==PvPId(I,FrontierStash::ArmorWeights[I]) && Pick.Label(true)==PvPItem(I,true) &&
            Pick.Label(false)==PvPItem(I,false) && Pick.Slot()==FrontierStash::ArmorBase+I && Pick.FitsClass(I));
        TestTrue(TEXT("Exclusive armor equips"),Owner->CanEquip(I,Index) && Owner->ToggleItem(I,Index));
        Owner=UFrontierCareer::ReadSlot(Base);
        TestTrue(TEXT("Reload preserves the item and blocks another variant"),
            Owner->ClaimPvP(Match,I,(I+1)%PvPCount,true)==EClaim::AlreadyClaimed &&
            Owner->EquippedAt(I,FrontierStash::ArmorBase+I)==Index && Owner->ForRole(I).PvPChests==1 &&
            Owner->ForRole(I).Chests==1+int32(I==R.Role) && Owner->ForRole(I).Evacuations==int32(I==R.Role));
    }
    TestEqual(TEXT("Six distinct PvP chests"),Titles.Num(),6);
    auto* Packed=UFrontierCareer::NewSimulatedProfile();
    for (int32 I=0;I<PvPCount;++I)
        TestTrue(TEXT("A full warehouse keeps the reward in reserve"),
            Packed->ClaimPvP(FString::FromInt(I),0,I,true)==EClaim::Granted);
    TestTrue(TEXT("Overflow is owned but not equipped"),
        Packed->GetItems().Num()==12 && Packed->GetItems().Last().bPending && !Packed->CanEquip(0,11));
    const int32 Before=Stale->GetItems().Num();
    TestTrue(TEXT("Stale PvP writer keeps no item or receipt"),
        Stale->ClaimPvP(TEXT("pvp-stale"),0,0,true)==EClaim::Failed && Stale->GetItems().Num()==Before &&
        Stale->ForRole(0).PvPChests==0 && !Stale->PaidMatches.Contains(TEXT("pvp-stale")));
    for (const FString& Slot:{A,B})
        if (UGameplayStatics::DoesSaveGameExist(Slot,0))
            TestTrue(TEXT("Remove isolated loot test slot"),UGameplayStatics::DeleteGameInSlot(Slot,0));
    return !HasAnyErrors();
}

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
