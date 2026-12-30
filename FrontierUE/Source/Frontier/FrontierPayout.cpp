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
            Shared->Debrief.BindLoot(*Career,OwnerRole,Count);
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

void FFrontierDebrief::BindLoot(const UFrontierCareer& Career,int32 Role,int32 First,bool Append)
{
    if (!Append || GearOwner!=Career.OwnerId() || GearRole!=Role) ResetGear();
    if (Claim!=FrontierPersonalLoot::EClaim::Granted || !Career.Tracks.IsValidIndex(Role) ||
        !Career.Items.IsValidIndex(First) || Career.Items.Num()-First>3) return;
    GearOwner=Career.OwnerId();
    GearRole=Role;
    for (int32 I=First;I<Career.Items.Num();++I)
    {
        const auto& Item=Career.Items[I];
        if (Item.OnRack() || (!ItemIndices.IsEmpty() && ItemIndices.Last()>=I)) continue;
        ItemIndices.Add(I);
        Gear.Add(Item);
    }
}

FFrontierDebrief::FOffer FFrontierDebrief::Offer(const UFrontierCareer& Career,int32 Role,int32 Card) const
{
    if (Claim!=FrontierPersonalLoot::EClaim::Granted || !GearOwner.IsValid() ||
        Career.OwnerId()!=GearOwner || Role!=GearRole || !Gear.IsValidIndex(Card) ||
        !ItemIndices.IsValidIndex(Card) || !Career.Tracks.IsValidIndex(Role)) return {};
    const int32 Pick=ItemIndices[Card];
    if (!Career.Items.IsValidIndex(Pick)) return {};
    const auto& Item=Career.Items[Pick];
    const auto& Draw=Gear[Card];
    if (Item.InstanceId!=Draw.InstanceId || Item.Id!=Draw.Id || Item.Grade!=Draw.Grade ||
        Item.BonusSeed!=Draw.BonusSeed || Item.SourceMap!=Draw.SourceMap ||
        Item.SourceStage!=Draw.SourceStage || Item.OnRack() || Item.IsSecondary(Role)) return {};
    if (Item.IsEquipped(Role)) return {EFit::Worn,Pick};
    if (Career.IsReadOnly()) return {};
    if (!Item.FitsClass(Role)) return {EFit::WrongClass,Pick};
    if (Career.ForRole(Role).Level<Item.RequiredLevel) return {EFit::TooEarly,Pick};
    if (!Item.bPending) return Career.CanEquip(Role,Pick)?FOffer{EFit::Ready,Pick}:FOffer{};
    // At capacity prefer a stack which remains spendable in transit. Otherwise
    // move only an unreserved spare. Never move a favourite, a saved loadout,
    // another class's equipment or another card from this result.
    if (StorageRevision!=Career.CurrentRevision())
    {
        StorageRevision=Career.CurrentRevision();
        FreeByMoving=MIN_int32;
        const int32 Used=Career.StorageUsed();
        const int32 Limit=FrontierBase::Capacity(Career.GetColony().Levels[1]);
        bRoom=Used<Limit;
        if (bRoom) return {EFit::Ready,Pick};
        if (Used==Limit)
            for (int32 I=0;I<6;++I)
                if (Career.OnShelf(I)) { FreeByMoving=-1-I; break; }
        if (FreeByMoving==MIN_int32)
            for (int32 I=0;I<Career.Items.Num();++I)
            {
                const auto& Spare=Career.Items[I];
                if (Spare.bPending || Spare.bFavorite || Spare.OnRack() || Spare.RoleMask || Spare.SideMask ||
                    Career.InBuild(I) || ItemIndices.Contains(I)) continue;
                FreeByMoving=I;
                break;
            }
    }
    if (bRoom || FreeByMoving!=MIN_int32) return {EFit::Ready,Pick,FreeByMoving};
    // An ordinary replaced item may itself take the incoming slot in transit.
    const int32 Old=Career.EquippedAt(Role,Item.Slot());
    if (Career.Items.IsValidIndex(Old))
    {
        const auto& Replaced=Career.Items[Old];
        if (!Replaced.OnRack() && !Replaced.bFavorite && Replaced.RoleMask==(1<<Role) &&
            !Replaced.SideMask && !Career.InBuild(Old)) return {EFit::Ready,Pick,Old};
    }
    return {EFit::Full,Pick};
}

bool FFrontierDebrief::Equip(UFrontierCareer& Career,int32 Role,int32 Card)
{
    StorageRevision=-1;
    const FOffer Pick=Offer(Career,Role,Card);
    if (Pick.State!=EFit::Ready) return false;
    const auto ShelvesBefore=Career.Shelves;
    auto& Item=Career.Items[Pick.Index];
    const bool InTransit=Item.bPending;
    if (Pick.Transfer>=0) Career.Items[Pick.Transfer].bPending=true;
    else if (Pick.Transfer!=MIN_int32)
    {
        int32& Shelf=Career.Shelves[-1-Pick.Transfer];
        Shelf-=1+(Shelf-1)%50;
    }
    Item.bPending=false;
    // ToggleItem commits once and rolls back both wear masks on a failed
    // write. No second grant, no manual stat changes and no second tap to unequip.
    if (Career.ToggleItem(Role,Pick.Index))
    {
        FailedCard=INDEX_NONE;
        return true;
    }
    if (Pick.Transfer>=0) Career.Items[Pick.Transfer].bPending=false;
    Career.Shelves=ShelvesBefore;
    Item.bPending=InTransit;
    FailedCard=Card;
    return false;
}

// A concurrent session may have paid a different mission. Replay the
// user's exact selection once, only on the same account and unchanged slot.
bool FFrontierDebrief::EquipLatest(TObjectPtr<UFrontierCareer>& Profile,int32 Role,int32 Card)
{
    if(!Profile || !Gear.IsValidIndex(Card) || GearRole!=Role || Profile->OwnerId()!=GearOwner) return false;
    if(Equip(*Profile,Role,Card)) return true;
    if(!Profile->IsReadOnly() || Profile->IsTransientCareer() || Profile->bLogDirty ||
       !Profile->HasSavedOwner() || Profile->SlotBase.IsEmpty()) return false;
    auto* Newest=UFrontierCareer::ReadSlot(Profile->SlotBase);
    if(!Newest || Newest->IsReadOnly() || !Newest->HasSavedOwner() || Newest->OwnerId()!=GearOwner ||
       Newest->CurrentRevision()<=Profile->CurrentRevision()) return false;
    const auto Current=[&](const UFrontierCareer& Save)->FString
    {
        const int32 Worn=Save.EquippedAt(Role,Gear[Card].Slot());
        return Save.Items.IsValidIndex(Worn)?Save.Items[Worn].InstanceId:FString();
    };
    const bool SameSlot=Current(*Newest)==Current(*Profile);
    Profile=Newest;
    StorageRevision=-1;
    const FOffer Latest=Offer(*Profile,Role,Card);
    if(Latest.State==EFit::Worn) { FailedCard=INDEX_NONE; return true; }
    if(!SameSlot || Latest.State!=EFit::Ready || Latest.Transfer!=MIN_int32)
    { FailedCard=Card; return false; }
    return Equip(*Profile,Role,Card);
}

bool AFrontierPilot::EquipReward(FFrontierDebrief& Awards,int32 ForClass,int32 Card)
{
    auto* Previous=Career.Get();
    if(!Previous) return false;
    auto* Member=Shared?Shared->Member(ActiveAccount()):nullptr;
    const bool Worn=Awards.EquipLatest(Career,ForClass,Card);
    if(Member && Career.Get()!=Previous && Member->Recipient==Previous && Member->BoundProfile==Career->OwnerId())
        Member->Recipient=Career;
    return Worn;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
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
    using namespace FrontierRewards;
    using EFit=FFrontierDebrief::EFit;
    using FrontierPersonalLoot::EClaim;
    for (auto Layout:{ELayout::Mission,ELayout::Link,ELayout::Survival})
    for (int32 Count=1;Count<=3;++Count)
    for (int32 Row=0;Row<Count;++Row)
    {
        const auto B=CardAt(Layout,Row,Count).Equip(Row);
        for (int32 X:{-1,0,1}) for (int32 Y:{-1,0,1})
        {
            const float DX=B.X+X*B.W*.5f,DY=B.Y+Y*B.H*.5f;
            if (!TestEqual(TEXT("Deck, link, survival hit their own card"),EquipAt(Layout,Count,DX,DY),Row)) return false;
            if (Layout==ELayout::Mission &&
                !TestTrue(TEXT("Card never continues the mission"),Choice(true,false,true,false,DX,DY)==None &&
                Choice(false,false,true,false,DX,DY)==None)) return false;
        }
        TestEqual(TEXT("Outside the button"),EquipAt(Layout,Count,B.X+B.W*.5f+1,B.Y),-1);
    }
    TGuardValue<int32> Both(FrontierPersonalLoot::ForcedGearMask,3);
    {
        const FString Base=FString(TEXT("FrontierEquipQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        const TArray<FString> Slots={Base+TEXT("_A"),Base+TEXT("_B"),Base+TEXT("_Journal")};
        for(const auto& Path:Slots) if(UGameplayStatics::DoesSaveGameExist(Path,0)) return false;
        ON_SCOPE_EXIT
        {
            for(const auto& Path:Slots) if(UGameplayStatics::DoesSaveGameExist(Path,0))
                TestTrue(TEXT("Clear isolated selection test"),UGameplayStatics::DeleteGameInSlot(Path,0));
        };
        FFrontierDebrief Awards;
        TObjectPtr<UFrontierCareer> Local=UFrontierCareer::ReadSlot(Base);
        const FGuid Run=FGuid::NewGuid();
        for(int32 Stage=1;Stage<=2;++Stage)
        {
            const int32 At=Local->Items.Num();
            Awards.Claim=Local->SettleSurvival(Run,1,Stage);
            Awards.BindLoot(*Local,1,At,Stage>1);
            if(!TestTrue(TEXT("Durable gear"),Awards.Claim==EClaim::Granted && Awards.Gear.Num()==2*Stage)) return false;
        }
        auto* OtherClient=UFrontierCareer::ReadSlot(Base);
        const int64 Generation=Local->CurrentRevision();
        if(!TestTrue(TEXT("Unrelated newer career change is retained with exact selected item"),
            OtherClient->RecordDeath(1) && Awards.EquipLatest(Local,1,0) && Local->CurrentRevision()==Generation+2 &&
            Awards.Offer(*Local,1,0).State==FFrontierDebrief::EFit::Worn &&
            Local->ForRole(1).Deaths==OtherClient->ForRole(1).Deaths)) return false;
        OtherClient=UFrontierCareer::ReadSlot(Base);
        if(!TestTrue(TEXT("A different slot selection needs another tap, no silent overwrite"),
            Awards.Equip(*OtherClient,1,1) && !Awards.EquipLatest(Local,1,3) &&
            Local->CurrentRevision()==Generation+3 && Awards.Offer(*Local,1,1).State==FFrontierDebrief::EFit::Worn)) return false;
        if(!TestTrue(TEXT("An identical selection is acknowledged without writing again"),
            Awards.Equip(*OtherClient,1,3) && Awards.EquipLatest(Local,1,3) &&
            Local->CurrentRevision()==Generation+4 && Local->SettleSurvival(Run,1,2)==EClaim::AlreadyClaimed)) return false;
    }
    auto* Other=UFrontierCareer::NewSimulatedProfile();
    for (int32 Role=0;Role<FrontierStash::RoleCount;++Role)
    {
        auto* Pilot=UFrontierCareer::NewSimulatedProfile();
        const auto RunId=FGuid::NewGuid();
        for (int32 Stage=1;Stage<=2;++Stage)
        {
            const int32 At=Pilot->Items.Num();
            Result.Claim=Pilot->SettleSurvival(RunId,Role,Stage);
            Result.BindLoot(*Pilot,Role,At,Stage>1);
            if (!TestTrue(TEXT("Keep the separately paid stages on successive pages"),
                Result.Claim==EClaim::Granted && Result.Gear.Num()==Stage*2 &&
                Result.Gear.Last().SourceStage==Stage)) return false;
        }
        const int64 Before=Pilot->CurrentRevision();
        const int32 Count=Pilot->Items.Num();
        if (!TestTrue(TEXT("A card can equip only the bound role on the original career"),
            !Result.Equip(*Other,Role,0) && !Result.Equip(*Pilot,(Role+1)%6,0) &&
            !Result.Equip(*Pilot,Role,-1) && !Result.Equip(*Pilot,Role,4))) return false;
        const FString Serial=Result.Gear[1].InstanceId;
        Result.Gear[1].InstanceId=Result.Gear.Last().InstanceId;
        if (!TestFalse(TEXT("Matching model with a mismatched serial is rejected"),Result.Equip(*Pilot,Role,1))) return false;
        Result.Gear[1].InstanceId=Serial;
        if (!TestTrue(TEXT("Exact copy, second tap is inert and last selection wins"),
            Result.Equip(*Pilot,Role,0) && !Result.Equip(*Pilot,Role,0) &&
            Result.Equip(*Pilot,Role,1) && Result.Equip(*Pilot,Role,3) &&
            Pilot->CurrentRevision()==Before+3 && Pilot->Items.Num()==Count &&
            Pilot->EquippedAt(Role,0)==Count-1 && Pilot->ForRole(Role).SurvivalChests==2 &&
            Pilot->SettleSurvival(RunId,Role,2)==EClaim::AlreadyClaimed)) return false;
    }
    auto* Full=UFrontierCareer::NewSimulatedProfile();
    constexpr int32 Role=1;
    FFrontierMapReward Gear;
    Gear.SourceMap=1; Gear.Grade=1; Gear.Models.Add(TEXT("armor-2-0"));
    // Two copies with distinct identities and a full warehouse.
    for(int32 I=0;I<11;++I)
        if(!Full->GrantModels(Gear)) return false;
    if(!TestTrue(TEXT("At capacity"),Full->Store() && Full->Items.Last().bPending && Full->StorageUsed()==10)) return false;
    Result.Claim=EClaim::Granted;
    const int32 Last=Full->Items.Num()-1;
    Result.BindLoot(*Full,Role,Last);
    for(auto& Copy:Full->Items) if(!Copy.OnRack() && !Copy.bPending) Copy.bFavorite=true;
    if(!TestTrue(TEXT("Respect protected spares"),Result.Offer(*Full,Role,0).State==EFit::Full &&
        !Result.Equip(*Full,Role,0))) return false;
    Full->Items[Last-1].bFavorite=false;
    {
        TGuardValue<FString> NoWrite(Full->SlotBase,FString());
        if(!TestTrue(TEXT("Failed storage swap restores slot and leaves the reward in transit"),
            !Result.Equip(*Full,Role,0) && !Full->Items[Last-1].bPending && Full->Items[Last].bPending &&
            !Full->Items[Last].IsEquipped(Role) && Full->StorageUsed()==10)) return false;
    }
    if (!TestTrue(TEXT("Full bag swaps a spare in a single transaction"),
        Result.Equip(*Full,Role,0) && Full->Items[Last].IsEquipped(Role) && Full->Items[Last-1].bPending &&
        Full->StorageUsed()==10 && Full->Items.Num()==Last+1)) return false;
    auto* Locked=UFrontierCareer::NewSimulatedProfile();
    const int32 Start=Locked->Items.Num();
    Gear.Grade=2;
    Gear.BonusSeed=1;
    Gear.Models.Add(TEXT("armor-1-2"));
    if (!Locked->GrantModels(Gear) || !Locked->Store()) return false;
    Result.BindLoot(*Locked,Role,Start);
    TestTrue(TEXT("Enforce class and level requirements even on exact receipts"),
        Result.Offer(*Locked,Role,0).State==EFit::TooEarly && Result.Offer(*Locked,Role,1).State==EFit::WrongClass &&
        !Result.Equip(*Locked,Role,0) && !Result.Equip(*Locked,Role,1));
    return !HasAnyErrors();
}
#endif
