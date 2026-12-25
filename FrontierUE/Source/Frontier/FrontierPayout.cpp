#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierEncounterRules.h"
#include "FrontierMenuSave.h"
#include "GameFramework/CharacterMovementComponent.h"

void AFrontierPilot::UseFirstAid(int32 Slot)
{
    // A surviving squad mate can be piloted after losing the last life.
    // Their actions must never consume the eliminated owner's inventory.
    const bool CanSpend=CoopSize()>0?Career && !bPractice && !bCheckRun && CoopOwnerDeaths()<3 &&
        !Crew.Status && !Crew.Lost:CanRecordCareer();
    if (!CanSpend || Life<=0 || bCleared || Deck.bOpen || Deck.bPaused || Deck.bSuppressFire ||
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
    if (bCleared || Life<=0 || (CoopSize() && (Crew.Stage<3 || Crew.Status || NetworkDesk->Directory.Grace(1)))) return;
    const int32 Squad=CoopSize();
    const int32 OwnerRole=Squad>0?CoopOwnerRole():RoleIndex;
    if (Squad>0) FinishCoop();
    bCleared=true;
    Debrief.bSide=bSide;
    Debrief.Enemies=FMath::Max(Kills,Defeated.Num())+1; // Both routes report non-boss kills.
    Debrief.LevelBefore=Career->ForRole(OwnerRole).Level;
    OutcomeAge=0.f;
    Pads.Clear();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    // Drop and presentation are one transaction. Failed writes and isolated
    // traversal tests must never display a chest that was not added to a save.
    bChest=false;
    if (Squad>0?Career && !bPractice && !bCheckRun:CanRecordCareer())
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
        const int32 Pay=Map.MainCredits+(bSide?Map.SideCredits:0);
        const int32 Supplies=WorldFx.Supplies();
        using FrontierPersonalLoot::EClaim;
        EClaim Claim=EClaim::Failed;
        if (Squad>0)
        {
            FrontierPersonalLoot::FExtraction Result;
            Result.Match=CoopRunId();
            Result.Map=MapId;
            Result.Players=Squad;
            Result.XP=XP;
            Result.Credits=Pay;
            Result.Supplies=Supplies;
            Result.Objectives=bShip?1+int32(bSide):JobIndex;
            Result.Role=OwnerRole;
            Result.Deaths=CoopOwnerDeaths();
            Result.bEligible=CanClaimCoop();
            Claim=Career->ClaimCoop(Result,Defeated);

            // Local preview only. Each stand-in has an isolated volatile
            // career, even if all seats selected the very same class.
            int32 GuestsPaid=0;
            for (int32 GuestRole:CoopGuestRoles())
            {
                Result.Role=GuestRole;
                Result.Deaths=0;
                Result.bEligible=true;
                if (UFrontierCareer::NewSimulatedProfile()->ClaimCoop(Result,Defeated)==EClaim::Granted) ++GuestsPaid;
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_COOP_PAYOUT size=%d owner=%d saved=%d guests=%d"),
                Squad,OwnerRole,int32(Claim==EClaim::Granted),GuestsPaid);
        }
        else if (Career->RecordEvacuation(RoleIndex,XP,Pay,MapId,&Defeated,Supplies)) Claim=EClaim::Granted;
        Debrief.Claim=Claim;
        if (Claim==EClaim::Granted)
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
        else if (Claim==EClaim::Failed) bCareerWriteError=true;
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
