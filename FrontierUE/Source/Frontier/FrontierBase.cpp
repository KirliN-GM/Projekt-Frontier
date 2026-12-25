#include "FrontierCareer.h"
#include "FrontierBaseRules.h"
#include "FrontierUnity.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FrontierBase::FState UFrontierCareer::GetColony() const
{
    FrontierBase::FState Result;
    Result.Credits=Credits;
    Result.Wins=RaidWins;
    if (SiteLevels.Num()==6) for (int32 I=0;I<6;++I) Result.Levels[I]=SiteLevels[I];
    static_assert(UE_ARRAY_COUNT(Result.Research)==ClassCount);
    if (Studies.Num()==ClassCount) for (int32 I=0;I<ClassCount;++I) Result.Research[I]=Studies[I];
    if (Materials.Num()==6) for (int32 I=0;I<6;++I) Result.Stock[I]=Materials[I];
    return Result;
}

bool UFrontierCareer::ValidBase() const
{
    const bool bLegacy=SiteLevels.IsEmpty() && Studies.IsEmpty() && !RaidWins;
    return (bLegacy || (SiteLevels.Num()==6 && Studies.Num()==ClassCount)) && GetColony().Valid();
}

bool UFrontierCareer::CommitBase(const FrontierBase::FState& State)
{
    if (bReadOnly || Materials.Num()!=6 || !ValidBase() || !State.Valid()) return false;
    const auto OldSites=SiteLevels, OldStudies=Studies, OldStock=Materials;
    const int32 OldCredits=Credits, OldWins=RaidWins;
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
    return false;
}

bool UFrontierCareer::DevelopBase(int32 Site,int32 Expected)
{
    auto State=GetColony();
    return FrontierBase::Build(State,Site,Expected) && CommitBase(State);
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
    TestTrue(TEXT("No settlement in older careers"),Draft->ValidBase() && Draft->GetColony().Levels[0]==1);
    TestTrue(TEXT("No settlement in earlier Unity exports"),
        Draft->RestoreBase(TEXT(R"({"career":{"stock":{}}})")) && Draft->GetColony().Levels[0]==1);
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
#endif
