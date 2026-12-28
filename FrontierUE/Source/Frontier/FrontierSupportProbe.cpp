#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierBalance.h"
#include "FrontierCareer.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include <limits>

// Called only by the viewless authority fixture, after insertion. A fresh
// volatile career keeps even the successful kit spends out of player saves.
bool AFrontierPilot::ProbeSupportAuthority()
{
    if (HasMissionView() || !CanAcceptInput() || ActiveAccount()!=1 ||
        IsRushing() || !NetworkDesk || Shared->Patrol.Panel!=INDEX_NONE) return false;
    auto* OwnerState=Shared->Member(ActiveAccount());
    if (!OwnerState) return false;
    const auto& Kit=Campaign.Classes[RoleIndex];
    TObjectPtr<UFrontierCareer> Profile=UFrontierCareer::NewSimulatedProfile();
    if (!Profile) return false;
    TGuardValue<TObjectPtr<UFrontierCareer>> Inventory(Career,Profile);
    TGuardValue<FGuid> TestBinding(OwnerState->BoundProfile,Profile->OwnerId());
    TGuardValue<TObjectPtr<UFrontierCareer>> TestRecipient(OwnerState->Recipient,Profile);
    TGuardValue<int64> TestSequence(NextKitOperation,0);
    TGuardValue<bool> Permit(bCheckRun,false),Training(bPractice,false),Error(bCareerWriteError,false);
    TGuardValue<int32> Slot(AidSlot,INDEX_NONE),Ammo(PilotGear->Ammo,0);
    TGuardValue<float> Feedback(AidFeedback,0.f),Life(PilotGear->Life,Kit.HP*.1f),
        Reload(PilotGear->Reload,1.f),Left(PilotGear->PowerLeft,0.f),Cooldown(PilotGear->PowerCooldown,0.f),
        Speed(GetCharacterMovement()->MaxWalkSpeed,Kit.Speed*100.f);
    TGuardValue<FVector> Anchor(FieldAnchor,Feet());
    TGuardValue<FFrontierMotion> Motion(PilotGear->PilotMotion,FFrontierMotion{});
    TGuardValue<double> Team(OwnerState->Contribution.Team,0.);
    bool OK=true;
    const auto Check=[&](bool Pass,const TCHAR* Case)
    {
        if (!Pass) UE_LOG(LogTemp,Error,TEXT("FRONTIER_SUPPORT FAIL role=%d seats=%d case=%s"),
            RoleIndex,CoopSize(),Case);
        OK&=Pass;
    };
    const float Dt=1.f/30.f;
    const float Nan=std::numeric_limits<float>::quiet_NaN();
    const auto CastPower=[&](){ UpdatePower(Dt,true,FVector::ForwardVector,false); };
    for (int32 I=0;I<128 && (!Career->Kits(0) || !Career->Kits(1) || !Career->Kits(2));++I)
        if (!Career->RecordEvacuation(RoleIndex,0,0,Shared->MapId)) return false;
    const auto RejectBoth=[&](const TCHAR* Case)
    {
        const auto Rev=Career->CurrentRevision();
        const float HP=PilotGear->Life;
        const bool Denied=!CanActivatePower();
        UseFirstAid(0);
        CastPower();
        Check(Denied && Career->CurrentRevision()==Rev && PilotGear->Life==HP &&
            !PilotGear->PowerLeft && !PilotGear->PowerCooldown && !PilotGear->Ammo,Case);
    };
    {
        TGuardValue<bool> Final(Shared->bFinal,true);
        RejectBoth(TEXT("settled"));
    }
    {
        TGuardValue<float> Fallen(PilotGear->Life,0.f);
        RejectBoth(TEXT("no revive"));
    }
    {
        TGuardValue<bool> Pause(Deck.bPaused,true);
        RejectBoth(TEXT("menu"));
    }
    {
        TGuardValue<int32> WrongRole(OwnerState->ClassIndex,(RoleIndex+1)%6);
        RejectBoth(TEXT("wrong class"));
    }
    if (CoopSize())
    {
        auto& Rules=NetworkDesk->Directory;
        Check(Rules.Disconnect(1),TEXT("disconnect"));
        RejectBoth(TEXT("disconnected owner"));
        Check(Rules.Reconnect(1),TEXT("reconnect"));
    }
    {
        TGuardValue<FFrontierMotion> Roll(PilotGear->PilotMotion,FFrontierMotion{});
        FFrontierMotion::FInput Input;
        Input.bDodge=true;
        Check(PilotGear->PilotMotion.Step(Dt,Input).bStartedRoll,TEXT("roll"));
        CastPower();
        Check(!PilotGear->PowerLeft && !PilotGear->PowerCooldown,TEXT("roll prevents cast"));
    }
    UpdatePower(Nan,true,FVector::ForwardVector,false);
    UpdatePower(-Dt,true,FVector::ForwardVector,false);
    Check(!PilotGear->PowerLeft && !PilotGear->PowerCooldown,TEXT("invalid time"));
    const auto Start=Career->CurrentRevision();
    {
        TGuardValue<FGuid> WrongOwner(OwnerState->BoundProfile,FGuid::NewGuid());
        UseFirstAid(0);
    }
    {
        TGuardValue<TObjectPtr<UFrontierCareer>> WrongProfile(OwnerState->Recipient,UFrontierCareer::NewSimulatedProfile());
        UseFirstAid(0);
    }
    Check(Career->CurrentRevision()==Start && NextKitOperation==0 && AidSlot==INDEX_NONE,
        TEXT("foreign identity and switched inventory"));
    UseFirstAid(-1);
    UseFirstAid(3);
    PilotGear->Life=Kit.HP;
    UseFirstAid(0);
    Check(Career->CurrentRevision()==Start && AidSlot==INDEX_NONE,TEXT("invalid slot or full HP"));
    for (int32 I=0;I<3;++I)
    {
        PilotGear->Life=Kit.HP*.1f;
        const int32 Count=Career->Kits(I);
        UseFirstAid(I);
        Check(Count>0 && Career->Kits(I)==Count-1 && Career->CurrentRevision()==Start+I+1 &&
            !bCareerWriteError && AidSlot==I &&
            FMath::IsNearlyEqual(PilotGear->Life,Kit.HP*(I==2?.9f:.6f),.001f),TEXT("own kit"));
    }

    // Keep other guests at full health so only one real target can add
    // team points. Restore both the authoritative seat and its presentation.
    auto& Guest=Shared->Crew.Seat[1];
    const auto RestoreGuest=[&]()
    {
        if (CoopSize()>1) SyncEscort(1);
    };
    // As in the projectile fixture, run the exact boundary check above the
    // map so incidental scenery cannot block the test's clear sightline.
    const bool TestRadius=CoopSize()>1 && (RoleIndex==2 || RoleIndex==3);
    const FVector StartAt=GetActorLocation();
    ON_SCOPE_EXIT
    {
        if (TestRadius) SetActorLocation(StartAt,false,nullptr,ETeleportType::TeleportPhysics);
        RestoreGuest();
    };
    if (TestRadius) SetActorLocation(FVector(0,0,50000),false,nullptr,ETeleportType::TeleportPhysics);
    TGuardValue<FVector> Position(Guest.At,Feet()+FVector(TestRadius?1000.:0.,0,0));
    TGuardValue<float> GuestHP(Guest.HP,CoopSize()>1?CrewLoadout(Guest.Role).HP*.5f:0.f);
    TGuardValue<float> OtherHP(Shared->Crew.Seat[2].HP,
        CoopSize()>2?CrewLoadout(Shared->Crew.Seat[2].Role).HP:0.f);
    const float Before=PilotGear->Life;
    const float BeforeGuest=Guest.HP;
    Check(CanActivatePower(),TEXT("cast ready"));
    CastPower();
    Check(PilotGear->PowerLeft>0 && PilotGear->PowerCooldown>0 && !CanActivatePower() &&
        (RoleIndex==5 ? PilotGear->Ammo==Kit.Capacity && PilotGear->Reload==0.f :
            PilotGear->Ammo==0 && PilotGear->Reload==1.f),TEXT("class effect"));
    if (RoleIndex==2)
    {
        TGuardValue<FVector> Distant(FieldAnchor,Feet()-FVector(1001,0,0));
        Check(CanSupport(*this),TEXT("pump stays active after leaving field"));
        if (CoopSize()>1) Check(!SupportInRange(Guest),TEXT("ally still needs field"));
    }
    const float Time=PilotGear->PowerCooldown;
    PilotGear->Ammo=0;
    CastPower();
    Check(PilotGear->PowerCooldown<Time && PilotGear->Ammo==0,TEXT("no recast or second magazine"));
    Check(FMath::IsNearlyEqual(PilotGear->Life,
        FrontierBalance::HealSelf(Before,Kit.HP,RoleIndex==2?2*Dt:0.f),.001f),TEXT("medical self pulse"));
    if (CoopSize()>1)
    {
        const auto& Other=CrewLoadout(Guest.Role);
        const float After=FrontierBalance::Heal(BeforeGuest,Other.HP,RoleIndex==2?2*Dt:0.f);
        Check(FMath::IsNearlyEqual(Guest.HP,After,.001f),TEXT("medical ally pulse"));
        Check(SupportInRange(Guest)==(RoleIndex==2 || RoleIndex==3),TEXT("field membership"));
        if (TestRadius)
        {
            const FVector CastAt=GetActorLocation();
            SetActorLocation(CastAt-FVector(500,0,0),false,nullptr,ETeleportType::TeleportPhysics);
            Check(SupportInRange(Guest)==(RoleIndex==2),TEXT("field stays, drone moves with owner"));
            SetActorLocation(CastAt,false,nullptr,ETeleportType::TeleportPhysics);
            auto* Wall=NewObject<UBoxComponent>(Shared.Get());
            Wall->SetGenerateOverlapEvents(false);
            Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
            Wall->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
            Wall->InitBoxExtent(FVector(8,150,150));
            Wall->SetWorldLocation(Feet()+FVector(500,0,85));
            Wall->RegisterComponent();
            Check(!SupportInRange(Guest),TEXT("cover blocks support"));
            Wall->DestroyComponent();
            Check(SupportInRange(Guest),TEXT("10 m after cover removed"));
            TGuardValue<FVector> Outside(Guest.At,Feet()+FVector(1001,0,0));
            Check(!SupportInRange(Guest),TEXT("outside allied 10 m radius"));
        }
        FCrewSeat Unbound;
        Unbound.Id=Guest.Id; Unbound.Role=Guest.Role; Unbound.HP=Guest.HP; Unbound.At=Guest.At;
        Check(!SupportInRange(Unbound),TEXT("unregistered seat"));
        {
            TGuardValue<FVector> Upstairs(Guest.At,Feet()+FVector(0,0,146));
            Check(!SupportInRange(Guest),TEXT("different floor"));
        }
        const float InitialHP=Guest.HP;
        CoopAllyDamage(1,Nan);
        CoopAllyDamage(1,-10.f);
        CoopAllyDamage(0,10.f);
        Check(Guest.HP==InitialHP,TEXT("invalid incoming damage"));
        CoopAllyDamage(1,8.f);
        const float Base=8.f*(1.f-FMath::Clamp(.01f*Other.Armor,0.f,1.f));
        const float Loss=Base*(RoleIndex==3?.75f:1.f);
        Check(FMath::IsNearlyEqual(Guest.HP,InitialHP-Loss,.001f),TEXT("drone reduction"));
        Check(FMath::IsNearlyEqual(OwnerState->Contribution.Team,
            double((InitialHP-BeforeGuest+Base-Loss)/Other.HP),.00001),TEXT("actual team credit"));
    }
    if (OK) UE_LOG(LogTemp,Display,TEXT("FRONTIER_SUPPORT PASS role=%d guests=%d kits=3"),RoleIndex,FMath::Max(0,CoopSize()-1));
    return OK;
}
#endif
