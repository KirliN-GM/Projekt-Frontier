#include "FrontierGame.h"
#include "Engine/World.h"
#include "FrontierCareer.h"
#include "FrontierRecycle.h"
#include "FrontierDeferred.h"
#include "FrontierFirstAid.h"
#include "FrontierEncounterRules.h"
#include "FrontierMenuSave.h"
#include "GameFramework/CharacterMovementComponent.h"

void AFrontierPilot::UseFirstAid(int32 Slot)
{
    if (!CanAcceptInput() || !Career ||
        Shared->Patrol.Panel!=INDEX_NONE || Slot<0 || Slot>2 || bPractice || bCheckRun) return;
    const auto* LocalMember=Shared->Member(1);
    if (ActiveAccount()!=1 || !LocalMember || LocalMember->Recipient!=Career || LocalMember->BoundProfile!=Career->OwnerId() ||
        (!CoopSize() && !CanRecordCareer() && !Shared->Survival.Active) || NextKitOperation==MAX_int64) return;
    FGuid Run=SoloRunId;
    if (CoopSize() && !FGuid::Parse(CoopRunId(),Run)) return;
    const float MaxHP=Campaign.Classes[RoleIndex].HP;
    const int32 Count=Career->Kits(Slot);
    if (Count<=0 || Count>FrontierFirstAid::Capacity ||
        !(FrontierFirstAid::After(Slot,PilotGear->Life,MaxHP)>PilotGear->Life)) return;
    const auto Debit=Career->SpendKit(LocalMember->BoundProfile,Run,NextKitOperation+1,Slot,PilotGear->Life,MaxHP);
    if (Debit!=FrontierPersonalLoot::EClaim::Granted)
    {
        if (Debit==FrontierPersonalLoot::EClaim::Failed) bCareerWriteError=true;
        return;
    }
    ++NextKitOperation;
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
    if (CanRecordCareer() && FrontierEncounters::IsUnit(Species)) Career->Observe(Species,true);
    if (FrontierEncounters::IsDrop(Species)) Shared->Defeated.Add(Species);
}

void AFrontierPilot::SettleMission(int32 Kills,bool bSide)
{
    if (Shared->Survival.Active) return;
    auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
    if (!Mode || !Mode->Resolve(*this,true)) return;
    const int32 Squad=CoopSize();
    const int32 OwnerRole=Squad>0?CoopOwnerRole():RoleIndex;

    Shared->Debrief.bSide=bSide;
    Shared->Debrief.Enemies=FMath::Max(Kills,Shared->Defeated.Num())+1; // Both routes report non-boss kills.
    Shared->Debrief.LevelBefore=Career->ForRole(OwnerRole).Level;
    OutcomeAge=0.f;
    Pads.Clear();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    // Drop and presentation are one transaction. Failed writes and isolated
    // traversal tests must never display a chest that was not added to a save.
    bChest=false;
    auto* LocalMember=Shared->Member(1);
    if (ActiveAccount()==1 && LocalMember && Career && LocalMember->Recipient==Career &&
        LocalMember->BoundProfile==Career->OwnerId() && !bPractice && !bCheckRun && (Squad>0 || CanRecordCareer()))
    {
        // A previous instance may have finished while this mission was in
        // progress. Settle its chest before freezing a new reward on this map.
        if (!Career->IsTransientCareer()) FrontierDeferred::Collect(*Career);
        const auto& Map=Campaign.Maps[Shared->MapId-1];
        int32 Budget=Shared->Field.Weight, Earned=0;
        if (Shared->bShip)
        {
            Budget=0;
            for (const auto& Post:FrontierRangeRules::Posts)
                Budget+=FrontierEncounters::Species[Post.Id].XP;
        }
        for (int32 Id:Shared->Defeated) Earned+=FrontierEncounters::Unit(Id).XP;
        if (Kills>Shared->Defeated.Num()) Earned+=(Kills-Shared->Defeated.Num())*5;
        const int32 XP=Map.MainXP+Map.BossXP+(bSide?Map.SideXP:0)+
            FrontierEncounters::XP(Map.KillXP-Map.BossXP,Budget,Earned);
        const int32 Pay=Map.MainCredits+(bSide?Map.SideCredits:0);
        const int32 Supplies=Shared->WorldFx.Supplies();
        using FrontierPersonalLoot::EClaim;
        FrontierPersonalLoot::FExtraction Result;
        Result.Match=Squad?CoopRunId():SoloRunId.ToString(EGuidFormats::Digits);
        Result.Map=Shared->MapId;
        Result.Players=FMath::Max(1,Squad);
        Result.XP=XP;
        Result.Credits=Pay;
        Result.Supplies=Supplies;
        Result.Objectives=Shared->bShip?1+int32(bSide):Shared->JobIndex;
        Result.Role=OwnerRole;
        Result.Deaths=CoopOwnerDeaths();
        Result.bEligible=!Squad || CanClaimCoop();
        // One immutable sample before retries and before extraction starts.
        // ActiveSeconds excludes cinematics and pause; effective damage excludes overkill.
        const FFrontierSoloRun RunStats{Shared->Debrief.Enemies,Shared->Deaths,
            LocalMember->Contribution.Damage,Shared->Debrief.ActiveSeconds};
        EClaim Claim=EClaim::Failed;
        int32 Count=0;
        for (int32 Attempt=0;Attempt<2;++Attempt)
        {
            if (Attempt && Career->IsTransientCareer()) break;
            if (Attempt && Career->IsReadOnly())
            {
                // Retry a completed mission on top of a NEWER save of the
                // same owner only. A split revision or account change blocks it.
                auto* Latest=UFrontierCareer::ReadSlot(Career->SlotBase);
                if (!Latest || Latest->IsReadOnly() || Latest->OwnerId()!=LocalMember->BoundProfile ||
                    Latest->CurrentRevision()<=Career->CurrentRevision()) break;
                Career=Latest;
                LocalMember->Recipient=Latest;
                if (!Career->IsTransientCareer()) FrontierDeferred::Collect(*Career);
            }
            Shared->Debrief.LevelBefore=Career->ForRole(OwnerRole).Level;
            Count=Career->GetItems().Num();
            Claim=Career->Settle(LocalMember->BoundProfile,Result,Shared->Defeated,!Squad,Squad?nullptr:&RunStats);
            if (Claim!=EClaim::Failed) break;
        }
        if (Squad>0)
        {
            // Use the original seat's recipient, including on delivery retries.
            int32 GuestsPaid=0;
            for (const auto& Seat:NetworkDesk->Directory.Room(Shared->Crew.Room).Members)
            {
                if (Seat.Id==1 || !NetworkDesk->Directory.Eligible(Shared->Crew.Room,Seat.Id)) continue;
                const auto* Guest=Shared->Member(Seat.Id);
                if (!Guest || !Guest->Recipient || !Guest->Recipient->IsTransientCareer() ||
                    Guest->Recipient==Career || Guest->ClassIndex!=Seat.Role) continue;
                Result.Role=Seat.Role;
                Result.Deaths=FFrontierSquad::LivesPerPlayer-Seat.Lives;
                Result.bEligible=true;
                if (Guest->Recipient->Settle(Guest->BoundProfile,Result,Shared->Defeated)==EClaim::Granted) ++GuestsPaid;
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_COOP_PAYOUT size=%d owner=%d saved=%d guests=%d"),
                Squad,OwnerRole,int32(Claim==EClaim::Granted),GuestsPaid);
        }
        Shared->Debrief.Claim=Claim;
        if (Claim==EClaim::Granted)
        {
            bChest=true;
            // Report the committed chest, not this run's proposed XP or a
            // separate automatic exchange of five fragments in the wallet.
            if (const auto* Reward=Career->MapReward(Shared->MapId,!Squad))
            {
                SumXP=Reward->XP;
                SumSmall=Reward->Small;
                SumLarge=Reward->Large;
                SumCredits=Reward->Credits;
                SumPremium=Reward->Premium;
                Shared->Debrief.Recycled=Career->LastRecycled();
                Shared->Debrief.SalvageUnits=Shared->Debrief.Recycled*FrontierRecycle::Units;
                SumMats=Shared->Debrief.SalvageUnits;
                for (int32 Amount:Reward->Materials) SumMats+=Amount;
            }
            OutcomeFirst=Count;
            Shared->Debrief.Snapshot(Career->GetItems(),Count);
            // The one-time level issue is separate from the repeatable chest.
            if (!Career->EnsureFieldKit()) bCareerWriteError=true;
        }
        else if (Claim==EClaim::Failed) bCareerWriteError=true;
    }
    BeginFlight(true);
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun) VerifyMissionResult();
#endif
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
