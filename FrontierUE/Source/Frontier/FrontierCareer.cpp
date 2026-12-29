#include "FrontierCareer.h"
#include "FrontierFirstAid.h"
#include "FrontierCargo.h"
#include "FrontierEncounterRules.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Guid.h"
#include "HAL/CriticalSection.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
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

    // Both the compare and the write are protected. A Windows process that
    // acquires an abandoned mutex always validates all copies from scratch.
    FCriticalSection CareerStorageLock;
    struct FCareerFileLock
    {
#if PLATFORM_WINDOWS
        TUniquePtr<FSystemWideCriticalSection> Gate;
#endif
        bool Acquired=true;
        FCareerFileLock(const FString& Base,bool Needed)
        {
#if PLATFORM_WINDOWS
            if (Needed)
            {
                const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Base).ToLower();
                const FString Name=FString::Printf(TEXT("Frontier_Career_%08x"),FCrc::StrCrc32(*Path));
                Gate=MakeUnique<FSystemWideCriticalSection>(Name,FTimespan::FromMilliseconds(1000));
                Acquired=Gate->IsValid();
            }
#endif
        }
    };

    bool EncodeCareer(UFrontierCareer* Career,TArray<uint8>& Bytes,uint32& Checksum)
    {
        if (!UGameplayStatics::SaveGameToMemory(Career, Bytes) || Bytes.IsEmpty()
            || Bytes.Num() > MaxCareerBytes - int32(sizeof(uint32))) return false;
        Checksum = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
        Bytes.Append(reinterpret_cast<const uint8*>(&Checksum), sizeof(Checksum));
        return true;
    }

#if WITH_DEV_AUTOMATION_TESTS
    // Faults can only affect the specific disposable slot selected by the test.
    thread_local FString SkipCareerWrite;
    thread_local FString DropCareerAck;
    thread_local FString BlockCareerRead;
#endif

    bool WriteCareerImage(const TArray<uint8>& Bytes,const FString& Slot)
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (Slot==SkipCareerWrite) return false;
#endif
        bool Reported=UGameplayStatics::SaveDataToSlot(Bytes,Slot,0);
#if WITH_DEV_AUTOMATION_TESTS
        if (Slot==DropCareerAck) Reported=false;
#endif
        // A missing acknowledgement can still mean the write succeeded.
        // Retrying the read is safe; repeating the reward calculation is not.
        TArray<uint8> Check;
        if (UGameplayStatics::LoadDataFromSlot(Check,Slot,0) && Check==Bytes) return true;
        if (!Reported) return false;
        Check.Reset();
        return UGameplayStatics::LoadDataFromSlot(Check,Slot,0) && Check==Bytes;
    }

    // Reject torn writes before passing variable-length fields to the engine's save reader.
    UFrontierCareer* DecodeCareer(TArray<uint8>& Bytes,uint32& Stored)
    {
        if (Bytes.Num()<12 || Bytes.Num()>MaxCareerBytes) return nullptr;
        const int32 Size = Bytes.Num() - int32(sizeof(uint32));
        FMemory::Memcpy(&Stored, Bytes.GetData() + Size, sizeof(Stored));
        if (FCrc::MemCrc32(Bytes.GetData(), Size) != Stored) return nullptr;
        Bytes.SetNum(Size,EAllowShrinking::No);
        auto* Career=Cast<UFrontierCareer>(UGameplayStatics::LoadGameFromMemory(Bytes));
        Bytes.Append(reinterpret_cast<const uint8*>(&Stored),sizeof(Stored));
        return Career;
    }

#if WITH_DEV_AUTOMATION_TESTS
    bool StoreCareerCopy(UFrontierCareer* Career,const FString& Slot)
    {
        uint32 Checksum=0;
        TArray<uint8> Bytes;
        return EncodeCareer(Career,Bytes,Checksum) && WriteCareerImage(Bytes,Slot);
    }

    UFrontierCareer* LoadCareerCopy(const FString& Slot)
    {
        uint32 Checksum=0;
        TArray<uint8> Bytes;
        return UGameplayStatics::LoadDataFromSlot(Bytes,Slot,0)?DecodeCareer(Bytes,Checksum):nullptr;
    }
#endif
}

int32 FFrontierCareerStats::Threshold() const
{
    // Match Campaign/Scripts/PlayerProgression.cs, including midpoint-to-even rounding.
    return Level >= MaxLevel ? 0 : int32(FMath::RoundHalfToEven(100.0 * FMath::Pow(1.08, double(Level - 1))));
}

bool UFrontierCareer::Valid() const
{
    if (!ValidLedger()) return false;
    if (!FrontierFirstAid::Valid(SmallLeft,SmallRight,LargeKits)) return false;
    if (Version != CurrentVersion || Revision <= 0 || Credits < 0 || Tracks.Num() != ClassCount) return false;
    for (int32 I = 0; I < ClassCount; ++I)
    {
        const auto& T = Tracks[I];
        if (T.ClassId != I || T.Deaths < 0 || T.Objectives < 0 || T.Bosses < 0 ||
            T.PvPChests < 0 || T.SurvivalChests < 0 || T.Chests < T.PvPChests ||
            T.Chests-T.PvPChests < T.SurvivalChests || T.Evacuations < T.Chests-T.PvPChests-T.SurvivalChests ||
            T.Level < 1 || T.Level > T.MaxLevel ||
            T.Experience < 0 || (T.Level == T.MaxLevel ? T.Experience != 0 : T.Experience >= T.Threshold()))
            return false;
    }
    if (!Encounters.IsEmpty() && Encounters.Num()!=42 && Encounters.Num()!=FrontierEncounters::CatalogCount) return false;
    for (int32 Value:Encounters) if (Value<0) return false;
    for (const FString& Id:PaidMatches) if (!ValidMatch(Id)) return false;
    return ValidStash() && ValidBase() && ValidBuilds();
}

UFrontierCareer* UFrontierCareer::ReadSlot(const FString& Base,TArray<uint8>* RepairImage)
{
    // The writer passes RepairImage while already holding both locks.
    FScopeLock Serial(&CareerStorageLock);
    const bool Memory=IsMemoryCareer(Base);
    FCareerFileLock Lock(Base,!Memory && !RepairImage);
    if (RepairImage) RepairImage->Reset();
    UFrontierCareer* Best = nullptr;
    bool Damaged=false, Newer=false, Conflict=false, FromJournal=false, Unavailable=false;
    FGuid Owner;
    int64 HighestLegacy=0;
    TArray<uint8> Latest;
    int64 FirstRevision=0;
    TArray<uint8> FirstImage;
    for (const TCHAR* Suffix : { TEXT("_A"), TEXT("_B"), TEXT("_Journal") })
    {
        if (Memory || !Lock.Acquired) break;
        const FString Name = Base + Suffix;
        if (!UGameplayStatics::DoesSaveGameExist(Name, 0)) continue;
        TArray<uint8> Bytes;
        // A locked file might be the sole copy of a committed transaction.
        // A readable image with a broken checksum is a different failure.
#if WITH_DEV_AUTOMATION_TESTS
        if (Name==BlockCareerRead)
        {
            Unavailable=true;
            continue;
        }
#endif
        if (!UGameplayStatics::LoadDataFromSlot(Bytes,Name,0)) { Unavailable=true; continue; }
        // Most reads find a journal identical to the validated latest slot.
        if (Best && Bytes==Latest) continue;
        uint32 Checksum=0;
        auto* Copy=DecodeCareer(Bytes,Checksum);
        if (Copy && Copy->Version>CurrentVersion) { Newer=true; continue; }
        if (!Copy || !Copy->PrepareStash() || !Copy->Valid()) { Damaged=true; continue; }
        if (Copy->ProfileId.IsValid())
        {
            if (Owner.IsValid() && Owner!=Copy->ProfileId) Conflict=true;
            Owner=Copy->ProfileId;
        }
        else HighestLegacy=FMath::Max(HighestLegacy,Copy->Revision);
        // Never decide a split-brain tie by file order, timestamp or CRC alone.
        if (Best && (Copy->Revision==Best->Revision ||
            (Copy->Revision==FirstRevision && Bytes!=FirstImage))) Conflict=true;
        if (!Best || Copy->Revision>Best->Revision)
        {
            if (Best) { FirstRevision=Best->Revision; FirstImage=MoveTemp(Latest); }
            Latest=MoveTemp(Bytes);
            Copy->LoadedChecksum=Checksum;
            Best=Copy;
            FromJournal=FCString::Strcmp(Suffix,TEXT("_Journal"))==0;
        }
        else { FirstRevision=Copy->Revision; FirstImage=MoveTemp(Bytes); }
    }
    const bool Recovered=Best && (Damaged || FromJournal);
    bool ReadOnly=!Lock.Acquired || Unavailable || Conflict || Newer || (!Best && Damaged) ||
        (Best && Owner.IsValid() && HighestLegacy>=Best->Revision);
    if (Best && FromJournal && RepairImage && !ReadOnly) *RepairImage=MoveTemp(Latest);
    if (!Best)
    {
        Best = NewObject<UFrontierCareer>();
        Best->Tracks.SetNum(ClassCount);
        for (int32 I = 0; I < ClassCount; ++I) Best->Tracks[I].ClassId = I;
        if (!Best->PrepareStash()) ReadOnly = true;
    }
    Best->bLegacyOwner=Best->Revision>0 && !Best->ProfileId.IsValid();
    if (!Best->ProfileId.IsValid()) Best->ProfileId=FGuid::NewGuid();
    Best->SlotBase = Base;
    Best->bReadOnly = ReadOnly;
    Best->bRecovered = Recovered;
    return Best;
}

UFrontierCareer* UFrontierCareer::Read()
{
    return ReadSlot(CareerSlotBase());
}

bool UFrontierCareer::IsTransientCareer() const
{
    return IsMemoryCareer(SlotBase);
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
    FScopeLock Serial(&CareerStorageLock);
    const bool Memory=IsMemoryCareer(SlotBase);
    FCareerFileLock Lock(SlotBase,!Memory);
    if (!Lock.Acquired) return false;
    TArray<uint8> RepairImage;
    const auto* OnDisk=Memory?nullptr:ReadSlot(SlotBase,&RepairImage);
    if (OnDisk && (OnDisk->IsReadOnly() || OnDisk->Revision!=Revision ||
        (Revision && (OnDisk->LoadedChecksum!=LoadedChecksum || OnDisk->bLegacyOwner!=bLegacyOwner ||
                      (!bLegacyOwner && OnDisk->ProfileId!=ProfileId)))))
    {
        bReadOnly = true;
        return false;
    }
    if (!ProfileId.IsValid()) return false;
    // Do not replace the only complete image if the previous promotion was
    // interrupted. Validate it in its normal generation slot before reuse.
    if (!RepairImage.IsEmpty() && !WriteCareerImage(RepairImage,
        SlotBase+((Revision%2)?TEXT("_A"):TEXT("_B")))) return false;
    if (Materials.Num()!=6 || (!Shelves.IsEmpty() && Shelves.Num()!=6)) return false;
    const auto Before=Shelves;
    const bool Next=bArmorNext;
    if (Shelves.IsEmpty()) Shelves.Init(0,6);
    TArray<int32> Released;
    FrontierCargo::Settle(Items,Items.Num(),Shelves,Materials,bArmorNext,FrontierBase::Capacity(GetColony().Levels[1]),
        [&](int32 Pick){Released.Add(Pick);});
    ++Revision;
    // The journal is the commit point. If promotion is interrupted the next
    // read recovers that exact revision, including receipts and item serials.
    const FString Target = SlotBase + ((Revision % 2) ? TEXT("_A") : TEXT("_B"));
    const auto Persist=[&]()
    {
        TArray<uint8> Bytes;
        if (!Memory)
        {
            uint32 Checksum=0;
            if (!EncodeCareer(this,Bytes,Checksum) ||
                !WriteCareerImage(Bytes,SlotBase+TEXT("_Journal"))) return false;
            LoadedChecksum=Checksum;
            bLegacyOwner=false;
            bRecovered=!WriteCareerImage(Bytes,Target);
            return true;
        }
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
    if (bReadOnly || Id<0 || Id>=FrontierEncounters::CatalogCount) return;
    if (FrontierEncounters::IsBossPage(Id)) Observe(FrontierEncounters::Finals[Id-26].Boss,bKill);
    if (Encounters.Num()<FrontierEncounters::CatalogCount) Encounters.AddZeroed(FrontierEncounters::CatalogCount-Encounters.Num());
    int32& Value=Encounters[Id];
    if (Value==MAX_int32 || (Value && !bKill)) return;
    Value=FMath::Max(1,Value)+(bKill?1:0);
    bLogDirty=true;
}

bool UFrontierCareer::Record(int32 ClassId,EEvent Event,int32 XP,int32 CreditsEarned,int32 MapId,
    const TArray<int32>* Defeated,int32 Supplies,int32 RewardKey,const FFrontierMapReward* StageReward,int32 Stage)
{
    if (bReadOnly || !Tracks.IsValidIndex(ClassId) || XP<0 || CreditsEarned<0 ||
        Supplies<0 || Supplies>46) return false;
    const auto* SavedReward=FirstRewards.Find(RewardKey);
    if (SavedReward) XP=SavedReward->XP;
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
    case EEvent::Survival:
        if (!StageReward || Stage<=0 || RewardKey!=INDEX_NONE) return false;
        Count = &T.SurvivalChests;
        break;
    }
    const bool Chest=Event==EEvent::Evacuation || Event==EEvent::Survival;
    if (!Count || *Count==MAX_int32 || (Chest && T.Chests==MAX_int32)) return false;
    ++(*Count);
    if (Chest) ++T.Chests;
    int64 Total = int64(T.Experience) + XP;
    while (T.Level < T.MaxLevel && Total >= T.Threshold())
    {
        Total -= T.Threshold();
        ++T.Level;
    }
    T.Experience = T.Level == T.MaxLevel ? 0 : int32(Total);
    bool Granted=true;
    bool Created=false;
    if (Event==EEvent::Evacuation)
    {
        // Freeze the first *committed* payout, independent of the current
        // loadout, kills and team size. An aborted first draw is rolled back.
        if (SavedReward) Granted=ApplyLoot(*SavedReward);
        else
        {
            FFrontierMapReward First;
            First.XP=XP;
            First.Credits=CreditsEarned;
            Granted=RollLoot(ClassId,T.Level,MapId,Defeated,Supplies,First) && ApplyLoot(First);
            if (Granted && RewardKey!=INDEX_NONE)
            {
                FirstRewards.Add(RewardKey,MoveTemp(First));
                Created=true;
            }
        }
    }
    else if (Event==EEvent::Survival)
    {
        Granted=ApplyLoot(*StageReward);
        if (Granted)
            for (int32 Index=OldCount;Index<Items.Num();++Index) Items[Index].SourceStage=Stage;
    }
    if (Granted && Store()) return true;
    if (Created) FirstRewards.Remove(RewardKey);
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
    Observe(FrontierMissions::BossPage(Mission),true);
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
        if (!FrontierEncounters::IsDrop(Id)) return EClaim::Failed;

    // Co-op counters and field notes are deferred until the participant is
    // eligible. The claim key is persisted in the very same write as the loot.
    const FFrontierCareerStats Before=Track;
    const auto Journal=Encounters;
    const bool Dirty=bLogDirty;
    ++Track.Bosses;
    Track.Objectives+=Result.Objectives;
    Track.Deaths+=Result.Deaths;
    for (int32 Id:Defeated) Observe(Id,true);
    Observe(FrontierMissions::BossPage(Result.Map),true);
    PaidMatches.Add(Result.Match);
    if (Record(Result.Role,EEvent::Evacuation,Result.XP,Result.Credits,Result.Map,&Defeated,
        Result.Supplies,RewardSlot(Result.Map,ERewardMode::Coop))) return EClaim::Granted;
    PaidMatches.Remove(Result.Match);
    Track=Before;
    Encounters=Journal;
    bLogDirty=Dirty;
    return EClaim::Failed;
}

FrontierPersonalLoot::EClaim UFrontierCareer::ClaimPvP(const FString& Match,int32 Role,int32 Variant,bool bEligible,
    int32 RewardKey)
{
    using namespace FrontierPersonalLoot;
    if (!bEligible) return EClaim::Ineligible;
    if (!ValidMatch(Match) || !Tracks.IsValidIndex(Role) || !IsPvPIndex(Variant)) return EClaim::Failed;
    if (PaidMatches.Contains(Match)) return EClaim::AlreadyClaimed;
    auto& Track=Tracks[Role];
    if (bReadOnly || Track.Chests==MAX_int32 || Items.Num()>=32768) return EClaim::Failed;
    // This is a match-owner entry point. Browsing the gallery, solo and PvE
    // cannot grant an exclusive item or progress a PvP chest counter.
    const auto* Previous=FirstRewards.Find(RewardKey);
    FFrontierMapReward First;
    if (!Previous)
    {
        First.Grade=PvPGrade;
        if (RewardKey!=INDEX_NONE) First.SourceMap=RewardMap(RewardKey);
        First.Models.Add(PvPId(Variant,FrontierStash::ArmorWeights[Role]));
    }
    const auto& Reward=Previous?*Previous:First;
    if (Reward.Models.Num()!=1 || !GrantModels(Reward)) return EClaim::Failed;
    const bool Created=!Previous && RewardKey!=INDEX_NONE;
    if (Created) FirstRewards.Add(RewardKey,MoveTemp(First));
    ++Track.Chests;
    ++Track.PvPChests;
    PaidMatches.Add(Match);
    if (Store()) return EClaim::Granted;
    if (Created) FirstRewards.Remove(RewardKey);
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

    // Exercise UE serialization and stale writers in disposable slots.
    const FString Base=FString(TEXT("FrontierLootQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A=Base+TEXT("_A"),B=Base+TEXT("_B");
    const FString JournalSlot=Base+TEXT("_Journal");
    if (UGameplayStatics::DoesSaveGameExist(A,0) || UGameplayStatics::DoesSaveGameExist(B,0) ||
        UGameplayStatics::DoesSaveGameExist(JournalSlot,0))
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
    for (const FString& Slot:{A,B,JournalSlot})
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
    const FString JournalSlot=Base+TEXT("_Journal");
    if (UGameplayStatics::DoesSaveGameExist(Primary, 0) || UGameplayStatics::DoesSaveGameExist(Secondary, 0) ||
        UGameplayStatics::DoesSaveGameExist(JournalSlot,0))
    {
        AddError(TEXT("Temporary career already exists"));
        return false;
    }
    auto* Pilot = UFrontierCareer::ReadSlot(Base);
    auto* Stale = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("New career"), !Pilot->IsReadOnly() && Pilot->ForRole(0).Threshold() == 100);
    auto* Legacy = UFrontierCareer::ReadSlot(Base);
    Legacy->ProfileId.Invalidate();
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
    Prior->ProfileId.Invalidate();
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
    TestTrue(TEXT("Remove upgraded journal"),UGameplayStatics::DeleteGameInSlot(JournalSlot,0));
    auto* PriorFour=UFrontierCareer::ReadSlot(Base);
    PriorFour->ProfileId.Invalidate();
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
    TestTrue(TEXT("Remove v5 journal"),UGameplayStatics::DeleteGameInSlot(JournalSlot,0));
    {
        // A real pre-A6 shape: v5, a paid match and no profile identifier.
        auto* Existing=UFrontierCareer::ReadSlot(Base);
        const FGuid Closed=FGuid::NewGuid();
        Existing->Revision=1;
        Existing->Credits=42;
        Existing->ProfileId.Invalidate();
        Existing->PaidMatches.Add(Closed.ToString());
        Existing->Tracks[2].Chests=Existing->Tracks[2].Evacuations=1;
        if (!TestTrue(TEXT("Prepare pre-A6 rewards"),StoreCareerCopy(Existing,Primary))) return false;
        auto* Migrating=UFrontierCareer::ReadSlot(Base);
        const auto Bound=Migrating->OwnerId();
        using FrontierPersonalLoot::EClaim;
        TestTrue(TEXT("Do not replay pre-A6 rewards on migration"),
            !Migrating->HasSavedOwner() && Bound.IsValid() && !Migrating->IsReadOnly() &&
            Migrating->SettlePvP(Bound,Closed,5,0,true)==EClaim::AlreadyClaimed &&
            Migrating->RecordObjective(2) && Migrating->HasSavedOwner());
        auto* Restored=UFrontierCareer::ReadSlot(Base);
        TestTrue(TEXT("Migrated owner and previous receipts persist together"),
            Restored->OwnerId()==Bound && Restored->HasSavedOwner() && Restored->Revision==2 &&
            Restored->Credits==42 && Restored->Tracks[2].Chests==1 &&
            Restored->SettlePvP(Bound,Closed,1,1,true)==EClaim::AlreadyClaimed);
        for (const FString& Path:{Primary,Secondary,JournalSlot})
            TestTrue(TEXT("Remove this pre-A6 fixture"),UGameplayStatics::DeleteGameInSlot(Path,0));
    }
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
        TestTrue(TEXT("Remove kit journal"),UGameplayStatics::DeleteGameInSlot(JournalSlot,0));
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
    // Keep the original test of a legacy A/B pair without a journal.
    TestTrue(TEXT("Remove journal to exercise legacy recovery"),UGameplayStatics::DeleteGameInSlot(JournalSlot,0));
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
    TestTrue(TEXT("Restore pair-only fixture"),UGameplayStatics::DeleteGameInSlot(JournalSlot,0));
    TestTrue(TEXT("Damage first slot"), UGameplayStatics::SaveDataToSlot(Torn, Primary, 0));
    TestTrue(TEXT("Damage second slot"), UGameplayStatics::SaveDataToSlot(Torn, Secondary, 0));
    TestTrue(TEXT("Never replace both failed slots"), UFrontierCareer::ReadSlot(Base)->IsReadOnly());
    TestTrue(TEXT("Remove test A"), UGameplayStatics::DeleteGameInSlot(Primary, 0));
    TestTrue(TEXT("Remove test B"), UGameplayStatics::DeleteGameInSlot(Secondary, 0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierDurabilityTest,"Frontier.Data.CareerRecovery",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierDurabilityTest::RunTest(const FString&)
{
    using FrontierPersonalLoot::EClaim;
    using C=UFrontierCareer;
    const FString Base=FString(TEXT("FrontierCommitQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A=Base+TEXT("_A"),B=Base+TEXT("_B"),J=Base+TEXT("_Journal");
    for (const FString& Name:{A,B,J})
        if (UGameplayStatics::DoesSaveGameExist(Name,0)) return false;
    ON_SCOPE_EXIT
    {
        for (const FString& Name:{A,B,J})
            if (UGameplayStatics::DoesSaveGameExist(Name,0))
                TestTrue(TEXT("Remove only this test's own slots"),UGameplayStatics::DeleteGameInSlot(Name,0));
    };
    const auto SameImage=[](const FString& Left,const FString& Right)
    {
        TArray<uint8> L,R;
        return UGameplayStatics::LoadDataFromSlot(L,Left,0) && UGameplayStatics::LoadDataFromSlot(R,Right,0) && L==R;
    };
    auto* Pilot=C::ReadSlot(Base);
    const FGuid Owner=Pilot->ProfileId;
    const FString ClaimKey=TEXT("recovery-pvp-1");
    const TArray<uint8> Broken={1,2,3,4};
    if (!TestTrue(TEXT("Initial durable generation"),Owner.IsValid() && Pilot->RecordDeath(0) &&
        Pilot->Revision==1 && SameImage(A,J))) return false;

    {
        TGuardValue<FString> NoCommit(SkipCareerWrite,J);
        TestTrue(TEXT("Refusal before commit rolls back item, chest, key and revision"),
            Pilot->ClaimPvP(ClaimKey,0,0,true)==EClaim::Failed && Pilot->Revision==1 &&
            !Pilot->PaidMatches.Contains(ClaimKey) && !Pilot->Tracks[0].Chests && SameImage(A,J));
    }
    const int32 Count=Pilot->Items.Num();
    {
        TGuardValue<FString> LostAck(DropCareerAck,J);
        TGuardValue<FString> NoPromotion(SkipCareerWrite,B);
        if (!TestTrue(TEXT("Read-back commits after a lost ACK even when publication fails"),
            Pilot->ClaimPvP(ClaimKey,0,0,true)==EClaim::Granted && Pilot->Revision==2 &&
            Pilot->Items.Num()==Count+1 && !UGameplayStatics::DoesSaveGameExist(B,0))) return false;
    }
    const FString Serial=Pilot->Items.Last().InstanceId;
    {
        TGuardValue<FString> NoAccess(BlockCareerRead,J);
        auto* Blocked=C::ReadSlot(Base);
        TestTrue(TEXT("A temporarily unreadable journal cannot be replaced from stale A"),
            Blocked->IsReadOnly() && Blocked->Revision==1 && !Blocked->RecordDeath(0));
    }
    auto* Restart=C::ReadSlot(Base);
    if (!TestTrue(TEXT("Journal restores pending promotion and original item identity"),
        Restart->UsedBackup() && !Restart->IsReadOnly() && Restart->ProfileId==Owner && Restart->Revision==2 &&
        Restart->ClaimPvP(ClaimKey,0,0,true)==EClaim::AlreadyClaimed &&
        Restart->Items.Num()==Count+1 && Restart->Items.Last().InstanceId==Serial)) return false;
    {
        TGuardValue<FString> NoRepair(SkipCareerWrite,B);
        TestTrue(TEXT("Do not overwrite the only committed copy before repairing B"),
            !Restart->RecordDeath(1) && Restart->Revision==2 && !Restart->Tracks[1].Deaths &&
            C::ReadSlot(Base)->PaidMatches.Contains(ClaimKey));
    }
    if (!TestTrue(TEXT("Repair succeeds before next journal write"),Restart->RecordDeath(1) &&
        Restart->Revision==3 && SameImage(A,J))) return false;
    auto* Previous=LoadCareerCopy(B);
    TestTrue(TEXT("Repaired generation retains the original payment"),
        Previous && Previous->Revision==2 && Previous->PaidMatches.Contains(ClaimKey));
    TestTrue(TEXT("Truncate newest generation"),UGameplayStatics::SaveDataToSlot(Broken,A,0));
    Restart=C::ReadSlot(Base);
    TestTrue(TEXT("Newest committed state restored without another chest"),
        Restart->UsedBackup() && Restart->Revision==3 && Restart->Tracks[1].Deaths==1 &&
        Restart->Tracks[0].PvPChests==1 && Restart->ClaimPvP(ClaimKey,0,0,true)==EClaim::AlreadyClaimed);
    {
        TGuardValue<FString> NoNewWrite(SkipCareerWrite,J);
        TestTrue(TEXT("Even if next commit fails the original is again redundant"),
            !Restart->RecordDeath(2) && SameImage(A,J));
    }
    TestTrue(TEXT("Truncate the journal"),UGameplayStatics::SaveDataToSlot(Broken,J,0));
    Restart=C::ReadSlot(Base);
    if (!TestTrue(TEXT("Damaged journal uses intact A and repairs on next commit"),
        Restart->UsedBackup() && Restart->Revision==3 && Restart->RecordDeath(2) &&
        Restart->Revision==4 && SameImage(B,J))) return false;

    auto* Alternate=LoadCareerCopy(B);
    if (!TestNotNull(TEXT("Valid isolated generation"),Alternate)) return false;
    ++Alternate->Credits;
    TestTrue(TEXT("Write valid but conflicting generation"),StoreCareerCopy(Alternate,J));
    auto* Locked=C::ReadSlot(Base);
    TestTrue(TEXT("Reject a split revision"),Locked->IsReadOnly() && !Locked->RecordDeath(0));
    TestTrue(TEXT("Replace B with the journal's conflicting revision"),StoreCareerCopy(Alternate,B) &&
        !C::ReadSlot(Base)->IsReadOnly() && SameImage(B,J));
    TestTrue(TEXT("Stale writer cannot overwrite a replacement at identical revision"),
        !Restart->RecordDeath(2) && Restart->IsReadOnly());
    auto* Other=C::NewSimulatedProfile();
    if (!TestTrue(TEXT("Insert another profile with a valid image"),Other->ProfileId!=Owner &&
        Other->RecordDeath(0) && Other->Revision==1 && Other->Valid() && StoreCareerCopy(Other,A))) return false;
    TestTrue(TEXT("An unrelated owner must block future saves"),C::ReadSlot(Base)->IsReadOnly());
    // Exercise both new payouts through the physical save journal, with the
    // same write failures a transient fixture cannot reproduce.
    const FString Root=FString(TEXT("FrontierCampaignQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString First=Root+TEXT("_A"),Second=Root+TEXT("_B"),Commit=Root+TEXT("_Journal");
    for (const FString& Name:{First,Second,Commit})
        if (UGameplayStatics::DoesSaveGameExist(Name,0)) return false;
    ON_SCOPE_EXIT
    {
        for (const FString& Name:{First,Second,Commit})
            if (UGameplayStatics::DoesSaveGameExist(Name,0))
                TestTrue(TEXT("Remove only campaign test fixtures"),UGameplayStatics::DeleteGameInSlot(Name,0));
    };
    auto* NewPilot=C::ReadSlot(Root);
    if (!TestTrue(TEXT("First launch must remain on map one after a journal restart"),
        NewPilot->RecordDeath(0) && C::ReadSlot(Root)->LastUnlockedMap()==1)) return false;
    const auto NewOwner=NewPilot->OwnerId();
    const auto Arena=FGuid::NewGuid();
    const int32 AtStart=NewPilot->Items.Num();
    FrontierPersonalLoot::FExtraction Win;
    Win.Match=FGuid::NewGuid().ToString();
    Win.Players=1;Win.Role=1;Win.Map=1;Win.XP=17;Win.Credits=54;Win.bEligible=true;
    const FFrontierSoloRun Sample{14,1,44.7,103.75};
    {
        TGuardValue<FString> NoCommit(SkipCareerWrite,Commit);
        if (!TestTrue(TEXT("Failed journal leaves the map, stats, items and both receipts untouched"),
            NewPilot->Settle(NewOwner,Win,{},true,&Sample)==EClaim::Failed &&
            NewPilot->SettleSurvival(Arena,1,1)==EClaim::Failed &&
            !NewPilot->SoloStats(1) && NewPilot->LastUnlockedMap()==1 &&
            NewPilot->SurvivalReceipts.IsEmpty() && NewPilot->PaidMatches.IsEmpty() &&
            NewPilot->Items.Num()==AtStart && NewPilot->Revision==1 && SameImage(First,Commit))) return false;
    }
    {
        TGuardValue<FString> NoPromotion(SkipCareerWrite,Second);
        if (!TestTrue(TEXT("Committed solo run can be read from journal without generation B"),
            NewPilot->Settle(NewOwner,Win,{},true,&Sample)==EClaim::Granted)) return false;
    }
    NewPilot=C::ReadSlot(Root);
    if (!TestTrue(TEXT("Solo reward and measurements survive an interruption together"),
        NewPilot->UsedBackup() && NewPilot->LastUnlockedMap()==2 &&
        NewPilot->SoloStats(1) && NewPilot->SoloStats(1)->Damage==45 &&
        NewPilot->Settle(NewOwner,Win,{},true,&Sample)==EClaim::AlreadyClaimed &&
        NewPilot->SettleSurvival(Arena,1,1)==EClaim::Granted && SameImage(First,Commit))) return false;
    {
        TGuardValue<FString> LostAck(DropCareerAck,Commit);
        TGuardValue<FString> NoPromotion(SkipCareerWrite,Second);
        if (!TestTrue(TEXT("Survival second stage commit with lost ack and no promotion"),
            NewPilot->SettleSurvival(Arena,1,2)==EClaim::Granted)) return false;
    }
    NewPilot=C::ReadSlot(Root);
    if (!TestTrue(TEXT("Restart never duplicates committed stage or resets solo progress"),
        NewPilot->UsedBackup() && NewPilot->Revision==4 && NewPilot->Tracks[1].SurvivalChests==2 &&
        NewPilot->SettleSurvival(Arena,1,1)==EClaim::AlreadyClaimed &&
        NewPilot->SettleSurvival(Arena,1,2)==EClaim::AlreadyClaimed &&
        NewPilot->SettleSurvival(Arena,1,3)==EClaim::Granted && NewPilot->LastUnlockedMap()==2 &&
        NewPilot->SoloStats(1) && NewPilot->SoloStats(1)->Completions==1 && SameImage(First,Commit))) return false;
    AddInfo(TEXT("FRONTIER_MODE_RECOVERY PASS solo=1 stages=3 write_faults=5"));
    return !HasAnyErrors();
}
#endif
