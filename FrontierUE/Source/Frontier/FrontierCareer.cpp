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
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "HAL/Thread.h"
#include "Templates/Function.h"
#include "Misc/CoreDelegates.h"
#include "PlatformFeatures.h"
#include "SaveGameSystem.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FrontierMenuSave.h"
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

    // Both the compare and the write are protected. After any interrupted
    // write all copies must still agree byte-for-byte or be revalidated.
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

    // One profile, at most two small immutable images. No mutable careers,
    // UObject references, filenames from other sessions or timestamps. Access
    // only with CareerStorageLock and the physical slot lock held.
    struct FVerifiedGenerations
    {
        static constexpr int32 MaxImage=512*1024;
        FString Base;
        FGuid Owner;
        int64 Number=0;
        uint32 Checksum=0;
        TArray<uint8> Current,Previous;

        void Remember(const FString& Key,FGuid Profile,int64 Generation,uint32 CRC,TArray<uint8>&& Image)
        {
            if (!Profile.IsValid() || Generation<1 || Image.IsEmpty() || Image.Num()>MaxImage)
            {
                *this={};
                return;
            }
            if (Number==Generation-1 && Base==Key && Owner==Profile) Previous=MoveTemp(Current);
            else Previous.Empty();
            Base=Key;
            Owner=Profile;
            Number=Generation;
            Checksum=CRC;
            Current=MoveTemp(Image);
        }

        bool Matches(ISaveGameSystem& Files,const TArray<uint8>& Journal) const
        {
            TArray<uint8> Bytes;
            auto Same=[&](const TCHAR* Suffix,const TArray<uint8>& Expected)
            {
                const FString Name=Base+Suffix;
#if WITH_DEV_AUTOMATION_TESTS
                if (Name==BlockCareerRead) return false;
#endif
                if (Expected.IsEmpty())
                    return Files.DoesSaveGameExistWithResult(*Name,0)==ISaveGameSystem::ESaveExistsResult::DoesNotExist;
                // Known files need one open, not a separate existence query.
                Bytes.Reset();
                return Files.LoadGame(false,*Name,0,Bytes) && Bytes==Expected;
            };
            const bool Odd=(Number%2)!=0;
            return Same(TEXT("_A"),Odd?Current:Previous) && Same(TEXT("_B"),Odd?Previous:Current) &&
                Same(TEXT("_Journal"),Journal);
        }
        bool Matches(const FString& Key,FGuid Profile,int64 Generation,uint32 CRC) const
        {
            if (!Generation || Generation!=Number || Base!=Key || Owner!=Profile || Checksum!=CRC ||
                Current.IsEmpty() || (Generation>1 && Previous.IsEmpty())) return false;
            auto* Files=IPlatformFeaturesModule::Get().GetSaveGameSystem();
            return Files && Matches(*Files,Current);
        }
    };
    FVerifiedGenerations VerifiedGenerations;

    bool WriteCheckedImage(ISaveGameSystem& Files,const TArray<uint8>& Bytes,const FString& Slot)
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (Slot==SkipCareerWrite) return false;
#endif
        bool Reported=Files.SaveGame(false,*Slot,0,Bytes);
#if WITH_DEV_AUTOMATION_TESTS
        if (Slot==DropCareerAck) Reported=false;
#endif
        // A missing acknowledgement can still mean the write succeeded.
        // Retrying the read is safe; repeating the reward calculation is not.
        TArray<uint8> Check;
        if (Files.LoadGame(false,*Slot,0,Check) && Check==Bytes) return true;
        if (!Reported) return false;
        Check.Reset();
        return Files.LoadGame(false,*Slot,0,Check) && Check==Bytes;
    }

    bool WriteCareerImage(const TArray<uint8>& Bytes,const FString& Slot)
    {
        auto* Files=IPlatformFeaturesModule::Get().GetSaveGameSystem();
        return Files && !Bytes.IsEmpty() && !Slot.IsEmpty() && WriteCheckedImage(*Files,Bytes,Slot);
    }

    // Lock order: promotion gate, prior work fence, storage, physical profile.
    // The worker never needs the gate, a UObject or the game thread. The journal
    // is always committed and read back synchronously before launch.
    thread_local bool AllowKitMirror=false;
    FCriticalSection PromotionGate;

    // Exactly one sleeping worker and one mailbox. Producers and lifecycle
    // callbacks serialize on PromotionGate. Only the mailbox is shared with
    // the consumer, which must be able to finish while that gate is held.
    struct FKitMirrorWorker
    {
        FThread Thread;
        FEvent* Wake=nullptr;
        FEvent* Finished=nullptr;
        FCriticalSection Mailbox;
        TUniqueFunction<void()> Job;
        bool InFlight=false;
        bool Suspended=false;
        bool Closing=false;
#if WITH_DEV_AUTOMATION_TESTS
        int32 Starts=0;
#endif

        void Run()
        {
            for (;;)
            {
                Wake->Wait();
                {
                    TUniqueFunction<void()> Work;
                    {
                        FScopeLock Access(&Mailbox);
                        Work=MoveTemp(Job);
                    }
                    // An empty wake is sent only after the final fence.
                    if (!Work) return;
                    Work();
                }
                Finished->Trigger();
            }
        }

        void ReleaseEvents()
        {
            if (Wake) FPlatformProcess::ReturnSynchEventToPool(Wake);
            if (Finished) FPlatformProcess::ReturnSynchEventToPool(Finished);
            Wake=Finished=nullptr;
        }

        void Start()
        {
            if (Suspended || Closing || Thread.IsJoinable() || IsEngineExitRequested() ||
                !FPlatformProcess::SupportsMultithreading()) return;
            Wake=FPlatformProcess::GetSynchEventFromPool(false);
            Finished=FPlatformProcess::GetSynchEventFromPool(false);
            if (Wake && Finished)
                Thread=FThread(TEXT("FrontierKitMirror"),[this](){ Run(); });
            if (!Thread.IsJoinable()) ReleaseEvents();
#if WITH_DEV_AUTOMATION_TESTS
            else ++Starts;
#endif
        }

        bool Ready() const
        {
            return !Suspended && !Closing && !InFlight && Thread.IsJoinable();
        }

        void Submit(TUniqueFunction<void()> Work)
        {
            check(Ready());
            {
                FScopeLock Access(&Mailbox);
                Job=MoveTemp(Work);
            }
            InFlight=true;
            Wake->Trigger();
        }

        void Fence()
        {
            if (!InFlight) return;
            if (!Finished->Wait(2000u))
            {
                // Never orphan a writer or allow it to race the next save.
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_KIT_MIRROR waiting for storage >2s"));
                Finished->Wait();
            }
            InFlight=false;
        }

        void Stop()
        {
            Fence();
            if (!Thread.IsJoinable()) return;
            Wake->Trigger();
            Thread.Join();
            ReleaseEvents();
        }
    };
    FKitMirrorWorker MirrorWorker;

    void FenceMirror()
    {
        MirrorWorker.Fence();
    }

#if WITH_DEV_AUTOMATION_TESTS
    void DrainMirror()
    {
        FScopeLock Gate(&PromotionGate);
        FenceMirror();
    }
#endif

    void SuspendMirror()
    {
        FScopeLock Gate(&PromotionGate);
        MirrorWorker.Suspended=true;
        MirrorWorker.Stop();
    }

    void ResumeMirror()
    {
        FScopeLock Gate(&PromotionGate);
        MirrorWorker.Suspended=false;
        MirrorWorker.Start();
    }

    void CloseMirror()
    {
        FScopeLock Gate(&PromotionGate);
        MirrorWorker.Closing=true;
        MirrorWorker.Stop();
    }

    struct FMirrorExitFence
    {
        FDelegateHandle Exiting=FCoreDelegates::OnEnginePreExit.AddStatic(CloseMirror);
        FDelegateHandle Suspended=FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddStatic(SuspendMirror);
        FDelegateHandle Resumed=FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddStatic(ResumeMirror);
        ~FMirrorExitFence()
        {
            CloseMirror();
            FCoreDelegates::OnEnginePreExit.Remove(Exiting);
            FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(Suspended);
            FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(Resumed);
        }
    };

    void PrimeMirror()
    {
        if (!IsInGameThread() || IsEngineExitRequested() || MirrorWorker.Thread.IsJoinable() ||
            !FPlatformProcess::SupportsMultithreading()) return;
        auto& Module=IPlatformFeaturesModule::Get();
        auto* Files=Module.GetSaveGameSystem();
        if (!Files || Files!=Module.IPlatformFeaturesModule::GetSaveGameSystem()) return;
        static FMirrorExitFence ExitFence;
        MirrorWorker.Start();
    }

    bool QueueKitMirror(const FString& Base,const FString& Target,FGuid Owner,int64 Generation,uint32 CRC,
        TArray<uint8>& Image,bool Verified,double Began)
    {
        if (!AllowKitMirror || !IsInGameThread() || !MirrorWorker.Ready() ||
            IsEngineExitRequested() || (!Verified && Generation!=1) || Image.Num()>FVerifiedGenerations::MaxImage)
            return false;
        auto& Module=IPlatformFeaturesModule::Get();
        auto* Files=Module.GetSaveGameSystem();
        // Only UE's built-in local file backend is eligible. A different
        // platform provider can require user or game-thread callbacks.
        if (!Files || Files!=Module.IPlatformFeaturesModule::GetSaveGameSystem()) return false;
        FVerifiedGenerations Prior;
        if (Verified) Prior=VerifiedGenerations;
        else Prior.Base=Base;
#if WITH_DEV_AUTOMATION_TESTS
        const FString Skip=SkipCareerWrite,Drop=DropCareerAck,Blocked=BlockCareerRead;
        const bool Measure=FParse::Param(FCommandLine::Get(),TEXT("FrontierVerify"));
#endif
        MirrorWorker.Submit(
            [Files,Target,Owner,Generation,CRC,Began,Before=MoveTemp(Prior),Bytes=MoveTemp(Image)
#if WITH_DEV_AUTOMATION_TESTS
             ,Skip,Drop,Blocked,Measure
#endif
             ]() mutable
            {
#if WITH_DEV_AUTOMATION_TESTS
                const double StartedAt=FPlatformTime::Seconds();
                TGuardValue<FString> NoWrite(SkipCareerWrite,Skip);
                TGuardValue<FString> NoAck(DropCareerAck,Drop);
                TGuardValue<FString> NoRead(BlockCareerRead,Blocked);
#endif
                FScopeLock Serial(&CareerStorageLock);
                FCareerFileLock Lock(Before.Base,true);
#if WITH_DEV_AUTOMATION_TESTS
                const double LockedAt=FPlatformTime::Seconds();
#endif
                // Another process may have advanced, repaired or replaced any
                // of the three slots since commit. Never publish over a change.
                const bool Published=Lock.Acquired && Before.Matches(*Files,Bytes) &&
                    WriteCheckedImage(*Files,Bytes,Target);
                if (Published) VerifiedGenerations.Remember(Before.Base,Owner,Generation,CRC,MoveTemp(Bytes));
                else VerifiedGenerations={};
                if (!Published)
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_KIT_MIRROR revision=%lld deferred to recovery"),Generation);
#if WITH_DEV_AUTOMATION_TESTS
                if (Measure)
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_KIT_MIRROR revision=%lld ok=%d total_ms=%.3f started_ms=%.3f lock_ms=%.3f"),
                        Generation,int32(Published),1000.*(FPlatformTime::Seconds()-Began),
                        1000.*(StartedAt-Began),1000.*(LockedAt-StartedAt));
#else
                (void)Began;
#endif
            });
        return true;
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

void FFrontierCareerStats::AddExperience(int32 Amount)
{
    if (Amount<=0 || Level>=MaxLevel) return;
    int64 Total=int64(Experience)+Amount;
    while (Level<MaxLevel)
    {
        const int32 Needed=Threshold();
        if (Total<Needed) break;
        Total-=Needed;
        ++Level;
    }
    Experience=Level==MaxLevel?0:int32(Total);
}

bool UFrontierCareer::Valid() const
{
    if (!ValidLedger()) return false;
    if (!FrontierFirstAid::Valid(SmallLeft,SmallRight,LargeKits)) return false;
    if (Version != CurrentVersion || Revision <= 0 || Credits < 0 || Tracks.Num() != ClassCount) return false;
    for (int32 I = 0; I < ClassCount; ++I)
    {
        const auto& T = Tracks[I];
        const int64 MissionChests=int64(T.Chests)-T.PvPChests-T.SurvivalChests-T.TrainingChests;
        if (T.ClassId != I || T.Deaths < 0 || T.Objectives < 0 || T.Bosses < 0 ||
            T.PvPChests < 0 || T.SurvivalChests < 0 || T.TrainingChests < 0 ||
            MissionChests < 0 || T.Evacuations < MissionChests ||
            T.Level < 1 || T.Level > T.MaxLevel ||
            T.Experience < 0 || (T.Level == T.MaxLevel ? T.Experience != 0 : T.Experience >= T.Threshold()))
            return false;
    }
    if (!Encounters.IsEmpty() && Encounters.Num()!=42 && Encounters.Num()!=FrontierEncounters::CatalogCount) return false;
    for (int32 Value:Encounters) if (Value<0) return false;
    for (const FString& Id:PaidMatches) if (!ValidMatch(Id)) return false;
    return SiteEpoch==1 && ValidStash() && ValidBase() && ValidBuilds();
}

UFrontierCareer* UFrontierCareer::ReadSlot(const FString& Base,TArray<uint8>* RepairImage)
{
    // The writer passes RepairImage while already holding both locks.
    FScopeLock Gate(&PromotionGate);
    FenceMirror();
    const bool Memory=IsMemoryCareer(Base);
    if (!Memory && !RepairImage) PrimeMirror();
    FScopeLock Serial(&CareerStorageLock);
    FCareerFileLock Lock(Base,!Memory && !RepairImage);
    if (RepairImage) RepairImage->Reset();
    UFrontierCareer* Best = nullptr;
    bool Damaged=false, Newer=false, Conflict=false, FromJournal=false, Unavailable=false;
    FGuid Owner;
    int64 HighestLegacy=0,HighestRejected=0;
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
        if (!Copy) { Damaged=true; continue; }
        if (!Copy->PrepareStash() || !Copy->Valid())
        {
            // A decoded, checksummed generation may contain a paid order
            // our migration cannot interpret. Preserve it until repaired.
            HighestRejected=FMath::Max(HighestRejected,Copy->Revision);
            Damaged=true;
            continue;
        }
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
        (Best && HighestRejected>=Best->Revision) ||
        (Best && Owner.IsValid() && HighestLegacy>=Best->Revision);
    if (Best && FromJournal && RepairImage && !ReadOnly) *RepairImage=MoveTemp(Latest);
    // Seed on a normal physical read as well, so travel and cold launches do
    // not need to deserialize both slots again at the first kit use.
    if (Best && !ReadOnly && !Recovered && Best->ProfileId.IsValid())
    {
        VerifiedGenerations.Remember(Base,Best->ProfileId,Best->Revision,Best->LoadedChecksum,MoveTemp(Latest));
        if (VerifiedGenerations.Number>1 && FirstRevision==Best->Revision-1 && FirstImage.Num()<=FVerifiedGenerations::MaxImage)
            VerifiedGenerations.Previous=MoveTemp(FirstImage);
    }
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
    // A brand new profile can enter a fight before any trip to the equipment
    // screen. Warm the serializer once while opening the profile, never write
    // a file here and never spend a consumable before a verified journal.
    if(!Memory && !RepairImage && Best->Revision==0 && !ReadOnly)
    {
        static bool Ready=false;
        if(!Ready && IsInGameThread())
        {
            TArray<uint8> Scratch;
            Ready=UGameplayStatics::SaveGameToMemory(Best,Scratch);
        }
    }
    return Best;
}

UFrontierCareer* UFrontierCareer::Read()
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if (UFrontierMenuSave::IsNicknameProbe()) return ReadSlot(TEXT("FrontierNickCareerQA"));
    // A single isolated, on-disk account for the cross-map Slate receipt test.
    // The usual menu probe is intentionally volatile on every map change.
    FString Sandbox;
    if (FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchShip")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchAudit")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierMenuTest")) &&
        FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Sandbox) &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),Sandbox))
        return ReadSlot(TEXT("FrontierShipReceiptQA"));
#endif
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
    const double StoreStarted=FPlatformTime::Seconds();
    if (bReadOnly || SlotBase.IsEmpty() || Revision == MAX_int64) return false;
    FScopeLock Gate(&PromotionGate);
    FenceMirror();
    // Never let an old instance replace a newer snapshot after travel or another PIE session.
    FScopeLock Serial(&CareerStorageLock);
    const bool Memory=IsMemoryCareer(SlotBase);
    FCareerFileLock Lock(SlotBase,!Memory);
    if (!Lock.Acquired) return false;
    TArray<uint8> RepairImage;
    const bool Verified=!Memory && !bLegacyOwner && !bRecovered &&
        VerifiedGenerations.Matches(SlotBase,ProfileId,Revision,LoadedChecksum);
    // Changed or inaccessible images take the complete recovery path. Never
    // infer a successful write from a generation number, hash or file age.
    const auto* OnDisk=(Memory || Verified)?nullptr:ReadSlot(SlotBase,&RepairImage);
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
#if WITH_DEV_AUTOMATION_TESTS
    const double ComparedAt=FPlatformTime::Seconds();
#endif
    const auto Before=Shelves;
    const bool Next=bArmorNext;
    if (Shelves.IsEmpty()) Shelves.Init(0,6);
    TArray<int32> Released;
    FrontierCargo::Settle(Items,Items.Num(),Shelves,Materials,bArmorNext,RackCapacity(),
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
            if (!EncodeCareer(this,Bytes,Checksum)) return false;
#if WITH_DEV_AUTOMATION_TESTS
            const double EncodedAt=FPlatformTime::Seconds();
#endif
            if (!WriteCareerImage(Bytes,SlotBase+TEXT("_Journal"))) return false;
#if WITH_DEV_AUTOMATION_TESTS
            const double CommittedAt=FPlatformTime::Seconds();
#endif
            LoadedChecksum=Checksum;
            bLegacyOwner=false;
            const bool Queued=QueueKitMirror(SlotBase,Target,ProfileId,Revision,Checksum,Bytes,Verified,StoreStarted);
            bRecovered=!Queued && !WriteCareerImage(Bytes,Target);
            if (!Queued)
            {
                if (!bRecovered) VerifiedGenerations.Remember(SlotBase,ProfileId,Revision,Checksum,MoveTemp(Bytes));
                else VerifiedGenerations={};
            }
#if WITH_DEV_AUTOMATION_TESTS
            if (FParse::Param(FCommandLine::Get(),TEXT("FrontierVerify")))
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_STORE revision=%lld verified=%d queued=%d read_ms=%.3f encode_ms=%.3f journal_ms=%.3f submit_ms=%.3f"),
                    Revision,int32(Verified),int32(Queued),1000.*(ComparedAt-StoreStarted),1000.*(EncodedAt-ComparedAt),
                    1000.*(CommittedAt-EncodedAt),1000.*(FPlatformTime::Seconds()-CommittedAt));
#endif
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
    const int32 PriorRecycled=RecycledAtGrant;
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
    T.AddExperience(XP);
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
    RecycledAtGrant=PriorRecycled;
    Materials = OldMaterials;
    T = Before;
    return false;
}

bool UFrontierCareer::UseKit(int32 Slot,float& HP,float MaxHP)
{
#if WITH_DEV_AUTOMATION_TESTS
    const double KitStarted=FPlatformTime::Seconds();
#endif
    const float Next=FrontierFirstAid::After(Slot,HP,MaxHP);
    if (bReadOnly || Kits(Slot)<=0 || !(Next>HP)) return false;
    int32& Stock=Slot==0?SmallLeft:Slot==1?SmallRight:LargeKits;
    --Stock;
    TGuardValue<bool> PermitKitMirror(AllowKitMirror,true);
    if (!Store()) { ++Stock; return false; }
    HP=Next;
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(),TEXT("FrontierVerify")))
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_KIT_SAVE ms=%.3f revision=%lld"),
            1000.*(FPlatformTime::Seconds()-KitStarted),Revision);
#endif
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
    if (!ValidMatch(Match) || !Tracks.IsValidIndex(Role) || RewardKey>=TrainingSlotBase ||
        !IsPvPIndex(Variant)) return EClaim::Failed;
    if (PaidMatches.Contains(Match)) return EClaim::AlreadyClaimed;
    auto& Track=Tracks[Role];
    if (bReadOnly || Track.Chests==MAX_int32) return EClaim::Failed;
    const auto Before=Track;
    const auto* Previous=FirstRewards.Find(RewardKey);
    FFrontierMapReward First;
    if (!Previous)
    {
        First.Grade=PvPGrade;
        First.PvPVariant=Variant;
        if (RewardKey!=INDEX_NONE) First.SourceMap=ArenaPowerMap(RewardMap(RewardKey));
        if (!DrawEquippedModels(First,Role)) return EClaim::Failed;
    }
    const auto& Reward=Previous?*Previous:First;
    const int32 OldCount=Items.Num();
    const auto BeforeMaterials=Materials;
    const int32 PriorRecycled=RecycledAtGrant;
    if (Reward.Models.Num()>2 || !GrantModels(Reward))
    {
        Items.SetNum(OldCount);
        return EClaim::Failed;
    }
    const bool Created=!Previous && RewardKey!=INDEX_NONE;
    if (Created) FirstRewards.Add(RewardKey,MoveTemp(First));
    ++Track.Chests;
    ++Track.PvPChests;
    Track.AddExperience(PvPXP);
    PaidMatches.Add(Match);
    if (Store()) return EClaim::Granted;
    if (Created) FirstRewards.Remove(RewardKey);
    PaidMatches.Remove(Match);
    Track=Before;
    Materials=BeforeMaterials;
    RecycledAtGrant=PriorRecycled;
    Items.SetNum(OldCount);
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
            // Three independent rolls. A module is neither a second weapon
            // nor a second armour plate. Check each ceiling, including pending loot.
            int32 ArmorCount=0,WeaponCount=0,ModuleCount=0;
            for(int32 N=ItemsBefore;N<Player->GetItems().Num();++N)
            {
                const auto& Pick=Player->GetItems()[N];
                if(Pick.ArmorType>=0) ++ArmorCount;
                else if(Pick.Slot()==0) ++WeaponCount;
                else if(Pick.Slot()>0 && Pick.Slot()<FrontierStash::ArmorBase) ++ModuleCount;
                else AddError(TEXT("Unrecognized loot slot"));
            }
            TestTrue(TEXT("Map one allows one roll per category per seat"),
                ArmorCount<=1 && WeaponCount<=1 && ModuleCount<=1 &&
                Player->GetItems().Num()-ItemsBefore==ArmorCount+WeaponCount+ModuleCount);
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
    Colony.Levels[0]=1;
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
    TGuardValue<int32> ArmorOnly(ForcedGearMask,1);
    TSet<FString> Titles;
    for (int32 I=0;I<PvPCount;++I)
    {
        const FString Match=FString::Printf(TEXT("pvp-%d"),I);
        const int32 Index=Owner->GetItems().Num();
        const FString Title=PvPChest(I,false);
        Titles.Add(Title);
        TestTrue(TEXT("PvP chest is visibly marked"),Title.StartsWith(TEXT("PVP")) && PvPChest(I,true).StartsWith(TEXT("PVP")));
        TestTrue(TEXT("Armour-only outcome grants the exclusive item"),Owner->ClaimPvP(Match,I,I,true)==EClaim::Granted &&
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
    for (int32 I=0;I<11;++I)
        TestTrue(TEXT("A full warehouse keeps the reward in reserve"),
            Packed->ClaimPvP(FString::FromInt(I),0,I%PvPCount,true)==EClaim::Granted);
    TestTrue(TEXT("Overflow is owned but not equipped"),
        Packed->StorageUsed()==10 && Packed->GetItems().Num()==17 && Packed->GetItems().Last().bPending && !Packed->CanEquip(0,16));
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
    TGuardValue<int32> BothGearTypes(FrontierPersonalLoot::ForcedGearMask,3);
    const int32 InitialItems=Pilot->Items.Num();
    const TArray<uint8> Broken={1,2,3,4};
    if (!TestTrue(TEXT("Initial durable generation"),Owner.IsValid() && Pilot->RecordDeath(0) &&
        Pilot->Revision==1 && SameImage(A,J))) return false;

    {
        TGuardValue<FString> NoCommit(SkipCareerWrite,J);
        TestTrue(TEXT("Refusal before commit rolls back item, chest, key and revision"),
            Pilot->ClaimPvP(ClaimKey,0,0,true)==EClaim::Failed && Pilot->Revision==1 &&
            !Pilot->PaidMatches.Contains(ClaimKey) && !Pilot->Tracks[0].Chests &&
            Pilot->Items.Num()==InitialItems && SameImage(A,J));
    }
    const int32 Count=Pilot->Items.Num();
    {
        TGuardValue<FString> LostAck(DropCareerAck,J);
        TGuardValue<FString> NoPromotion(SkipCareerWrite,B);
        if (!TestTrue(TEXT("Read-back commits after a lost ACK even when publication fails"),
            Pilot->ClaimPvP(ClaimKey,0,0,true)==EClaim::Granted && Pilot->Revision==2 &&
            Pilot->Items.Num()==Count+2 && !UGameplayStatics::DoesSaveGameExist(B,0))) return false;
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
        Restart->Items.Num()==Count+2 && Restart->Items.Last().InstanceId==Serial)) return false;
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
    auto* Hot=C::ReadSlot(Base);
    {
        FScopeLock SerialLock(&CareerStorageLock);
        FCareerFileLock PhysicalLock(Base,true);
        if (!TestTrue(TEXT("A clean, physically matching pair and journal are reusable"),
            PhysicalLock.Acquired && VerifiedGenerations.Matches(Base,Owner,4,Hot->LoadedChecksum) &&
            !VerifiedGenerations.Matches(Base,Owner,3,Hot->LoadedChecksum) &&
            !VerifiedGenerations.Matches(Base,FGuid::NewGuid(),4,Hot->LoadedChecksum))) return false;
    }
    {
        TGuardValue<FString> NoAccess(BlockCareerRead,A);
        auto* Guarded=C::ReadSlot(Base);
        TestTrue(TEXT("Unavailability still blocks a committed career"),Guarded->IsReadOnly());
    }
    ++Alternate->Credits;
    TestTrue(TEXT("Write valid but conflicting generation"),StoreCareerCopy(Alternate,J));
    TestTrue(TEXT("A warm writer reads even the journal and rejects a conflicting replacement"),
        !Hot->RecordDeath(0) && Hot->IsReadOnly() && Hot->Revision==4 && !SameImage(B,J));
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
    {
        const FString Site=Root+TEXT("_PaidSite");
        const FString SiteA=Site+TEXT("_A"),SiteB=Site+TEXT("_B"),SiteJ=Site+TEXT("_Journal");
        for (const FString& Name:{SiteA,SiteB,SiteJ})
            if (UGameplayStatics::DoesSaveGameExist(Name,0)) return false;
        ON_SCOPE_EXIT
        {
            for (const FString& Name:{SiteA,SiteB,SiteJ})
                if (UGameplayStatics::DoesSaveGameExist(Name,0))
                    TestTrue(TEXT("Remove isolated construction fixture"),UGameplayStatics::DeleteGameInSlot(Name,0));
        };
        auto* Builder=C::ReadSlot(Site);
        Builder->SiteLevels={1,0,0,0,0,0};
        Builder->Studies.Init(0,C::ClassCount);
        Builder->Materials.Init(100,6);
        Builder->Credits=200;
        if (!TestTrue(TEXT("Prepay a real warehouse order"),Builder->RecordDeath(0) &&
            Builder->DevelopBase(1,0) && Builder->Revision==2 && SameImage(SiteB,SiteJ))) return false;
        TArray<uint8> Paid,Rejected,Check;
        if (!UGameplayStatics::LoadDataFromSlot(Paid,SiteB,0)) return false;
        auto* Invalid=LoadCareerCopy(SiteB);
        if (!TestNotNull(TEXT("Load prepaid construction fixture"),Invalid)) return false;
        Invalid->WorkDueUtc=0;
        if (!TestTrue(TEXT("A decoded but invalid peer of the same revision blocks writes"),
            StoreCareerCopy(Invalid,SiteJ) && C::ReadSlot(Site)->IsReadOnly() &&
            UGameplayStatics::LoadDataFromSlot(Rejected,SiteJ,0) && StoreCareerCopy(Invalid,SiteB))) return false;
        auto* Fallback=C::ReadSlot(Site);
        TestTrue(TEXT("Neither an older fallback nor a warm writer can overwrite newer rejected orders"),
            Fallback->Revision==1 && Fallback->IsReadOnly() && !Fallback->RecordDeath(0) &&
            !Builder->RecordDeath(0) && UGameplayStatics::LoadDataFromSlot(Check,SiteJ,0) &&
            Check==Rejected && SameImage(SiteJ,SiteB));
        Invalid->Revision=1;
        if (!TestTrue(TEXT("Restore the paid order with only the older image invalid"),
            UGameplayStatics::SaveDataToSlot(Paid,SiteJ,0) && UGameplayStatics::SaveDataToSlot(Paid,SiteB,0) &&
            StoreCareerCopy(Invalid,SiteA))) return false;
        auto* Repaired=C::ReadSlot(Site);
        TestTrue(TEXT("Older invalid copies remain repairable without a second charge"),
            !Repaired->IsReadOnly() && Repaired->Revision==2 && Repaired->Credits==120 &&
            Repaired->Materials[0]==90 && Repaired->RecordDeath(0) && SameImage(SiteA,SiteJ));
    }
    // A real kit debit must be recoverable immediately, including when a
    // worker cannot publish its redundant copy. ReadSlot fences that worker.
    const FString Med=Root+TEXT("_Kit");
    const FString MedA=Med+TEXT("_A"),MedB=Med+TEXT("_B"),MedJ=Med+TEXT("_Journal");
    for (const FString& Name:{MedA,MedB,MedJ})
        if (UGameplayStatics::DoesSaveGameExist(Name,0)) return false;
    ON_SCOPE_EXIT
    {
        DrainMirror();
        for (const FString& Name:{MedA,MedB,MedJ})
            if (UGameplayStatics::DoesSaveGameExist(Name,0))
                TestTrue(TEXT("Remove kit mirror fixtures"),UGameplayStatics::DeleteGameInSlot(Name,0));
    };
    auto* Medic=C::ReadSlot(Med);
    int32 InitialStarts=0;
    bool Warm=false;
    {
        FScopeLock Gate(&PromotionGate);
        InitialStarts=MirrorWorker.Starts;
        Warm=MirrorWorker.Ready();
    }
    Medic->SmallLeft=4;
    float Life=10.f;
    {
        TGuardValue<FString> NoCommit(SkipCareerWrite,MedJ);
        TestTrue(TEXT("No journal means no heal, no debit and no detached publication"),
            !Medic->UseKit(0,Life,100.f) && Life==10.f && Medic->SmallLeft==4 && !Medic->Revision &&
            !UGameplayStatics::DoesSaveGameExist(MedA,0));
    }
    if (!TestTrue(TEXT("First heal followed immediately by a cross-load"),
        Medic->UseKit(0,Life,100.f) && Life==60.f && C::ReadSlot(Med)->SmallLeft==3 && SameImage(MedA,MedJ))) return false;
    auto* StaleMedic=C::ReadSlot(Med);
    {
        TGuardValue<FString> NoMirror(SkipCareerWrite,MedB);
        Life=10.f;
        if (!TestTrue(TEXT("A missing mirror keeps a committed debit"),
            Medic->UseKit(0,Life,100.f) && Life==60.f && Medic->SmallLeft==2)) return false;
    }
    Medic=C::ReadSlot(Med);
    TestTrue(TEXT("Next reader uses verified journal and older writer cannot double spend"),
        Medic->UsedBackup() && Medic->SmallLeft==2 && Medic->Revision==2 &&
        !UGameplayStatics::DoesSaveGameExist(MedB,0) && !StaleMedic->UseKit(0,Life,100.f) &&
        Life==60.f && StaleMedic->SmallLeft==3);
    Life=1.f;
    TestTrue(TEXT("Repair before overwrite, then fence a subsequent store and read"),
        Medic->UseKit(0,Life,100.f) && SameImage(MedA,MedJ) && Medic->UseKit(0,Life,100.f) &&
        Medic->RecordDeath(2) && C::ReadSlot(Med)->Revision==5 && SameImage(MedA,MedJ) &&
        !C::ReadSlot(Med)->SmallLeft);
    // Hold the normal locks on this thread to stage another writer between
    // commit and promotion. Release both before waiting for the worker.
    bool StagedReplacement=false;
    {
        FScopeLock HoldGate(&PromotionGate);
        FenceMirror();
        FScopeLock HoldStorage(&CareerStorageLock);
        Medic->SmallLeft=1;
        Life=10.f;
        if (!TestTrue(TEXT("Debit for interrupted publication"),Medic->UseKit(0,Life,100.f))) return false;
        TestEqual(TEXT("An eligible debit uses the pre-warmed worker"),MirrorWorker.InFlight,Warm);
        if (MirrorWorker.InFlight)
        {
            FCareerFileLock Exclusive(Med,true);
            auto* Replacement=LoadCareerCopy(MedJ);
            if (!TestTrue(TEXT("Committed image can be read before publication"),
                Exclusive.Acquired && Replacement && Replacement->Revision==6 && !Replacement->SmallLeft)) return false;
            ++Replacement->Credits;
            StagedReplacement=StoreCareerCopy(Replacement,MedJ);
            TestTrue(TEXT("Stage competing durable image"),StagedReplacement);
        }
    }
    DrainMirror();
    if (StagedReplacement)
    {
        auto* OldMirror=LoadCareerCopy(MedB);
        auto* RestoredKit=C::ReadSlot(Med);
        TestTrue(TEXT("Obsolete mirror cannot overwrite the previous generation or replace the new journal"),
            OldMirror && OldMirror->Revision==4 && RestoredKit->UsedBackup() && RestoredKit->Revision==6 &&
            RestoredKit->Credits==Medic->Credits+1 && !RestoredKit->SmallLeft);
        // Call only this subsystem's lifecycle hooks. Do not pause the game
        // or dispatch global platform events during an automation test.
        FScopeLock Gate(&PromotionGate);
        TestTrue(TEXT("Several saves and immediate reloads reuse one I/O thread"),
            MirrorWorker.Ready() && MirrorWorker.Starts==InitialStarts);
        TestTrue(TEXT("Repair superseded slot before testing background entry"),RestoredKit->RecordDeath(0));
        RestoredKit=C::ReadSlot(Med);
        RestoredKit->SmallLeft=3;
        Life=5.f;
        TestTrue(TEXT("Last debit before background schedules a mirror"),
            RestoredKit->UseKit(0,Life,100.f) && MirrorWorker.InFlight);
        SuspendMirror();
        TestTrue(TEXT("Suspension fences the final write and parks storage"),
            !MirrorWorker.Thread.IsJoinable() && !MirrorWorker.InFlight && SameImage(MedB,MedJ));
        Life=5.f;
        TestTrue(TEXT("Background debit and load use synchronous fallback"),
            RestoredKit->UseKit(0,Life,100.f) && SameImage(MedA,MedJ) && C::ReadSlot(Med)->SmallLeft==1 &&
            !MirrorWorker.Thread.IsJoinable() && !MirrorWorker.InFlight);
        ResumeMirror();
        ResumeMirror();
        Life=5.f;
        TestTrue(TEXT("Foreground reopens only one worker and preserves the debit chain"),
            MirrorWorker.Starts==InitialStarts+1 && MirrorWorker.Ready() &&
            RestoredKit->UseKit(0,Life,100.f) && MirrorWorker.InFlight &&
            C::ReadSlot(Med)->SmallLeft==0 && SameImage(MedB,MedJ) && !MirrorWorker.InFlight);
        RestoredKit->Observe(0,true);
        const int64 BeforeFlush=RestoredKit->Revision;
        SuspendMirror();
        TestTrue(TEXT("A background flush stores the sighting once despite a following EndPlay flush"),
            RestoredKit->FlushLog() && RestoredKit->FlushLog() && RestoredKit->Revision==BeforeFlush+1 &&
            C::ReadSlot(Med)->Sighting(0)==2 && SameImage(MedA,MedJ) && !MirrorWorker.InFlight);
        ResumeMirror();
        if (!HasAnyErrors())
            AddInfo(TEXT("FRONTIER_ASYNC_KIT PASS rollback=1 failure=1 crossload=1 race=1 worker_reuse=1 suspend=1"));
    }
    return !HasAnyErrors();
}
#endif
