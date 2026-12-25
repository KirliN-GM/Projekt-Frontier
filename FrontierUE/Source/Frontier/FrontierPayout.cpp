#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierEncounterRules.h"
#include "FrontierMenuSave.h"
#include "GameFramework/CharacterMovementComponent.h"

void AFrontierPilot::UseFirstAid(int32 Slot)
{
    if (!CanRecordCareer() || Life<=0 || bCleared || Deck.bOpen || Deck.bPaused || Deck.bSuppressFire ||
        Shuttle || Range.Active() || Patrol.Panel!=INDEX_NONE || !Campaign.Classes.IsValidIndex(RoleIndex) ||
        Career->Kits(Slot)<=0 || Life>=Campaign.Classes[RoleIndex].HP) return;
    if (!Career->UseKit(Slot,Life,Campaign.Classes[RoleIndex].HP)) { bCareerWriteError=true; return; }
    AidSlot=Slot;
    AidFeedback=.44f;
    PlayCue(TEXT("Medic"));
}

void AFrontierPilot::Spot(int32 Id)
{
    if (CanRecordCareer()) Career->Observe(Id);
}

void AFrontierPilot::NoteKill(int32 Species)
{
    if (CanRecordCareer() && Species>=0 && Species<26) Career->Observe(Species,true);
    if (Species>=0 && Species<26 && FrontierEncounters::Species[Species].Rank<3) Defeated.Add(Species);
}

void AFrontierPilot::SettleMission(int32 Kills,bool bSide)
{
    if (bCleared || Life<=0) return;
    bCleared=true;
    Debrief.bSide=bSide;
    Debrief.Enemies=FMath::Max(Kills,Defeated.Num())+1; // Both routes report non-boss kills.
    Debrief.LevelBefore=Career->ForRole(RoleIndex).Level;
    OutcomeAge=0.f;
    Pads.Clear();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    // Drop and presentation are one transaction. Failed writes and isolated
    // traversal tests must never display a chest that was not added to a save.
    bChest=false;
    if (CanRecordCareer())
    {
        const auto& Map=Campaign.Maps[MapId-1];
        int32 Budget=Field.Weight, Earned=0;
        if (bShip)
        {
            Budget=0;
            for (const auto& Post:FrontierRangeRules::Posts)
                Budget+=FrontierEncounters::Species[Post.Id].XP;
        }
        for (int32 Id:Defeated) Earned+=FrontierEncounters::Species[Id].XP;
        if (Kills>Defeated.Num()) Earned+=(Kills-Defeated.Num())*5;
        const int32 XP=Map.MainXP+Map.BossXP+(bSide?Map.SideXP:0)+
            FrontierEncounters::XP(Map.KillXP-Map.BossXP,Budget,Earned);
        const int32 Credits=Career->GetCredits(),Premium=Career->GetPremium();
        const int32 Count=Career->GetItems().Num();
        const int32 SmallBefore=Career->Kits(0)+Career->Kits(1),LargeBefore=Career->Kits(2);
        const TArray<int32> Materials=Career->GetMaterials();
        if (Career->RecordEvacuation(RoleIndex,XP,Map.MainCredits+(bSide?Map.SideCredits:0),MapId,&Defeated,WorldFx.Supplies()))
        {
            bChest=true;
            SumXP=XP;
            SumSmall=Career->Kits(0)+Career->Kits(1)-SmallBefore;
            SumLarge=Career->Kits(2)-LargeBefore;
            SumCredits=Career->GetCredits()-Credits;
            SumPremium=Career->GetPremium()-Premium;
            for (int32 I=0;I<Materials.Num();++I) SumMats+=Career->GetMaterials()[I]-Materials[I];
            OutcomeFirst=Count;
            Debrief.Snapshot(Career->GetItems(),Count);
        }
        else { bCareerWriteError=true; bChest=false; }
    }
    BeginFlight(true);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FrontierRewards.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierDebriefTest,"Frontier.Data.Debrief",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FFrontierDebriefTest::RunTest(const FString&)
{
    FFrontierDebrief Result;
    TestEqual(TEXT("New run"),Result.Clock(),FString(TEXT("00:00")));
    Result.ActiveSeconds=3599.97;
    TestEqual(TEXT("Rounds down"),Result.Clock(),FString(TEXT("59:59")));
    Result.ActiveSeconds=3723.;
    TestEqual(TEXT("Long run"),Result.Clock(),FString(TEXT("1:02:03")));
    TArray<FFrontierItem> Inventory;
    Inventory.SetNum(8);
    for(int32 I=0;I<8;++I) Inventory[I].InstanceId=FString::FromInt(I);
    for(int32 N=0;N<=3;++N)
    {
        Result.Snapshot(Inventory,8-N);
        TestEqual(TEXT("Only loot from this extraction"),Result.Gear.Num(),N);
        for(int32 I=0;I<Result.Gear.Num();++I)
            TestEqual(TEXT("Identity"),Result.Gear[I].InstanceId,FString::FromInt(8-N+I));
    }
    Inventory.Reset();
    TestEqual(TEXT("Independent snapshot"),Result.Gear.Num(),3);
    Result.Snapshot(Inventory,INDEX_NONE);
    TestTrue(TEXT("Training and failed saves grant no cards"),Result.Gear.IsEmpty());
    TestFalse(TEXT("Skip reveal only once"),FrontierRewards::Skip(true,FrontierRewards::RevealTime));
    return true;
}
#endif
