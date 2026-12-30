#include "FrontierCareer.h"
#include "FrontierArmory.h"

FrontierForge::FQuote UFrontierCareer::Quote(int32 Role,int32 Index,int32 Op,int32 Target) const
{
    if (bReadOnly || !Tracks.IsValidIndex(Role) || !Items.IsValidIndex(Index) || !Materials.IsValidIndex(Items[Index].Grade)) return {};
    const auto& Pick=Items[Index];
    if (Pick.IsIssued() && Op==FrontierForge::Recycle)
    {
        FrontierForge::FQuote Protected;
        Protected.Reason=FrontierForge::Starter;
        return Protected;
    }
    const auto State=GetColony();
    bool Starter=false;
    if (Pick.ArmorType<0) for (const TCHAR* Id:FrontierStash::Starters) if (Pick.Id==Id) { Starter=true; break; }
    return FrontierForge::Evaluate(Items,Items.Num(),Index,Op,Target,State.Levels[2],State.Total(),
        Materials[Pick.Grade],Tracks[Role].Level,Starter,[this](int32 Id){ return InBuild(Id); });
}

bool UFrontierCareer::Work(int32 Role,int32 Index,int32 Op,int32 Target,const FString& Serial,int64 Expected)
{
    if (Expected!=Revision || !Items.IsValidIndex(Index) || Items[Index].InstanceId!=Serial) return false;
    const auto Order=Quote(Role,Index,Op,Target);
    if (!Order.Available()) return false;
    const auto Before=Items;
    const auto Stock=Materials;
    if (Order.Cost && !FrontierBase::Spend(Materials,Order.Cost)) { Materials=Stock; return false; }
    switch (Op)
    {
    case FrontierForge::Improve: Items[Index].Rank=Order.Desired; break;
    case FrontierForge::Fit: Items[Index].Fitting=Order.Desired; break;
    case FrontierForge::Paint: Items[Index].Livery=Order.Desired; break;
    case FrontierForge::Fuse:
        Items[Index].Stars=Order.Desired;
        Items.RemoveAt(Order.Donor);
        break;
    case FrontierForge::Recycle:
        Materials[Items[Index].Grade]+=Order.Units;
        Items.RemoveAt(Index);
        break;
    }
    IndexedRevision=-1;
    if (Store()) return true;
    Items=Before;
    Materials=Stock;
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierForgeTest, "Frontier.Data.Workshop",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierForgeTest::RunTest(const FString&)
{
    const FString Root=FString(TEXT("ForgeQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A=Root+TEXT("_A"),B=Root+TEXT("_B");
    const FString JournalSlot=Root+TEXT("_Journal");
    if (UGameplayStatics::DoesSaveGameExist(A,0) || UGameplayStatics::DoesSaveGameExist(B,0) ||
        UGameplayStatics::DoesSaveGameExist(JournalSlot,0)) return false;
    auto* C=UFrontierCareer::ReadSlot(Root);
    if (!TestTrue(TEXT("Isolated workshop"),C && C->Items.Num()==6 && !C->IsReadOnly())) return false;
    C->SiteLevels={1,0,1,0,0,0};
    C->Studies.Init(0,6);
    C->Materials[0]=10;
    const auto Serial=C->Items[0].InstanceId;
    TestTrue(TEXT("Upgrade"),C->Work(0,0,FrontierForge::Improve,0,Serial,0));
    TestFalse(TEXT("Stale receipt"),C->Work(0,0,FrontierForge::Paint,1,Serial,0));
    TestTrue(TEXT("Cannot scrap another class's gun"),!C->Quote(1,0,FrontierForge::Recycle,0).Available());
    C->Observe(2); C->Observe(2); C->Observe(2,true);
    TestTrue(TEXT("Flush once"),C->FlushLog() && C->Revision==2 && C->FlushLog() && C->Revision==2);
    TestFalse(TEXT("Retired boss"),C->RecordBoss(1,16));
    TestFalse(TEXT("Retired mission"),C->RecordEvacuation(0,20,20,16));
    TestTrue(TEXT("Boss record"),C->RecordBoss(1,15) && C->Sighting(40)==2 && C->Sighting(20)==2);
    const auto* Reloaded=UFrontierCareer::ReadSlot(Root);
    TestTrue(TEXT("Reload"),Reloaded->Sighting(2)==2 && Reloaded->Sighting(40)==2 && Reloaded->Items.Num()==6 &&
        Reloaded->Items[0].Rank==1 && Reloaded->Materials[0]==7);
    TestFalse(TEXT("Invalid secret reward"),C->RecordEvacuation(0,20,20,15,nullptr,47));
    TestEqual(TEXT("Invalid payout rolls back"),C->ForRole(0).Evacuations,0);
    TestEqual(TEXT("No phantom chest"),C->ForRole(0).Chests,0);
    TestTrue(TEXT("Evacuation"),C->RecordEvacuation(0,20,20,15,nullptr,46) && C->GetColony().Total()==54 &&
        C->ForRole(0).Chests==1 && C->ForRole(0).Evacuations==1);
    for (const auto& Slot:{A,B,JournalSlot}) if (UGameplayStatics::DoesSaveGameExist(Slot,0)) UGameplayStatics::DeleteGameInSlot(Slot,0);
    return true;
}
#endif
