#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

// Three independent launches of the cooked game. Never use the active career,
// a supplied save name, or a player save as the fault injection target.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRestartTest,"Frontier.Save.Restart",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierRestartTest::RunTest(const FString&)
{
    using namespace FrontierPersonalLoot;
    const TCHAR* Args=FCommandLine::Get();
    FString Id,Root,Phase,Fault;
    FGuid Run;
    if (!FParse::Value(Args,TEXT("FrontierRestartId="),Id))
    {
        AddInfo(TEXT("SKIPPED: Use Tools/CheckCareer.ps1 to create independent isolated processes."));
        return true;
    }
    if (!TestTrue(TEXT("Strict isolated process arguments"),!GIsEditor &&
        FParse::Param(Args,TEXT("FrontierVerify")) && Id.Len()==32 &&
        FGuid::ParseExact(Id,EGuidFormats::Digits,Run) && Run.IsValid() &&
        Run.ToString(EGuidFormats::Digits).Equals(Id,ESearchCase::CaseSensitive) &&
        FParse::Value(Args,TEXT("FrontierRestartStep="),Phase) &&
        (Phase==TEXT("1") || Phase==TEXT("2") || Phase==TEXT("3")) &&
        FParse::Value(Args,TEXT("FrontierRestartFault="),Fault) &&
        (Fault==TEXT("Primary") || Fault==TEXT("Journal")) &&
        FParse::Value(Args,TEXT("UserDir="),Root) && !FPaths::IsRelative(Root) &&
        FPaths::GetCleanFilename(FPaths::ConvertRelativePathToFull(Root))==Id &&
        FPaths::IsSamePath(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SaveGames")),
            FPaths::Combine(Root,TEXT("Saved"),TEXT("SaveGames"))))) return false;

    const FString Base=TEXT("QA6_")+Id;
    const FString A=Base+TEXT("_A"),B=Base+TEXT("_B"),Journal=Base+TEXT("_Journal");
    const auto Exists=[](const FString& Slot){ return UGameplayStatics::DoesSaveGameExist(Slot,0); };
    const int32 Step=FCString::Atoi(*Phase);
    if (!TestTrue(TEXT("Private generations match restart step"),
        Step==1 ? (!Exists(A) && !Exists(B) && !Exists(Journal)) : (Exists(A) && Exists(B) && Exists(Journal))))
        return false;
    const FGuid PvP(Run.A^1u,Run.B,Run.C,Run.D);
    const FGuid Next(Run.A^2u,Run.B,Run.C,Run.D);
    const TArray<int32> Kills={0,0,0};
    FExtraction Result;
    Result.Match=Id;
    Result.Role=5;
    Result.Map=1;
    Result.Players=3;
    Result.XP=130;
    Result.Credits=25;
    Result.Supplies=4;
    Result.Objectives=2;
    Result.Deaths=1;
    Result.bEligible=true;

    // Include random loot, equipment identity, wallet balances and per-class
    // progress. The runner compares the previous process's end with this start.
    const auto Snapshot=[](const UFrontierCareer& Save)
    {
        FString State=Save.OwnerId().ToString(EGuidFormats::Digits);
        auto Value=[&](int64 N){ State+=TEXT("|"); State+=LexToString(N); };
        Value(Save.CurrentRevision());
        Value(Save.GetCredits()); Value(Save.GetPremium()); Value(Save.GetFragments());
        for (int32 N:Save.GetMaterials()) Value(N);
        for (int32 N=0;N<3;++N) Value(Save.Kits(N));
        for (int32 N=0;N<6;++N)
        {
            Value(Save.OnShelf(N));
            const auto& T=Save.ForRole(N);
            Value(T.Level); Value(T.Experience); Value(T.Chests); Value(T.PvPChests);
            Value(T.Bosses); Value(T.Evacuations); Value(T.Objectives); Value(T.Deaths);
        }
        Value(Save.GetItems().Num());
        for (const auto& Item:Save.GetItems())
        {
            State+=TEXT("|")+Item.Id+TEXT("|")+Item.InstanceId;
            Value(Item.SourceMap); Value(Item.BonusSeed);
            Value(Item.Grade); Value(Item.Stars); Value(Item.RoleMask); Value(Item.SideMask);
            Value(Item.Rank); Value(Item.Fitting); Value(Item.Livery); Value(Item.bPending);
        }
        return State;
    };

    auto* Save=UFrontierCareer::ReadSlot(Base);
    if (!TestTrue(TEXT("Restart loads the correct revision"),
        Save && !Save->IsReadOnly() && Save->OwnerId().IsValid() &&
        Save->CurrentRevision()==(Step==1?0:Step+2) && Save->UsedBackup()==(Step==3))) return false;
    const auto Owner=Save->OwnerId();
    const uint32 Start=FCrc::StrCrc32(*Snapshot(*Save));
    float HP=10.f;
    if (Step==1)
    {
        Save->SmallLeft=Save->SmallRight=Save->LargeKits=3;
        if (!TestTrue(TEXT("Seed owned inventory and commit first dose"),
            Save->Store() && Save->SpendKit(Owner,Run,1,0,HP,100)==EClaim::Granted &&
            HP==60.f && Save->Kits(0)==2 && Save->Revision==2)) return false;
        TGuardValue<int32> BothGearTypes(FrontierPersonalLoot::ForcedGearMask,3);
        if (!TestTrue(TEXT("Commit one co-op and one exclusive PvP payout"),
            Save->Settle(Owner,Result,Kills)==EClaim::Granted &&
            Save->SettlePvP(Owner,PvP,5,0,true)==EClaim::Granted)) return false;
    }
    const auto& Track=Save->ForRole(5);
    int32 Materials=0;
    for (int32 N:Save->GetMaterials()) Materials+=N;
    if (!TestTrue(TEXT("Payout effects present once"),Track.Experience==30+PvPXP && Track.Level==2 &&
        Track.Chests==2 && Track.PvPChests==1 && Track.Evacuations==1 && Track.Bosses==1 &&
        Track.Deaths==1 && Track.Objectives==2 && Materials==8 && Save->GetFragments()==1 &&
        Save->GetCredits()>=125 && Save->GetCredits()<=1025 &&
        Save->GetItems().ContainsByPredicate([](const FFrontierItem& I){return I.Id.StartsWith(TEXT("PVP-"));})))
        return false;

    const FString Stable=Snapshot(*Save);
    HP=5;
    FExtraction ForeignResult=Result;
    ForeignResult.Match=Next.ToString(EGuidFormats::Digits);
    const FGuid Other(Owner.A^8u,Owner.B,Owner.C,Owner.D);
    for (const auto& Identity:{Other,FGuid()})
    {
        if (!TestTrue(TEXT("Reject unrelated and empty owner before mutating"),
            Save->Settle(Identity,ForeignResult,Kills)==EClaim::Failed &&
            Save->SettlePvP(Identity,Next,5,0,true)==EClaim::Failed &&
            Save->SpendKit(Identity,Next,Step==3?2:1,1,HP,100)==EClaim::Failed)) return false;
    }
    FExtraction Invalid=Result;
    Invalid.Match=FGuid().ToString(EGuidFormats::Digits);
    if (!TestTrue(TEXT("Empty mission keys cannot write"),
        Save->SpendKit(Owner,FGuid(),1,1,HP,100)==EClaim::Failed &&
        Save->Settle(Owner,Invalid,Kills)==EClaim::Failed &&
        Save->SettlePvP(Owner,FGuid(),5,0,true)==EClaim::Failed)) return false;
    if (!TestTrue(TEXT("Replayed messages never restore HP or repeat awards"),
        Save->SpendKit(Owner,Run,1,0,HP,100)==EClaim::AlreadyClaimed &&
        Save->Settle(Owner,Result,Kills)==EClaim::AlreadyClaimed &&
        Save->SettlePvP(Owner,PvP,5,0,true)==EClaim::AlreadyClaimed &&
        HP==5 && Snapshot(*Save)==Stable)) return false;
    if (Step==2)
    {
        const int32 Stock=Save->Kits(2);
        if (!TestTrue(TEXT("Next mission starts a distinct inventory sequence"),
            Save->SpendKit(Owner,Next,1,2,HP,100)==EClaim::Granted && HP==85 && Save->Kits(2)==Stock-1))
            return false;
    }
    if (Step==3)
    {
        const int32 Stock=Save->Kits(1);
        if (!TestTrue(TEXT("Latest operation survived damage and accepts a new operation"),
            Save->SpendKit(Owner,Next,1,2,HP,100)==EClaim::AlreadyClaimed && HP==5 &&
            Snapshot(*Save)==Stable && Save->SpendKit(Owner,Next,2,1,HP,100)==EClaim::Granted &&
            HP==55 && Save->Kits(1)==Stock-1)) return false;
    }
    const auto* Persisted=UFrontierCareer::ReadSlot(Base);
    if (!TestTrue(TEXT("Full inventory and identity survive the write"),
        Save->Revision==Step+3 && Persisted && !Persisted->IsReadOnly() &&
        Snapshot(*Save)==Snapshot(*Persisted))) return false;
    const uint32 End=FCrc::StrCrc32(*Snapshot(*Persisted));
    if (Step==2)
    {
        // Step 2 ended at odd revision 5, so A is the latest published
        // generation. Check both replicas and the fixture before tearing one.
        TArray<uint8> Published,Mirror;
        const auto* Before=UFrontierCareer::ReadSlot(Base);
        if (!TestTrue(TEXT("Only tear a committed test replica"),
            Before && Before->Revision==5 && !Before->UsedBackup() && !Before->IsReadOnly() &&
            Before->ForRole(5).Chests==2 &&
            UGameplayStatics::LoadDataFromSlot(Published,A,0) && Published.Num()>12 &&
            UGameplayStatics::LoadDataFromSlot(Mirror,Journal,0) && Published==Mirror)) return false;
        const FString Target=Fault==TEXT("Primary")?A:Journal;
        const TArray<uint8> Torn={1,2,3};
        if (!TestTrue(TEXT("Simulate truncated replica in QA slot only"),
            UGameplayStatics::SaveDataToSlot(Torn,Target,0))) return false;
    }
    if (Step==3)
    {
        for (const FString& Slot:{A,B,Journal})
            if (!TestTrue(TEXT("Clean only the generated QA slots"),
                UGameplayStatics::DeleteGameInSlot(Slot,0) && !Exists(Slot))) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_RESTART PASS step=%d fault=%s revision=%d start=%08X end=%08X"),
        Step,*Fault,Step+3,Start,End);
    return !HasAnyErrors();
}
#endif
