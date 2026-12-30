#include "FrontierDeferred.h"
#include "FrontierCareer.h"
#include "FrontierDebrief.h"
#include "FrontierEncounterRules.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace FrontierDeferred
{
namespace
{
    // Private requests live in each player's Saved directory. Only final
    // decisions are exchanged between local processes. File names never
    // contain nicknames, command-line identities or user-entered room names.
    constexpr uint32 Schema=0x46514401;
    constexpr int32 MaxKills=1024;
    enum class ERecord : uint8 { Departed=1, Present=2, Win=3, Loss=4 };
    using FrontierPersonalLoot::FExtraction;

    struct FPacket
    {
        FTicket Ticket;
        ERecord Kind=ERecord::Departed;
        int32 XP=0, Credits=0, Supplies=0, Objectives=0, Deaths=0, Variant=0;
        TArray<int32> Kills;
    };

    bool ValidTicket(const FTicket& T)
    {
        if (!T.Owner.IsValid() || !T.Run.IsValid() || T.Owner==T.Run ||
            T.Role<0 || T.Role>=FrontierStash::RoleCount) return false;
        if (T.PvP) return (T.Team==0 || T.Team==1) && FrontierPersonalLoot::ValidArena(T.Map,T.TeamSize);
        return FrontierMissions::Playable(T.Map) && T.Team==0 && T.TeamSize>=1 && T.TeamSize<=3;
    }

    bool Same(const FTicket& A,const FTicket& B)
    {
        return A.Owner==B.Owner && A.Run==B.Run && A.Role==B.Role && A.Map==B.Map &&
            A.TeamSize==B.TeamSize && A.Team==B.Team && A.PvP==B.PvP;
    }

    bool ValidPacket(const FPacket& P)
    {
        if (!ValidTicket(P.Ticket) || P.Kills.Num()>MaxKills || P.Deaths<0 || P.Deaths>3) return false;
        const bool Empty=!P.XP && !P.Credits && !P.Supplies && !P.Objectives && P.Kills.IsEmpty();
        if (P.Kind!=ERecord::Win)
            return (P.Kind==ERecord::Departed || P.Kind==ERecord::Present || P.Kind==ERecord::Loss) &&
                Empty && !P.Variant && !P.Deaths;
        if (P.Ticket.PvP) return Empty && FrontierPersonalLoot::IsPvPIndex(P.Variant);
        if (P.Variant || P.XP<0 || P.XP>100000 || P.Credits<0 || P.Credits>100000 ||
            P.Supplies<0 || P.Supplies>46 || P.Objectives<0 || P.Objectives>MaxKills) return false;
        for (int32 Id:P.Kills)
            if (!FrontierEncounters::IsDrop(Id)) return false;
        return true;
    }

    // Only fixed-width values and a bounded list. Never deserialize a string
    // or a UE container count supplied by a file. CRC detects torn writes.
    bool Transfer(FArchive& Ar,FPacket& P)
    {
        uint32 Magic=Schema;
        uint8 Type=uint8(P.Kind), Mode=uint8(P.Ticket.PvP);
        auto& T=P.Ticket;
        int32 N=P.Kills.Num();
        Ar << Magic << Type << T.Owner << T.Run << T.Map << T.Role << T.TeamSize << T.Team << Mode;
        Ar << P.XP << P.Credits << P.Supplies << P.Objectives << P.Deaths << P.Variant << N;
        if (Ar.IsError() || Magic!=Schema || Mode>1 || N<0 || N>MaxKills) return false;
        P.Kind=ERecord(Type);
        T.PvP=Mode==1;
        if (Ar.IsLoading()) P.Kills.SetNum(N);
        for (int32& Id:P.Kills) Ar << Id;
        return !Ar.IsError() && ValidPacket(P);
    }

    IPlatformFile& Disk() { return IPlatformFile::GetPlatformPhysical(); }
    FString Key(const FGuid& Guid) { return Guid.ToString(EGuidFormats::Digits); }

    bool Direct(const FString& Path)
    {
        return Disk().IsSymlink(*Path)!=ESymlinkResult::Symlink;
    }

    bool InSaved(FString& Root)
    {
        FPaths::NormalizeDirectoryName(Root);
        if (Root.IsEmpty() || Root.StartsWith(TEXT("//")) || Root.Contains(TEXT("/../")) ||
            Root.Contains(TEXT("/./")) || Root.Contains(TEXT("//")) || FPaths::IsRelative(Root) ||
            !Root.Contains(TEXT("/Saved/")) || !FPaths::ValidatePath(Root)) return false;
#if PLATFORM_WINDOWS
        if (Root.Len()<4 || Root[1]!=TEXT(':') || Root[2]!=TEXT('/') || !FChar::IsAlpha(Root[0])) return false;
#endif
        for (FString Part=Root;Part.Len()>3;Part=FPaths::GetPath(Part))
            if (!Direct(Part) || Part.EndsWith(TEXT(".")) || Part.EndsWith(TEXT(" "))) return false;
        return true;
    }

    FString Folder(const FGuid& Owner,bool Results)
    {
        if (!Owner.IsValid()) return {};
        FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            (Results?TEXT("FrontierDeferred"):TEXT("FrontierClaims")));
#if !UE_BUILD_SHIPPING
        FString Override;
        if (Results && FParse::Value(FCommandLine::Get(),TEXT("FrontierMailbox="),Override))
        {
            FPaths::NormalizeDirectoryName(Override);
            if (FPaths::GetCleanFilename(Override)!=TEXT("FrontierDeferred")) return {};
            Root=Override;
        }
#endif
        Root/=Key(Owner);
        if (!InSaved(Root)) return {};
        return Root;
    }

    FString File(const FTicket& T,bool Results)
    {
        const FString Directory=Folder(T.Owner,Results);
        if (Directory.IsEmpty()) return {};
        return Directory/(Key(T.Run)+(Results?TEXT(".outcome"):TEXT(".claim")));
    }

    bool ReadPacket(const FString& Path,FPacket& Out)
    {
        if (Path.IsEmpty() || !Direct(Path)) return false;
        TUniquePtr<IFileHandle> Handle(Disk().OpenRead(*Path));
        if (!Handle) return false;
        const int64 Count=Handle->Size();
        if (Count<86 || Count>86+4*MaxKills) return false;
        TArray<uint8> Bytes;
        Bytes.SetNumUninitialized(int32(Count));
        if (!Handle->Read(Bytes.GetData(),Count) || Handle->Tell()!=Count) return false;
        const int32 Size=Bytes.Num()-4;
        uint32 Expected=0;
        FMemory::Memcpy(&Expected,Bytes.GetData()+Size,4);
        if (FCrc::MemCrc32(Bytes.GetData(),Size)!=Expected) return false;
        FMemoryReader Ar(Bytes);
        return Transfer(Ar,Out) && Ar.Tell()==Size;
    }

    bool SaveOnce(const FString& Path,FPacket P)
    {
        if (Path.IsEmpty() || !ValidPacket(P) || !Direct(Path)) return false;
        TArray<uint8> Bytes;
        FMemoryWriter Ar(Bytes);
        if (!Transfer(Ar,P)) return false;
        uint32 CRC=FCrc::MemCrc32(Bytes.GetData(),Bytes.Num());
        Ar << CRC;
        if (Ar.IsError()) return false;
        const FString Directory=FPaths::GetPath(Path);
        if (!Disk().FileExists(*Path))
        {
            if (!Disk().CreateDirectoryTree(*Directory) || !Direct(Directory)) return false;
            const FString Temp=Directory/(Key(FGuid::NewGuid())+TEXT(".tmp"));
            if (Disk().FileExists(*Temp) || !Direct(Temp)) return false;
            TUniquePtr<IFileHandle> Writer(Disk().OpenWrite(*Temp));
            if (!Writer) return false;
            const bool Saved=Writer->Write(Bytes.GetData(),Bytes.Num()) && Writer->Flush(true);
            Writer.Reset();
            // The final name is visible only after flushing a complete record.
            // Conflicting re-deliveries may never replace an existing outcome.
            if (!Saved || !Disk().MoveFile(*Path,*Temp)) Disk().DeleteFile(*Temp);
        }
        FPacket Seen;
        return ReadPacket(Path,Seen) && Same(Seen.Ticket,P.Ticket) && Seen.Kind==P.Kind &&
            Seen.XP==P.XP && Seen.Credits==P.Credits && Seen.Supplies==P.Supplies &&
            Seen.Objectives==P.Objectives && Seen.Deaths==P.Deaths && Seen.Variant==P.Variant &&
            Seen.Kills==P.Kills;
    }

    bool MatchResult(const FTicket& T,FPacket& P)
    {
        return ReadPacket(File(T,true),P) && Same(T,P.Ticket) &&
            (P.Kind==ERecord::Win || P.Kind==ERecord::Loss);
    }
}

bool Bind(UFrontierCareer& Career)
{
    return !Career.IsTransientCareer() && Career.OwnerId().IsValid() && Career.EnsureSavedOwner();
}

bool Pending(const FTicket& Ticket)
{
    FPacket P;
    return ValidTicket(Ticket) && ReadPacket(File(Ticket,false),P) &&
        (P.Kind==ERecord::Departed || P.Kind==ERecord::Present) && Same(Ticket,P.Ticket);
}

bool Queue(UFrontierCareer& Career,const FTicket& Ticket,int32 BasicLivesLeft)
{
    if (BasicLivesLeft!=0 || !ValidTicket(Ticket) || Career.OwnerId()!=Ticket.Owner ||
        File(Ticket,true).IsEmpty() || !Bind(Career)) return false;
    FPacket P;
    P.Ticket=Ticket;
    return SaveOnce(File(Ticket,false),P);
}

bool QueueFinished(UFrontierCareer& Career,const FTicket& Ticket)
{
    FPacket Outcome;
    if (!ValidTicket(Ticket) || Career.OwnerId()!=Ticket.Owner || !MatchResult(Ticket,Outcome) ||
        !Bind(Career)) return false;
    if (Pending(Ticket)) return true;
    FPacket P;
    P.Ticket=Ticket;
    P.Kind=ERecord::Present;
    return SaveOnce(File(Ticket,false),P);
}

bool Publish(const FTicket& Ticket,bool Won,const FExtraction& Result,const TArray<int32>& Defeated,int32 Variant)
{
    if (!ValidTicket(Ticket)) return false;
    FPacket P;
    P.Ticket=Ticket;
    P.Kind=Won?ERecord::Win:ERecord::Loss;
    if (Won)
    {
        FGuid Run;
        if ((!Result.Match.IsEmpty() && (!FGuid::Parse(Result.Match,Run) || Run!=Ticket.Run)) ||
            (Result.Role!=INDEX_NONE && Result.Role!=Ticket.Role) ||
            (Result.Map && Result.Map!=Ticket.Map) ||
            (Result.Players && Result.Players!=Ticket.TeamSize) || Defeated.Num()>MaxKills) return false;
        P.Deaths=Result.Deaths;
        if (Ticket.PvP) P.Variant=Variant;
        else
        {
            if (!Result.bEligible) return false;
            P.XP=Result.XP;
            P.Credits=Result.Credits;
            P.Supplies=Result.Supplies;
            P.Objectives=Result.Objectives;
            P.Kills=Defeated;
        }
    }
    return SaveOnce(File(Ticket,true),P);
}

FReport Collect(UFrontierCareer& Career,const FTicket* Visible,FFrontierDebrief* Result)
{
    FReport Report;
    if (Result) *Result=FFrontierDebrief{};
    if (Career.IsTransientCareer() || !Career.HasSavedOwner()) return Report;
    const auto Owner=Career.OwnerId();
    const FString Root=Folder(Owner,false);
    if (Root.IsEmpty() || Career.IsReadOnly()) { ++Report.Failed; return Report; }
    if (!Disk().DirectoryExists(*Root)) return Report;
    TArray<FString> Requests;
    Disk().FindFiles(Requests,*Root,TEXT(".claim"));
    struct FReady
    {
        FDateTime Finished;
        FString Request;
        FPacket Result;
    };
    TArray<FReady> Ready;
    for (const auto& Entry:Requests)
    {
        FPacket Request;
        const auto& T=Request.Ticket;
        if (!ReadPacket(Entry,Request) || T.Owner!=Owner || !FPaths::IsSamePath(Entry,File(T,false)) ||
            (Request.Kind!=ERecord::Departed && Request.Kind!=ERecord::Present))
        {
            ++Report.Failed;
            continue;
        }
        const FString Decision=File(T,true);
        if (Decision.IsEmpty()) { ++Report.Failed; continue; }
        if (!Disk().FileExists(*Decision)) { ++Report.Waiting; continue; }
        FPacket P;
        if (!MatchResult(T,P) || (P.Kind==ERecord::Win &&
            Request.Kind==ERecord::Departed && P.Deaths!=3))
        {
            ++Report.Failed;
            continue;
        }
        Ready.Add(FReady{Disk().GetTimeStamp(*Decision),Entry,MoveTemp(P)});
    }

    // A player can complete another match while the original team is alive.
    // The first completed run defines the replay reward for its mode and map.
    Ready.Sort([](const FReady& A,const FReady& B)
    {
        return A.Finished==B.Finished ? A.Request<B.Request : A.Finished<B.Finished;
    });
    using FrontierPersonalLoot::EClaim;
    for (const FReady& Row:Ready)
    {
        const auto& P=Row.Result;
        const auto& T=P.Ticket;
        if (P.Kind==ERecord::Loss) ++Report.Lost;
        else
        {
            FExtraction R;
            R.Match=Key(T.Run);
            R.Role=T.Role;
            R.Map=T.Map;
            R.Players=T.TeamSize;
            R.bEligible=true;
            R.XP=P.XP;
            R.Credits=P.Credits;
            R.Supplies=P.Supplies;
            R.Objectives=P.Objectives;
            R.Deaths=P.Deaths;
            const int32 First=Career.GetItems().Num();
            const auto State=T.PvP?
                Career.SettlePvPMap(Owner,T.Run,T.Role,P.Variant,true,T.Map,T.TeamSize):
                Career.Settle(Owner,R,P.Kills);
            // A single delivery batch may contain several results for the same
            // map and class. Bind only the new items from the visible match.
            if (Visible && Result && Same(*Visible,T))
            {
                Result->Claim=State;
                if (State==EClaim::Granted)
                {
                    Result->BindLoot(Career,T.Role,First);
                    Result->Recycled=Career.LastRecycled();
                }
            }
            if (State==EClaim::Granted) ++Report.Granted;
            else if (State==EClaim::AlreadyClaimed) ++Report.Already;
            else { ++Report.Failed; break; }
        }
        // A crash before this acknowledgement merely replays an existing
        // receipt. An unsuccessful save keeps the request for the next read.
        if (!Disk().DeleteFile(*Row.Request)) ++Report.Failed;
    }
    return Report;
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierDeferredTest,"Frontier.Data.DeferredPayout",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierDeferredTest::RunTest(const FString&)
{
    using namespace FrontierDeferred;
    using C=UFrontierCareer;
    const FString Base=FString(TEXT("FrontierDeferredQA_"))+Key(FGuid::NewGuid());
    const TArray<FString> Slots={Base+TEXT("_A"),Base+TEXT("_B"),Base+TEXT("_Journal")};
    for (const auto& Slot:Slots)
        if (UGameplayStatics::DoesSaveGameExist(Slot,0)) return false;
    auto* Pilot=C::ReadSlot(Base);
    const FGuid Owner=Pilot->OwnerId();
    const FTicket A{Owner,FGuid::NewGuid(),1,1,3,0,false};
    const FTicket B{Owner,FGuid::NewGuid(),1,1,2,0,false};
    const FTicket Lost{Owner,FGuid::NewGuid(),2,1,3,0,false};
    const FTicket P1{Owner,FGuid::NewGuid(),16,3,1,1,true};
    const FTicket P3{Owner,FGuid::NewGuid(),2,4,3,1,true};
    const FTicket P5{Owner,FGuid::NewGuid(),30,5,5,0,true};
    const FTicket Damaged{Owner,FGuid::NewGuid(),3,0,3,0,false};
    const FTicket Mismatch{Owner,FGuid::NewGuid(),4,0,3,0,false};
    const FTicket EarlyPvP{Owner,FGuid::NewGuid(),5,0,5,0,true};
    const TArray<FTicket> Fixtures={A,B,Lost,P1,P3,P5,Damaged,Mismatch,EarlyPvP};
    for (bool Final:{false,true})
    {
        const auto Dir=Folder(Owner,Final);
        if (!TestTrue(TEXT("Isolated profile and mailbox"),!Dir.IsEmpty() && !Disk().DirectoryExists(*Dir))) return false;
    }
    ON_SCOPE_EXIT
    {
        for (bool Final:{false,true})
        {
            for (const auto& T:Fixtures)
            {
                const auto Path=File(T,Final);
                if (!Path.IsEmpty() && Disk().FileExists(*Path))
                    TestTrue(TEXT("Remove test packet"),Disk().DeleteFile(*Path));
            }
            const auto Dir=Folder(Owner,Final);
            if (!Dir.IsEmpty() && Disk().DirectoryExists(*Dir))
                TestTrue(TEXT("Remove empty test folder"),Disk().DeleteDirectory(*Dir));
        }
        for (const auto& Slot:Slots)
            if (UGameplayStatics::DoesSaveGameExist(Slot,0))
                TestTrue(TEXT("Remove test generation"),UGameplayStatics::DeleteGameInSlot(Slot,0));
    };

    FString Unsafe=Folder(Owner,true)/TEXT("../other");
    TestFalse(TEXT("Reject directory traversal"),InSaved(Unsafe));
    TestFalse(TEXT("Simulations never issue real tickets"),Bind(*C::NewSimulatedProfile()));
    for (int32 Lives:{-1,1,2,3})
        TestFalse(TEXT("Only zero basic lives permits an early exit claim"),Queue(*Pilot,A,Lives));
    FTicket Wrong=A;
    Wrong.Owner=FGuid::NewGuid();
    TestFalse(TEXT("Cannot queue for a different profile"),Queue(*Pilot,Wrong,0));
    Wrong=A;
    Wrong.Map=16;
    TestFalse(TEXT("No retired maps"),Queue(*Pilot,Wrong,0));
    Wrong.Map=FrontierMissions::Last+1;
    TestFalse(TEXT("Unknown maps are also rejected"),Queue(*Pilot,Wrong,0));
    Wrong=P3;
    Wrong.Map=31;
    TestFalse(TEXT("Unknown PvP arena"),Publish(Wrong,true));
    Wrong=P3;
    Wrong.TeamSize=4;
    TestFalse(TEXT("Only supported teams"),Publish(Wrong,true));
    TestFalse(TEXT("A present player cannot queue before the result"),QueueFinished(*Pilot,A));
    TestFalse(TEXT("Rejected requests leave a new profile untouched"),Pilot->HasSavedOwner());

    if (!TestTrue(TEXT("Persist the first owner and queue a single request"),
        Queue(*Pilot,A,0) && Queue(*Pilot,A,0) && Pending(A))) return false;
    Wrong=A;
    ++Wrong.Role;
    TestFalse(TEXT("Same run cannot bind another class"),Queue(*Pilot,Wrong,0));
    Pilot=C::ReadSlot(Base);
    TestTrue(TEXT("Restart while teammates are fighting"),Pilot->OwnerId()==Owner &&
        Collect(*Pilot).Waiting==1 && !Pilot->ForRole(A.Role).Chests);
    FrontierPersonalLoot::FExtraction R;
    R.XP=35;
    R.Credits=25;
    R.Supplies=2;
    R.Objectives=1;
    R.Deaths=1;
    const TArray<int32> Kills={0,0};
    TestFalse(TEXT("Ineligible player cannot receive extraction"),Publish(B,true,R,Kills));
    R.bEligible=true;
    R.Match=Key(A.Run);
    TestFalse(TEXT("Reject a result from another run"),Publish(B,true,R,Kills));
    R.Match.Reset();
    TestFalse(TEXT("Invalid encounter ID"),Publish(B,true,R,{26}));
    TestTrue(TEXT("New mission can finish first, even on the same map"),
        Publish(B,true,R,Kills) && Publish(B,true,R,Kills) && QueueFinished(*Pilot,B));
    TestFalse(TEXT("A different outcome cannot replace the original"),Publish(B,false));
    TestTrue(TEXT("A lost instance has a real final outcome"),Queue(*Pilot,Lost,0) && Publish(Lost,false));
    const auto First=Collect(*Pilot);
    TestTrue(TEXT("Only completed win paid, actual deaths, no chest for loss"),
        First.Granted==1 && First.Lost==1 && First.Waiting==1 && !First.Failed &&
        !Pending(B) && !Pending(Lost) && Pilot->ForRole(A.Role).Chests==1 && Pilot->ForRole(A.Role).Deaths==1);

    auto* Stale=C::ReadSlot(Base);
    TestTrue(TEXT("Another career write succeeds"),Pilot->RecordObjective(0));
    R.Deaths=3;
    R.XP=70;
    TestTrue(TEXT("Team completes the original mission after its owner left"),Publish(A,true,R,Kills));
    TestTrue(TEXT("A stale writer cannot consume the ticket"),Collect(*Stale).Failed==1 && Pending(A));
    Pilot=C::ReadSlot(Base);
    const auto Second=Collect(*Pilot);
    const auto* Reward=Pilot->MapReward(A.Map,false);
    TestTrue(TEXT("Fresh owner receives one repeat chest and actual deaths"),
        Second.Granted==1 && !Second.Failed && !Pending(A) && Reward && Reward->XP==35 &&
        Pilot->ForRole(A.Role).Chests==2 && Pilot->ForRole(A.Role).Deaths==4);
    Pilot=C::ReadSlot(Base);
    const int64 Before=Pilot->CurrentRevision();
    TestTrue(TEXT("Lost acknowledgement after commit cannot pay twice"),Queue(*Pilot,A,0) &&
        Collect(*Pilot).Already==1 && Pilot->CurrentRevision()==Before && !Pending(A));
    TestFalse(TEXT("No unknown PvP variant"),Publish(P3,true,{},{},FrontierPersonalLoot::PvPCount));
    FrontierPersonalLoot::FExtraction PvpResult;
    PvpResult.Deaths=3;
    TestTrue(TEXT("1v1, 3v3 and 5v5 have independent pending receipts"),
        Publish(P1,true,PvpResult,{},2) && QueueFinished(*Pilot,P1) &&
        Queue(*Pilot,P3,0) && Queue(*Pilot,P5,0) &&
        Publish(P3,true,PvpResult,{},0) && Publish(P5,true,PvpResult,{},5));
    Pilot=C::ReadSlot(Base);
    FFrontierDebrief Opened;
    TGuardValue<int32> BothDrops(FrontierPersonalLoot::ForcedGearMask,3);
    TestTrue(TEXT("All three formats settle after reloading the correct profile"),Collect(*Pilot,&P1,&Opened).Granted==3 &&
        Pilot->ArenaReward(16,1) && Pilot->ArenaReward(16,1)->PvPVariant==2 &&
        Pilot->ArenaReward(30,5) && Pilot->ArenaReward(30,5)->PvPVariant==5 &&
        !Pilot->ArenaReward(30,5,true) && Pilot->ForRole(P1.Role).PvPChests==1 &&
        Pilot->ForRole(P3.Role).PvPChests==1 && Pilot->ForRole(P5.Role).PvPChests==1);
    TestTrue(TEXT("Only the selected paid PvP receipt exposes its two serials"),
        Opened.Gear.Num()==2 && Opened.Gear[0].Id==FrontierPersonalLoot::PvPId(2,FrontierStash::ArmorWeights[P1.Role]) &&
        Opened.Gear[1].FitsClass(P1.Role) && !Opened.Equip(*Pilot,P3.Role,0) &&
        Opened.Equip(*Pilot,P1.Role,0) && Opened.Equip(*Pilot,P1.Role,1));
    Pilot=C::ReadSlot(Base);
    TestTrue(TEXT("Both equipped serials survive travel and a repeated tap cannot remove armour"),
        Opened.Gear.Num()==2 && Opened.Offer(*Pilot,P1.Role,0).State==FFrontierDebrief::EFit::Worn &&
        Opened.Offer(*Pilot,P1.Role,1).State==FFrontierDebrief::EFit::Worn && !Opened.Equip(*Pilot,P1.Role,0));
    TestTrue(TEXT("No outstanding good tickets"),!Collect(*Pilot).Waiting);

    R.Deaths=2;
    TestTrue(TEXT("Unconfirmed third death"),Queue(*Pilot,Mismatch,0) && Publish(Mismatch,true,R,Kills));
    PvpResult.Deaths=2;
    TestTrue(TEXT("Unconfirmed third PvP death"),Queue(*Pilot,EarlyPvP,0) && Publish(EarlyPvP,true,PvpResult));
    TestTrue(TEXT("Set up truncated result"),Queue(*Pilot,Damaged,0));
    const auto BadPath=File(Damaged,true);
    TUniquePtr<IFileHandle> Bad(Disk().OpenWrite(*BadPath));
    const uint8 Marker=0;
    if (!TestTrue(TEXT("Write partial test result"),Bad && Bad->Write(&Marker,1))) return false;
    Bad.Reset();
    const auto Rejected=Collect(*Pilot);
    TestTrue(TEXT("Corrupt or inconsistent outcomes cannot grant or purge rewards"),
        Rejected.Failed==3 && !Rejected.Granted && Pending(Damaged) && Pending(Mismatch) && Pending(EarlyPvP));
    return !HasAnyErrors();
}
#endif
