#include "FrontierCareer.h"
#include "FrontierBaseRules.h"
#include "FrontierUnity.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/DateTime.h"
#include "HAL/PlatformTime.h"

FrontierBase::FState UFrontierCareer::GetColony() const
{
    FrontierBase::FState Result;
    Result.Credits=Credits;
    Result.Wins=RaidWins;
    if (SiteLevels.Num()==6) for (int32 I=0;I<6;++I) Result.Levels[I]=SiteLevels[I];
    static_assert(UE_ARRAY_COUNT(Result.Research)==ClassCount);
    if (Studies.Num()==ClassCount) for (int32 I=0;I<ClassCount;++I) Result.Research[I]=Studies[I];
    if (Materials.Num()==6) for (int32 I=0;I<6;++I) Result.Stock[I]=Materials[I];
    Result.Site=WorkSite;
    Result.DueUtc=WorkDueUtc;
    if (WorkSite!=INDEX_NONE) Result.ReadClock(FDateTime::UtcNow().ToUnixTimestamp());
    return Result;
}

bool UFrontierCareer::PrepareBase()
{
    // Never repair a malformation by deleting a valid queue. Generations
    // without an epoch predate paid jobs. Do not write to disk during load.
    if (!ValidBase()) return false;
    if (!SiteEpoch)
    {
        if (WorkSite!=INDEX_NONE) return false;
        if (!SiteLevels.IsEmpty()) SiteLevels.Init(0,6);
        SiteEpoch=1;
    }
    if (WorkSite!=INDEX_NONE)
    {
        auto State=GetColony();
        if (FrontierBase::Complete(State,FDateTime::UtcNow().ToUnixTimestamp()))
        {
            SiteLevels[WorkSite]=State.Levels[WorkSite];
            WorkSite=INDEX_NONE;
            WorkDueUtc=0;
        }
    }
    return true;
}

bool UFrontierCareer::ValidBase() const
{
    const bool bLegacy=SiteLevels.IsEmpty() && Studies.IsEmpty() && !RaidWins && WorkSite==INDEX_NONE;
    return (SiteEpoch==0 || SiteEpoch==1) &&
        (bLegacy || (SiteLevels.Num()==6 && Studies.Num()==ClassCount)) && GetColony().Valid();
}

bool UFrontierCareer::CommitBase(const FrontierBase::FState& State)
{
    if (bReadOnly || Materials.Num()!=6 || !ValidBase() || !State.Valid()) return false;
    const auto OldSites=SiteLevels, OldStudies=Studies, OldStock=Materials;
    const int32 OldCredits=Credits, OldWins=RaidWins;
    const int32 OldWorkSite=WorkSite;
    const int64 OldWorkDueUtc=WorkDueUtc;
    WorkSite=State.Site;
    WorkDueUtc=State.DueUtc;
    SiteLevels.Reset();
    SiteLevels.Append(State.Levels,6);
    Studies.Reset();
    Studies.Append(State.Research,ClassCount);
    Materials.Reset();
    Materials.Append(State.Stock,6);
    Credits=State.Credits;
    RaidWins=State.Wins;
    if (Store()) return true;
    SiteLevels=OldSites;
    Studies=OldStudies;
    Materials=OldStock;
    Credits=OldCredits;
    RaidWins=OldWins;
    WorkSite=OldWorkSite;
    WorkDueUtc=OldWorkDueUtc;
    return false;
}

bool UFrontierCareer::DevelopBase(int32 Site,int32 Expected)
{
    auto State=GetColony();
    return FrontierBase::Build(State,Site,Expected,FDateTime::UtcNow().ToUnixTimestamp()) && CommitBase(State);
}

bool UFrontierCareer::AdvanceConstruction()
{
    if (WorkSite==INDEX_NONE || bReadOnly || FPlatformTime::Seconds()<RetryConstructionAt) return false;
    const int64 Now=FDateTime::UtcNow().ToUnixTimestamp();
    if (Now<WorkDueUtc) return false;
    auto State=GetColony();
    if (FrontierBase::Complete(State,Now) && CommitBase(State)) return true;
    // I/O failures must leave the prepaid order intact. Never hammer storage
    // or re-debit the account from the render loop.
    RetryConstructionAt=FPlatformTime::Seconds()+5.;
    return false;
}

bool UFrontierCareer::ResearchBase(int32 Role,int32 Slot,int32 Expected)
{
    auto State=GetColony();
    return Tracks.IsValidIndex(Role) && FrontierBase::Study(State,Role,Slot,Expected,Tracks[Role].Talents) &&
        CommitBase(State);
}

bool UFrontierCareer::FinishRaid(const FrontierBase::FRaid& Raid)
{
    auto State=GetColony();
    return Raid.Settle(State) && CommitBase(State);
}

// Called on a draft during import, or once for an older UE career with a Unity snapshot.
// Leave an already parsed settlement untouched on malformed input.
bool UFrontierCareer::RestoreBase(const FString& Body)
{
    TSharedPtr<FJsonObject> Root;
    const TSharedPtr<FJsonObject> *CareerData=nullptr,*StockData=nullptr,*Settlement=nullptr;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body),Root) || !Root ||
        !Root->TryGetObjectField(TEXT("career"),CareerData) || !CareerData || !CareerData->IsValid() ||
        !(*CareerData)->TryGetObjectField(TEXT("stock"),StockData) || !StockData || !StockData->IsValid()) return false;
    FrontierBase::FState Parsed;
    const auto Field=(*StockData)->TryGetField(TEXT("settlement"));
    if (Field && !Field->IsNull())
    {
        if (!Field->TryGetObject(Settlement) || !Settlement || !Settlement->IsValid()) return false;
        auto Integer=[](const TSharedPtr<FJsonValue>& Value,int32& Result)
        {
            double Number=0;
            if (!Value || Value->Type!=EJson::Number || !Value->TryGetNumber(Number) ||
                !FMath::IsFinite(Number) || Number<0 || Number>MAX_int32 ||
                Number!=static_cast<int32>(Number)) return false;
            Result=static_cast<int32>(Number);
            return true;
        };
        auto Row=[&](const TCHAR* Key,int32* Output,int32 Count)
        {
            const auto Array=(*Settlement)->TryGetField(Key);
            if (!Array || Array->IsNull()) return true;
            const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;
            if (!Array->TryGetArray(Values) || !Values) return false;
            for (int32 I=0;I<Count && I<Values->Num();++I)
                if (!Integer((*Values)[I],Output[I])) return false;
            return true;
        };
        if (!Row(TEXT("levels"),Parsed.Levels,6) ||
            !Row(TEXT("research"),Parsed.Research,FrontierUnity::ExportClassCount)) return false;
        const auto Wins=(*Settlement)->TryGetField(TEXT("raidWins"));
        if (Wins && !Integer(Wins,Parsed.Wins)) return false;
        Parsed.Levels[0]=FMath::Clamp(Parsed.Levels[0],1,20);
        for (int32 I=1;I<6;++I) Parsed.Levels[I]=FMath::Min(Parsed.Levels[I],Parsed.Levels[0]);
        for (int& Mask:Parsed.Research) Mask=Parsed.Sanitize(Mask);
    }
    SiteLevels.Reset();
    SiteLevels.Append(Parsed.Levels,6);
    Studies.Reset();
    Studies.Append(Parsed.Research,ClassCount);
    RaidWins=Parsed.Wins;
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierSettlementTest, "Frontier.Data.Settlement",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierSettlementTest::RunTest(const FString& Parameters)
{
    // Memory only. This test never assigns a physical save slot or writes user data.
    UFrontierCareer* Draft=NewObject<UFrontierCareer>();
    TestTrue(TEXT("No settlement in older careers"),Draft->ValidBase() && Draft->GetColony().Levels[0]==0);
    TestTrue(TEXT("No settlement in earlier Unity exports"),
        Draft->RestoreBase(TEXT(R"({"career":{"stock":{}}})")) && Draft->GetColony().Levels[0]==0);
    TestTrue(TEXT("Old short arrays and inconsistent ranks are normalized"),
        Draft->RestoreBase(TEXT(R"({"career":{"stock":{"settlement":{"levels":[5,8,2,1,1],"research":[4095]}}}})")) &&
        Draft->GetColony().Levels[1]==5 && Draft->GetColony().Levels[5]==0 &&
        Draft->GetColony().Research[0]==65 && Draft->GetColony().Research[4]==0);
    TestTrue(TEXT("Restore complete settlement"),
        Draft->RestoreBase(TEXT(R"({"career":{"stock":{"settlement":{"levels":[20,17,13,9,20,12],"research":[63,4032,1,64,4095],"raidWins":7}}}})")) &&
        Draft->ValidBase() && Draft->GetColony().Research[4]==4095 && Draft->GetColony().Research[5]==0);
    TestTrue(TEXT("Bad input cannot reset existing progression"),
        !Draft->RestoreBase(TEXT(R"({"career":{"stock":{"settlement":{"levels":[2.5]}}}})")) &&
        !Draft->RestoreBase(TEXT(R"({"career":{"stock":{"settlement":{"research":"invalid"}}}})")) &&
        !Draft->RestoreBase(TEXT(R"({"career":{"stock":{"settlement":{"raidWins":-1}}}})")) &&
        Draft->GetColony().Wins==7 && Draft->GetColony().Levels[5]==12);
    TArray<uint8> Bytes;
    TestTrue(TEXT("Serialized in career"),UGameplayStatics::SaveGameToMemory(Draft,Bytes));
    if (Bytes.IsEmpty()) return false;
    auto* Reloaded=Cast<UFrontierCareer>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Load career in memory"),Reloaded)) return false;
    const auto Before=Draft->GetColony(), After=Reloaded->GetColony();
    TestEqual(TEXT("Raid receipt"),After.Wins,Before.Wins);
    for (int32 I=0;I<6;++I) TestEqual(TEXT("Facility level"),After.Levels[I],Before.Levels[I]);
    for (int32 I=0;I<UE_ARRAY_COUNT(After.Research);++I) TestEqual(TEXT("Class studies"),After.Research[I],Before.Research[I]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierReconstructionTest, "Frontier.Data.Reconstruction",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierReconstructionTest::RunTest(const FString& Parameters)
{
    // Use the real career serializer, with no files and no control of the device clock.
    auto* Pilot=UFrontierCareer::NewSimulatedProfile();
    const FString VolatileSlot=Pilot->SlotBase;
    auto Reload=[&](UFrontierCareer* Source)->UFrontierCareer*
    {
        TArray<uint8> Bytes;
        if (!UGameplayStatics::SaveGameToMemory(Source,Bytes)) return nullptr;
        auto* Loaded=Cast<UFrontierCareer>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if (!Loaded || !Loaded->PrepareStash() || !Loaded->Valid()) return nullptr;
        Loaded->SlotBase=VolatileSlot;
        return Loaded;
    };
    if (!TestTrue(TEXT("Empty handout requires neither credits nor materials"),
        Pilot->IsTransientCareer() && Pilot->GetColony().Levels[0]==0 && !Pilot->DevelopBase(1,0) &&
        Pilot->DevelopBase(0,0) && !Pilot->AdvanceConstruction() && Pilot->GetColony().Levels[0]==0))
        return false;
    Pilot=UFrontierCareer::NewSimulatedProfile();
    Pilot->Version=7;
    Pilot->SiteEpoch=0;
    Pilot->SiteLevels.Init(20,6);
    Pilot->Studies={65,0,0,0,0,0};
    Pilot->RaidWins=7;
    Pilot->Revision=8;
    Pilot->Materials.Init(5000,6);
    Pilot->Credits=10000;
    Pilot->Tracks[0].Experience=48;
    const FString Serial=Pilot->Items[0].InstanceId;
    auto* Legacy=Reload(Pilot);
    if (!TestNotNull(TEXT("Load v7 saved game"),Legacy)) return false;
    const auto Ruins=Legacy->GetColony();
    for (int32 Level:Ruins.Levels) TestEqual(TEXT("All facilities in ruins"),Level,0);
    TestTrue(TEXT("Legacy receipts, items, XP and research remain, bonuses require a lab"),
        Legacy->SiteEpoch==1 && Ruins.Wins==7 && Ruins.Research[0]==65 && !Ruins.Sanitize(65) &&
        Legacy->Revision==8 && Legacy->Items.Num()==6 && Legacy->Items[0].InstanceId==Serial &&
        Legacy->Tracks[0].Experience==48 && Legacy->Materials==Pilot->Materials && Ruins.Credits==10000);
    Pilot->Version=UFrontierCareer::CurrentVersion;
    TestTrue(TEXT("An untagged old save also migrates"),
        Pilot->PrepareStash() && Pilot->SiteEpoch==1 && Pilot->GetColony().Levels[0]==0);
    if (!TestTrue(TEXT("Start free HQ and reject duplicate"),Legacy->DevelopBase(0,0) &&
        !Legacy->DevelopBase(0,0) && !Legacy->DevelopBase(1,0))) return false;
    Legacy->WorkDueUtc=FDateTime::UtcNow().ToUnixTimestamp()-1;
    if (!TestTrue(TEXT("Finish on the next tick only once"),
        Legacy->AdvanceConstruction() && !Legacy->AdvanceConstruction() &&
        Legacy->GetColony().Levels[0]==1 && !Legacy->DevelopBase(0,0))) return false;
    Legacy->SlotBase.Reset();
    TestTrue(TEXT("Write failure rolls back the full bill and order"),
        !Legacy->DevelopBase(1,0) && Legacy->WorkSite==INDEX_NONE && !Legacy->WorkDueUtc &&
        Legacy->Credits==10000 && Legacy->Materials==Pilot->Materials);
    Legacy->SlotBase=VolatileSlot;
    if (!TestTrue(TEXT("Warehouse debit once"),Legacy->DevelopBase(1,0) &&
        Legacy->Credits==9920 && Legacy->Materials[0]==4990 && Legacy->GetColony().Duration==20)) return false;
    Legacy->WorkDueUtc=FDateTime::UtcNow().ToUnixTimestamp()+1000;
    auto* Pending=Reload(Legacy);
    if (!TestNotNull(TEXT("Reload active queue"),Pending)) return false;
    TestTrue(TEXT("Saved deadline, clamped clock, no second bill or early level"),
        Pending->GetColony().Levels[0]==1 && Pending->GetColony().Levels[1]==0 &&
        Pending->WorkSite==1 && Pending->WorkDueUtc==Legacy->WorkDueUtc && Pending->GetColony().Remaining==20 &&
        !Pending->DevelopBase(1,0) && !Pending->AdvanceConstruction() && Pending->Credits==9920);
    Pending->WorkDueUtc=FDateTime::UtcNow().ToUnixTimestamp()-1;
    Pending->SlotBase.Reset();
    TestTrue(TEXT("Completion write failure retains paid work"),
        !Pending->AdvanceConstruction() && Pending->WorkSite==1 && Pending->GetColony().Levels[1]==0 &&
        Pending->Credits==9920 && !Pending->AdvanceConstruction());
    auto* Done=Reload(Pending);
    if (!TestNotNull(TEXT("Recover offline completion"),Done)) return false;
    TestTrue(TEXT("No new debit, release waiting deliveries and retain first restoration"),
        Done->WorkSite==INDEX_NONE && !Done->WorkDueUtc && Done->GetColony().Levels[0]==1 &&
        Done->GetColony().Levels[1]==1 && Done->OnShelf(0)>Pending->OnShelf(0) &&
        Done->Credits==9920 && Done->Materials==Pending->Materials && !Done->AdvanceConstruction() &&
        !Done->DevelopBase(1,0) && Done->PrepareStash() && Done->GetColony().Levels[1]==1);
    Pending->WorkDueUtc=0;
    TestFalse(TEXT("Reject a missing deadline without erasing the order"),Pending->PrepareBase());
    return true;
}
#endif
