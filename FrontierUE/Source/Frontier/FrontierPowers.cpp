#include "FrontierGame.h"
#include "FrontierBalance.h"
#include "FrontierAbility.h"
#include "FrontierTitanRush.h"
#include "FrontierColony.h"
#include "FrontierCareer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontierAidCredit
{
    // Measure real changes to the recipient's health. Absorbing overkill,
    // refreshing a full bar or matching an existing defence earns nothing.
    static float ProtectedHP(float Life,float Incoming,float Personal,float Shield)
    {
        if (Life<=0 || Incoming<=0 || !FMath::IsFinite(Incoming)) return 0.f;
        return FMath::Max(0.f,FMath::Min(Life,Incoming*Personal)-FMath::Min(Life,Incoming*Shield));
    }

    static float AlliedHealing(float Before,float After,float MaxHP,float SelfSeconds)
    {
        return FMath::Max(0.f,After-FrontierBalance::HealSelf(Before,MaxHP,SelfSeconds));
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierAbilityClockTest,"Frontier.Data.AbilityClock",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierAbilityClockTest::RunTest(const FString&)
{
    FFrontierData Data;
    FString Problem;
    if (!TestTrue(TEXT("Campaign class data"),Data.Load(Problem) && Data.Classes.Num()==6)) return false;
    auto* Body=NewObject<UFrontierPilotKit>();
    for (const auto& K:Data.Classes)
    {
        Body->Life=K.HP;
        Body->PowerLeft=Body->PowerCooldown=0.f;
        TestTrue(TEXT("Valid class"),FrontierAbility::Valid(K.Id,K,*Body));
        TestFalse(TEXT("Wrong class"),FrontierAbility::Valid((K.Id+1)%6,K,*Body));
        Body->PowerCooldown=std::numeric_limits<float>::quiet_NaN();
        TestFalse(TEXT("Corrupt cooldown"),FrontierAbility::Valid(K.Id,K,*Body));
        for (const int32 Hz:{15,30,60,90,120,144})
        {
            const float Dt=1.f/Hz;
            Body->PowerLeft=K.Duration;
            Body->PowerCooldown=K.Cooldown;
            float HP=10.f;
            int32 Pulses=0;
            const int32 Ticks=FMath::RoundToInt(K.Cooldown*Hz);
            for (int32 I=0;I<Ticks && Body->PowerCooldown>0.f;++I)
            {
                if (Body->PowerLeft>0.f) ++Pulses;
                if (K.Id==2) HP=FrontierBalance::HealSelf(HP,K.HP,FMath::Min(Dt,Body->PowerLeft));
                Body->PowerLeft=FrontierAbility::Elapse(Body->PowerLeft,Dt);
                Body->PowerCooldown=FrontierAbility::Elapse(Body->PowerCooldown,Dt);
                if (I==Ticks-2) TestTrue(TEXT("No early recast"),Body->PowerCooldown>0.f);
            }
            TestEqual(TEXT("Ability expires on time"),Pulses,FMath::RoundToInt(K.Duration*Hz));
            TestEqual(TEXT("Ready on the cooldown boundary"),Body->PowerCooldown,0.f);
            if (K.Id==2) TestTrue(TEXT("Healing at fixed rate"),
                FMath::IsNearlyEqual(HP,FrontierBalance::HealSelf(10.f,K.HP,K.Duration),.002f));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierSquadTest, "Frontier.Data.SquadRules",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierSquadTest::RunTest(const FString&)
{
    using namespace FrontierBalance;
    for (const int32 SupportRole : {2,3})
    {
        TestTrue(TEXT("Ally at 8 m is now covered"),InsideField(SupportRole,800.*800.,0.));
        TestTrue(TEXT("10 m diagonal is included"),InsideField(SupportRole,600.*600.+800.*800.,0.));
        TestFalse(TEXT("1 cm beyond 10 m is excluded"),InsideField(SupportRole,1001.*1001.,0.));
        TestTrue(TEXT("Ramp at the deck limit"),InsideField(SupportRole,900.*900.+145.*145.,145.));
        TestFalse(TEXT("Separate decks above"),InsideField(SupportRole,146.*146.,146.));
        TestFalse(TEXT("Separate decks below"),InsideField(SupportRole,146.*146.,-146.));
        TestFalse(TEXT("Invalid support distance"),InsideField(SupportRole,std::numeric_limits<double>::quiet_NaN(),0.));
        TestFalse(TEXT("Invalid deck height"),InsideField(SupportRole,10.,std::numeric_limits<double>::quiet_NaN()));
    }
    TestFalse(TEXT("Assault does not project an aura"),InsideField(1,0.,0.));
    TestEqual(TEXT("Healing uses target maximum"),Heal(50.f,200.f,1.f),56.f);
    TestEqual(TEXT("Medic moving with pump"),HealSelf(50.f,200.f,1.f),62.f);
    TestEqual(TEXT("Full self pulse restores 48 percent"),HealSelf(10.f,100.f,8.f),58.f);
    TestEqual(TEXT("No pump after death"),HealSelf(0.f,200.f,1.f),0.f);
    TestEqual(TEXT("Cap pump"),HealSelf(99.f,100.f,1.f),100.f);
    TestEqual(TEXT("No self MVP"),FrontierAidCredit::AlliedHealing(50.f,56.f,100.f,1.f),0.f);
    TestEqual(TEXT("Team MVP after own final pulse"),FrontierAidCredit::AlliedHealing(50.f,54.5f,100.f,.5f),1.5f);
    TestEqual(TEXT("No resurrection"),Heal(0.f,120.f,1.f),0.f);
    TestEqual(TEXT("No overheal"),Heal(119.f,120.f,1.f),120.f);
    TestEqual(TEXT("Protected ally"),Defence(0,false,true),.75f);
    TestEqual(TEXT("Shield stacking blocked"),Defence(1,true,true),.75f);
    TestEqual(TEXT("Technician keeps own shield"),Defence(3,true,true),.5f);
    TestEqual(TEXT("Titan keeps own shield"),Defence(4,true,true),.4f);
    TestEqual(TEXT("Technician prevents actual loss"),FrontierAidCredit::ProtectedHP(90.f,40.f,1.f,.75f),10.f);
    TestEqual(TEXT("Technician just saves ally"),FrontierAidCredit::ProtectedHP(35.f,40.f,1.f,.75f),5.f);
    TestEqual(TEXT("No overkill prevention credit"),FrontierAidCredit::ProtectedHP(10.f,40.f,1.f,.75f),0.f);
    TestEqual(TEXT("No preview credit"),FrontierAidCredit::ProtectedHP(90.f,0.f,1.f,.75f),0.f);
    TestEqual(TEXT("Medic earns effective HP only"),FrontierAidCredit::AlliedHealing(98.f,100.f,100.f,0.f),2.f);
    TestEqual(TEXT("No credit for recipient's own field"),FrontierAidCredit::AlliedHealing(98.f,100.f,100.f,1.f),0.f);
    TestEqual(TEXT("Scout under camouflage"),WeaponDamage(0,true),1.2f);
    TestEqual(TEXT("Assault under adrenaline"),WeaponDamage(1,true),1.15f);
    TestEqual(TEXT("Titan spin"),WeaponSpeed(4,true),1.5f);
    TestEqual(TEXT("Breach mitigation"),Defence(5,true,true),.65f);
    TestEqual(TEXT("Breach at five metres"),Breach(5,true,500.),1.4f);
    TestEqual(TEXT("No long range bonus"),Breach(5,true,500.01),1.f);
    TestEqual(TEXT("No passive bonus"),Breach(5,false,100.),1.f);
    TestTrue(TEXT("A shell shares its damage"),FMath::IsNearlyEqual(Payload(0)+6*Payload(1),1.f));
    for (int32 Role=0;Role<6;++Role)
        TestEqual(TEXT("No skill or shield outside activation"),
            WeaponDamage(Role,false)*WeaponSpeed(Role,false)*Defence(Role,false,false),1.f);
    return true;
}
#endif


bool AFrontierPilot::CanChoose() const
{
    if (CoopSize() || Shared->Survival.Active) return false;
    if (Shared->JobIndex!=0 || PilotGear->Magazines.Second || (PilotGear->Magazines.Other>=0 && PilotGear->Magazines.Other!=PilotGear->Holstered.Capacity) || !Shared->Defeated.IsEmpty() || !Campaign.Classes.IsValidIndex(RoleIndex) ||
        Shared->bCheckpoint || PilotGear->PowerCooldown>0 || PilotGear->PowerLeft>0 || PilotGear->Reload>0 || PilotGear->GunDelay>0) return false;
    const auto& Kit=Campaign.Classes[RoleIndex];
    return PilotGear->Ammo==Kit.Capacity && PilotGear->Life>=Kit.HP && FVector::Dist2D(Campaign.Spawn,Feet())<600;
}

int32 AFrontierPilot::SectorIndex() const
{
    if (!Shared->bShip) return FMath::Clamp(Shared->MapId==16 ? int32(Feet().X/5000) : FFrontierColony::Sector(Shared->MapId,Feet().X),
        0,Campaign.Maps[Shared->MapId-1].Sectors.Num()-1);
    // ShipMission.East: mission depth is Unity x + 12 m. Thresholds include the transfer tubes.
    if (Shared->bCheckpoint) return 4;
    const double Depth = Feet().Y * .01 + 12;
    return Depth < 38.8 ? 0 : Depth < 80.8 ? 1 : Depth < 126.8 ? 2 : Depth < 176.8 ? 3 : 4;
}

void AFrontierPilot::BuildDrone()
{
    if (Drone.Num()) return;
    auto* Sphere = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!Sphere) return;
    const FColor Blue(67,176,255), Steel(74,91,112);
    auto Part = [&](FName Label,FVector Offset,FVector Size,FColor Color)
    {
        auto* Item = Marker(Label,Color,Size);
        Item->SetStaticMesh(Sphere);
        Item->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
        Item->SetRelativeLocation(Offset);
        Drone.Add(Item);
    };
    Part(TEXT("Guardian"),FVector::ZeroVector,FVector(.51,.66,.38),Steel);
    Part(TEXT("Lens"),FVector(22,0,0),FVector(.16),Blue);
    for (int32 Side : {-1,1})
    {
        const FVector Offset(0,43*Side,0);
        Part(Side<0 ? TEXT("RotorL") : TEXT("RotorR"),Offset,FVector(.47,.43,.09),Blue);
        Part(Side<0 ? TEXT("HubL") : TEXT("HubR"),Offset,FVector(.42,.39,.17),Steel);
    }
}

void AFrontierPilot::ClearPower()
{
    PilotGear->PowerLeft = 0;
    RushTime=-1.f;
    ShockLeft=0.f;
    RushImpacts.Reset();
    bPowerVisualReset=true;
    bPowerVisualDirty=false;
    if (Campaign.Classes.IsValidIndex(RoleIndex))
        GetCharacterMovement()->MaxWalkSpeed = Campaign.Classes[RoleIndex].Speed*100;
}

bool AFrontierPilot::CanSupport(const AFrontierPilot& Ally) const
{
    // The expedition is cooperative. Never target hostile field agents, dormant
    // previews, other maps, dead pilots or players still inside the shuttle.
    if (!HasMissionAuthority() || !IsMissionRoleValid() || Shared!=Ally.Shared || Ally.IsCrewProxy() ||
        !Ally.bReady || !Ally.IsMissionRoleValid() || (RoleIndex!=2 && RoleIndex!=3) || PilotGear->PowerLeft<=0 ||
        !FrontierAbility::Valid(RoleIndex,Campaign.Classes[RoleIndex],*PilotGear) ||
        !FrontierAbility::Living(Ally.PilotGear->Life,Ally.Campaign.Classes[Ally.RoleIndex].HP) ||
        Deck.bOpen || Ally.Deck.bOpen || Shared->Shuttle || Range.Active() || Ally.Range.Active())
        return false;
    // The suit pump follows only its wearer. Allied care still requires the
    // original field, line of sight, same deck and a living, eligible recipient.
    if (RoleIndex==2 && this==&Ally) return true;
    const FVector Origin=RoleIndex==2 ? FieldAnchor : Feet();
    const FVector Target=Ally.Feet();
    if (!FrontierBalance::InsideField(RoleIndex,FVector::DistSquared(Origin,Target),Target.Z-Origin.Z))
        return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierSupport),false,this);
    if (this!=&Ally) Query.AddIgnoredActor(&Ally);
    const FVector Up(0,0,85);
    return !GetWorld()->LineTraceTestByChannel(Origin+Up,Target+Up,ECC_Visibility,Query);
}

float AFrontierPilot::IncomingMultiplier(float Incoming) const
{
    const bool Active=PilotGear->PowerLeft>0;
    const float Personal=FrontierBalance::Defence(RoleIndex,Active,false);
    if (Personal<=.75f || !HasMissionAuthority()) return Personal;
    const float Shield=FrontierBalance::Defence(RoleIndex,Active,true);
    const float Prevented=FrontierAidCredit::ProtectedHP(PilotGear->Life,Incoming,Personal,Shield);
    TArray<AFrontierPilot*,TInlineAllocator<2>> Technicians;
    for (const auto& Seat:Shared->Pilots)
    {
        auto* Source=Seat.Get();
        if (!Source || Source==this || Source->RoleIndex!=3 || !Source->CanSupport(*this)) continue;
        if (Prevented<=0) return Shield; // Includes read-only UI and VFX queries.
        Technicians.Add(Source);
    }
    if (Technicians.IsEmpty()) return Personal;
    const float Share=Prevented/(FMath::Max(1.f,Campaign.Classes[RoleIndex].HP)*Technicians.Num());
    for (auto* Source:Technicians) Source->CreditTeam(Share);
    return Shield;
}

bool AFrontierPilot::CanActivatePower() const
{
    if (!CanAcceptInput() ||
        Shared->Patrol.Panel!=INDEX_NONE || IsRushing() || PilotGear->PilotMotion.Dodging() ||
        PilotGear->PowerCooldown!=0.f || PilotGear->PowerLeft!=0.f) return false;
    const auto& Kit=Campaign.Classes[RoleIndex];
    return FrontierAbility::Valid(RoleIndex,Kit,*PilotGear) &&
        (RoleIndex!=5 || (Kit.Capacity>0 && PilotGear->Ammo>=0 && PilotGear->Ammo<=Kit.Capacity));
}

void AFrontierPilot::UpdatePower(float Seconds, bool bPressed,const FVector& Heading,bool bGroundRush)
{
    // PilotSkill, HeavyPilot and CycloneLaser. Cooldown starts on activation, even if the kit changes.
    if (!HasMissionAuthority() || !IsMissionRoleValid() || !FMath::IsFinite(Seconds) || Seconds<=0.f) return;
    const auto& Kit = Campaign.Classes[RoleIndex];
    if (!FrontierAbility::Valid(RoleIndex,Kit,*PilotGear)) return;
    if (bPressed && !Heading.ContainsNaN() && CanActivatePower())
    {
        PilotGear->PowerLeft = Kit.Duration;
        PilotGear->PowerCooldown = Kit.Cooldown;
        if (RoleIndex==5)
        {
            PilotGear->Ammo=Kit.Capacity;
            PilotGear->Reload=0.f;
        }
        FieldAnchor = Feet();
        if (RoleIndex==1) GetCharacterMovement()->MaxWalkSpeed = Kit.Speed*135;
        if (RoleIndex==4 && bGroundRush && GetCharacterMovement()->IsMovingOnGround())
        {
            RushHeading=Heading.SizeSquared2D()<.001 ? GetActorForwardVector().GetSafeNormal2D() : Heading.GetSafeNormal2D();
            RushImpacts.Reset();
            RushTime=0.f;
        }
        PlayCue(RoleIndex==4 ? TEXT("SpinUp") : TEXT("OrbCast"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_POWER class=%d duration=%.1f cooldown=%.1f"),RoleIndex,PilotGear->PowerLeft,PilotGear->PowerCooldown);
    }
    PilotGear->PowerCooldown=FrontierAbility::Elapse(PilotGear->PowerCooldown,Seconds);
    // Self and escorts get the very same pulse, including the first and last
    // partial ticks. The receiver's authoritative maximum determines the gain.
    if (RoleIndex==2 && PilotGear->PowerLeft>0.f)
    {
        const float Pulse=FMath::Min(Seconds,PilotGear->PowerLeft);
        for (int32 I=1;I<CoopSize();++I)
        {
            auto& Seat=Shared->Crew.Seat[I];
            if (!SupportInRange(Seat)) continue;
            const float Maximum=CrewLoadout(Seat.Role).HP;
            const float Before=Seat.HP;
            Seat.HP=FrontierBalance::Heal(Before,Maximum,Pulse);
            if (Seat.HP<=Before) continue;
            CreditTeam((Seat.HP-Before)/Maximum);
            SyncEscort(I);
        }
    }
    // Receiver-side healing means two overlapping fields cannot double a tick.
    // Projected health always uses the recipient's own equipment and talents.
    if (PilotGear->Life>0 && PilotGear->Life<Kit.HP)
    {
        const float SelfSeconds=RoleIndex==2 && CanSupport(*this) ? FMath::Min(PilotGear->PowerLeft,Seconds) : 0.f;
        float Exposure=SelfSeconds;
        TArray<AFrontierPilot*,TInlineAllocator<2>> Medics;
        float TotalExposure=0.f;
        if (Exposure<Seconds)
        {
            for (const auto& Seat:Shared->Pilots)
            {
                auto* Medic=Seat.Get();
                if (!Medic || Medic==this || Medic->RoleIndex!=2 || !Medic->CanSupport(*this)) continue;
                const float Coverage=FMath::Min(Seconds,Medic->PilotGear->PowerLeft);
                if (Coverage<=SelfSeconds) continue;
                Medics.Add(Medic);
                TotalExposure+=Coverage-SelfSeconds;
                Exposure=FMath::Max(Exposure,Coverage);
            }
        }
        const float Before=PilotGear->Life;
        // Never stack fields. A teammate can only fill the remainder of the
        // tick after the suit's last pulse. MVP excludes the entire self pulse.
        const float Personal=FrontierBalance::HealSelf(Before,Kit.HP,SelfSeconds);
        PilotGear->Life=FrontierBalance::Heal(Personal,Kit.HP,Exposure-SelfSeconds);
        if (TotalExposure>0.f && PilotGear->Life>Before)
        {
            const float Help=FrontierAidCredit::AlliedHealing(Before,PilotGear->Life,Kit.HP,SelfSeconds);
            if (Help>0.f)
                for (auto* Medic:Medics)
                    Medic->CreditTeam((Help/Kit.HP)*((FMath::Min(Seconds,Medic->PilotGear->PowerLeft)-SelfSeconds)/TotalExposure));
        }
    }
    if (PilotGear->PowerLeft<=0) return;
    bPowerVisualDirty=RoleIndex==0 || RoleIndex==3;
    if (RoleIndex==4)
    {
        // EnemyMovement.PushAway eases to rest. Keep completed entries until the
        // dash ends so the impact wave can never hit the same unit a second time.
        for (auto& Impact:RushImpacts)
        {
            if (Impact.Elapsed>=Impact.Duration) continue;
            const double Old=FrontierTitanRush::Push(Impact.Elapsed/Impact.Duration);
            Impact.Elapsed=FMath::Min(Impact.Elapsed+Seconds,Impact.Duration);
            const double Now=FrontierTitanRush::Push(Impact.Elapsed/Impact.Duration);
            const FVector Shift=Impact.Push*(Now-Old);
            const int32 Count=FMath::Max(1,FMath::CeilToInt(Shift.Size()/32.));
            for (int32 I=0;I<Count;++I)
            {
                if (Shared->bShip ? Shared->Patrol.Repel(*this,Impact.Index,Shift/Count) : Shared->Field.Repel(*this,Impact.Index,Shift/Count)) continue;
                Impact.Elapsed=Impact.Duration;
                break;
            }
        }
    }
    PilotGear->PowerLeft=FrontierAbility::Elapse(PilotGear->PowerLeft,Seconds);
    if (PilotGear->PowerLeft<=0) ClearPower();
}

void AFrontierPilot::AdvanceRush(float Seconds)
{
    if (!HasMissionAuthority() || !IsMissionRoleValid() || RoleIndex!=4 || !Career ||
        !IsRushing() || !FMath::IsFinite(Seconds) || Seconds<=0.f || RushHeading.ContainsNaN() ||
        !RushHeading.IsNormalized() || PilotGear->Life<=0.f || PilotGear->PowerLeft<=0.f) return;
    auto* Move=GetCharacterMovement();
    if (!Move->IsMovingOnGround()) { RushTime=-1.f; return; }
    Move->StopMovementImmediately();
    const auto* Capsule=GetCapsuleComponent();
    const auto Shape=Capsule->GetCollisionShape();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierRush),false,this);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    const FVector Lift(0,0,Move->MaxStepHeight+5.);
    const float Power=90.f*FrontierBase::Rush(Career->ForRole(RoleIndex).Talents,Career->GetColony());
    auto Strike=[&](const FVector& From,const FVector& To,bool bCrash)
    {
        if (Shared->bShip) Shared->Patrol.Rush(*this,From,To,bCrash,Power);
        else Shared->Field.Rush(*this,From,To,bCrash,Power);
    };

    const double Old=FrontierTitanRush::Travel(RushTime);
    RushTime=FMath::Min(FrontierTitanRush::Seconds,RushTime+Seconds);
    double Left=FrontierTitanRush::Travel(RushTime)-Old;
    bool Contact=false;
    while (Left>.001 && !Contact)
    {
        // Find the capsule height at the next foothold, including ramps.
        // The second sweep moves the real pawn. Never teleport or slide around a corner.
        const double Step=FMath::Min(40.,Left);
        const FVector Start=GetActorLocation(), Candidate=Start+RushHeading*Step;
        const bool Locked=Shared->bShip ? !Shared->Patrol.CanRushTo(Start,Candidate) :
            (Shared->bCheckpoint ? Candidate.X<=Campaign.Gate.X :
            Shared->JobIndex<Campaign.Jobs.Num() && Candidate.X>=Campaign.Gate.X);
        FHitResult Floor;
        if (Locked || !GetWorld()->SweepSingleByChannel(Floor,Candidate+Lift,Candidate-Lift,
                FQuat::Identity,Capsule->GetCollisionObjectType(),Shape,Query,Response) ||
            !Move->IsWalkable(Floor) || FMath::Abs(Floor.Location.Z+2.15-Start.Z)>Move->MaxStepHeight)
        {
            Contact=true;
            break;
        }
        const FVector From=Feet();
        FHitResult Hit;
        AddActorWorldOffset(Floor.Location+FVector(0,0,2.15)-Start,true,&Hit);
        Move->bForceNextFloorCheck=true;
        const FVector To=Feet();
        Strike(From,To,false);
        Contact=Hit.bBlockingHit || FVector::DistSquared2D(GetActorLocation(),Candidate)>.1;
        Left-=Step;
    }
    if (Contact)
    {
        RushWall=Feet();
        Strike(RushWall,RushWall,true);
        ShockLeft=FrontierTitanRush::Shock;
        PlayCue(TEXT("OrbCast"));
    }
    if (Contact || RushTime>=FrontierTitanRush::Seconds) RushTime=-1.f;
}

bool AFrontierPilot::RushContact(int32 Index,const FVector& Start,const FVector& End,
    const FVector& Target,float Radius,int32 Rank,bool bWave)
{
    if (!HasMissionAuthority() || RoleIndex!=4 || !IsRushing() || PilotGear->PowerLeft<=0.f ||
        PilotGear->Life<=0.f || Start.ContainsNaN() || End.ContainsNaN() || Target.ContainsNaN() ||
        !FMath::IsFinite(Radius) || Radius<=0.f) return false;
    const FVector Near=bWave?End:FMath::ClosestPointOnSegment(Target,Start,End);
    if (FMath::Abs(Target.Z-Near.Z)>135. ||
        FVector::DistSquared(Target,Near)>FMath::Square(Radius+(bWave?525.:88.)) ||
        RushImpacts.ContainsByPredicate([Index](const FRushImpact& I){ return I.Index==Index; })) return false;
    const FVector Lift(0,0,96);
    if (GetWorld()->LineTraceTestByChannel(Near+Lift,Target+Lift,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FrontierRushContact),false,this))) return false;
    const FVector Side(-RushHeading.Y,RushHeading.X,0);
    const FVector Offset=Target-End;
    double Sign=FVector::DotProduct(Offset,Side);
    if (FMath::Abs(Sign)<5) Sign=RushImpacts.Num()%2 ? 1.:-1.;
    const auto Away=bWave && Offset.SizeSquared2D()>100 ? Offset : Side*FMath::Sign(Sign)+RushHeading*.36;
    const double Distance=(bWave?900.:700.)*(Rank==3?.13:Rank==2?.60:1.);
    RushImpacts.Add(FRushImpact{Index,Away.GetSafeNormal2D()*Distance,Rank==3?.25f:.48f,0.f});
    return true;
}

bool AFrontierPilot::PushEnemy(FVector& Base,const FVector& Delta,float Radius) const
{
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierRushImpulse),false,this);
    const FVector Next=Base+Delta, Up(0,0,45);
    FHitResult Floor;
    if (!GetWorld()->LineTraceSingleByChannel(Floor,Next+Up,Next-Up,ECC_Visibility,Query) ||
        !GetCharacterMovement()->IsWalkable(Floor)) return false;
    const FVector Lift(0,0,Radius+9.);
    if (GetWorld()->SweepTestByChannel(Base+Lift,Floor.ImpactPoint+Lift,FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query)) return false;
    Base=Floor.ImpactPoint;
    return true;
}

void FFrontierField::Rush(AFrontierPilot& P,const FVector& Start,const FVector& End,bool bWave,float DamageValue)
{
    if (!P.HasMissionAuthority() || !P.IsMissionRoleValid() || P.RoleIndex!=4 || !P.IsRushing() ||
        !FMath::IsFinite(DamageValue) || DamageValue<=0.f) return;
    if (P.Shared->bCheckpoint)
    {
        if (!P.Shared->Duel.bActive || P.Shared->Duel.HP<=0 ||
            !P.RushContact(Leader,Start,End,P.BossPosition(),FrontierBalance::BossRadius(P.Shared->MapId),3,bWave)) return;
        DamageValue*=FrontierBalance::BossPenetration(P.Shared->MapId,P.Campaign.Classes[P.RoleIndex].TalentMask);
        const float ArmorBefore=P.Shared->Duel.Armor;
        const float PreviousPool=P.Shared->Duel.HP+ArmorBefore;
        P.Shared->Duel.Hit(DamageValue);
        if (Agents.IsValidIndex(Leader)) Agents[Leader].Disengage.Contact();
        P.CreditDamage(PreviousPool,P.Shared->Duel.HP+P.Shared->Duel.Armor,P.Shared->BossId);
        P.Shared->WorldFx.BossHit(P,P.BossPosition()+FVector(0,0,156.*FrontierBalance::BossScale(P.Shared->MapId)),
            P.BossPosition()-Start,DamageValue,ArmorBefore);
        if (P.Shared->Duel.HP<=0 && P.CanRecordCareer())
            P.bCareerWriteError|=!P.Career->RecordBoss(P.RoleIndex,P.Shared->MapId);
        if (Agents.IsValidIndex(Leader))
        {
            Agents[Leader].Action=false;
            Agents[Leader].Delay=FMath::Max(.34f,Agents[Leader].Delay);
        }
        return;
    }
    // Breakable mission objectives and consoles require their normal interactions.
    for (int32 Index=0;Index<Agents.Num();++Index)
    {
        auto& A=Agents[Index];
        if (A.Boss || A.HP<=0 || !A.Visible) continue;
        const int32 Rank=FrontierEncounters::Species[A.Id].Rank;
        if (!P.RushContact(Index,Start,End,A.Feet,130.f*(.46f+.045f*Rank),Rank,bWave)) continue;
        HitAgent(P,A,A.Feet+FVector(0,0,86),(A.Feet-Start).GetSafeNormal(),DamageValue);
        A.Flash=.12f;
        A.Action=false;
        A.Delay=FMath::Max(A.Delay,Rank==2?.78f:1.05f);
        A.Notice=5;
        Refresh=0;
        if (A.HP>0) P.PlayCue(TEXT("Hit"));
    }
}

bool FFrontierField::Repel(AFrontierPilot& P,int32 Index,const FVector& Delta)
{
    // Map 16's Commander uses an independent scripted encounter, without a field agent.
    if (!Agents.IsValidIndex(Index)) return false;
    auto& A=Agents[Index];
    if (A.HP<=0 || A.Boss!=P.Shared->bCheckpoint) return false;
    const FVector Next=A.Feet+Delta;
    if (A.Boss ? Next.X<P.Campaign.Gate.X+170. || Next.X>P.Campaign.Exit.X+145. ||
        FMath::Abs(Next.Y)>(P.Shared->MapId==2?1020.:1980.) : Next.X>P.Campaign.Gate.X-65.) return false;
    if (A.Boss && FrontierMilestone::IsMap(P.Shared->MapId) && !FitsBoss(P,A.Feet,Next)) return false;
    const bool Moved=P.PushEnemy(A.Feet,Delta,A.Boss?FrontierBalance::BossRadius(P.Shared->MapId):60.f+6.f*FrontierEncounters::Species[A.Id].Rank);
    if (Moved) Refresh=0;
    return Moved;
}

// Consume cosmetic requests after the authoritative frame, even when a
// terminal, a death or a cutscene bypasses PresentMission. Never build
// meshes or mutate visibility from a combat rule.
void AFrontierPilot::PresentPower()
{
    const bool Reset=bPowerVisualReset, Refresh=bPowerVisualDirty;
    bPowerVisualReset=bPowerVisualDirty=false;
    if ((!Reset && !Refresh) || !HasMissionView() || !Suit || !PilotGear) return;
    if (Reset)
    {
        for (auto& Light:RushLights) if (Light) Light->SetVisibility(false);
        for (auto& Item:Drone) if (Item) Item->SetVisibility(false);
        if (Suit->IsVisible())
            if (auto* Armor=Suit->GetChildActor()) Armor->SetActorHiddenInGame(false);
    }
    if (!Refresh || PilotGear->PowerLeft<=0 || !Campaign.Classes.IsValidIndex(RoleIndex)) return;
    if (RoleIndex==0 && Campaign.Classes[RoleIndex].Duration-PilotGear->PowerLeft>=.27f)
    {
        if (auto* Armor=Suit->GetChildActor(); Armor && !Armor->IsHidden()) Armor->SetActorHiddenInGame(true);
    }
    if (RoleIndex!=3) return;
    BuildDrone();
    const FVector Pivot(-48,105,142+14*FMath::Sin(GetWorld()->GetTimeSeconds()*4));
    for (int32 I=0; I<Drone.Num(); ++I)
    {
        if (!Drone[I]->IsVisible()) Drone[I]->SetVisibility(true);
        Drone[I]->SetRelativeLocation(Pivot + FVector(I==1 ? 22 : 0, I<2 ? 0 : I<4 ? -43 : 43, 0));
    }
}

void AFrontierPilot::RushEffects(float Seconds)
{
    constexpr int32 Segments=16;
    if (!IsRushing() && ShockLeft<=0)
    {
        if (!RushLights.IsEmpty() && (RushLights[0]->IsVisible() || RushLights.Last()->IsVisible()))
            for (auto& Lamp:RushLights) Lamp->SetVisibility(false);
        return;
    }
    if (RushLights.IsEmpty())
    {
        auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        UMaterialInstanceDynamic* Glow=Signal?UMaterialInstanceDynamic::Create(Signal,this):nullptr;
        if (Glow) Glow->SetVectorParameterValue(TEXT("Color"),FLinearColor(2.2f,.45f,.04f));
        for (int32 I=0;I<Segments+2;++I)
        {
            auto* Lamp=Marker(NAME_None,FColor(255,154,58),FVector(.01));
            if (Glow) Lamp->SetMaterial(0,Glow);
            RushLights.Add(Lamp);
        }
    }
    const double Age=IsRushing()?RushTime/FrontierTitanRush::Seconds:0.;
    const double Lean=FMath::Sin(Age*PI);
    if (IsRushing() && !bEyes)
    {
        const FVector Along=GetActorQuat().UnrotateVector(RushHeading);
        Suit->SetRelativeRotation(FQuat(FVector(-Along.Y,Along.X,0),Lean*.22));
    }
    const FVector Side(-RushHeading.Y,RushHeading.X,0);
    for (int32 I=0;I<2;++I)
    {
        auto* Lamp=RushLights[I].Get();
        Lamp->SetVisibility(IsRushing());
        if (!IsRushing()) continue;
        const double Length=FMath::Min(215.,FrontierTitanRush::Travel(RushTime));
        Lamp->SetWorldLocationAndRotation(Feet()+Side*(I?42.:-42.)-RushHeading*Length*.5+FVector(0,0,66),
            RushHeading.Rotation());
        Lamp->SetWorldScale3D(FVector(Length*.01,.035,.025+.032*Lean));
    }
    const double T=1.-ShockLeft/FrontierTitanRush::Shock;
    const double Radius=525.*FrontierTitanRush::Push(T);
    for (int32 I=0;I<Segments;++I)
    {
        auto* Lamp=RushLights[2+I].Get();
        Lamp->SetVisibility(ShockLeft>0);
        if (ShockLeft<=0) continue;
        const FRotator Turn(0,I*(360./Segments),0);
        const FVector At=RushWall+FVector(0,0,12)+Turn.Vector()*Radius;
        if (GetWorld()->LineTraceTestByChannel(RushWall+FVector(0,0,20),At,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FrontierShock),false,this))) Lamp->SetVisibility(false);
        Lamp->SetWorldLocationAndRotation(At,Turn);
        Lamp->SetWorldScale3D(FVector(.13*(1.-T),.0035*Radius+.03,.055*(1.-T)));
    }
    // FollowFloor resets the camera transform each frame. This impulse does not move the aim ray.
    const double Clock=GetWorld()->GetTimeSeconds(), Amplitude=IsRushing()?.32:1.-T;
    View->AddLocalRotation(FRotator(FMath::Sin(94.*Clock)*.65*Amplitude,0,FMath::Sin(69.*Clock)*.48*Amplitude));
    ShockLeft=FMath::Max(0.f,ShockLeft-Seconds);
    if (ShockLeft<=0 && !IsRushing()) for (auto& Lamp:RushLights) Lamp->SetVisibility(false);
}
