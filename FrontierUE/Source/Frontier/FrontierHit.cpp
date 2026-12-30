#include "FrontierHit.h"
#include "FrontierGame.h"
#include "FrontierBalance.h"
#include "FrontierCareer.h"
#include "Engine/World.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#endif

// Both the ship and the surface use the same occupied volumes for aiming
// and dealing damage. No mesh socket, ragdoll, camera or widget is queried.
FFrontierHit::FContact FFrontierHit::Trace(const AFrontierPilot& Lead,const AFrontierPilot& Shooter,
                                         const FVector& Ray)
{
    FContact Hit;
    const bool Crew=&Lead!=&Shooter;
    const auto& M=*Lead.Shared;
    const auto& Seat=M.Crew.Seat[Shooter.CrewSlot];
    const int32 Role=Crew?Seat.Role:Lead.RoleIndex;
    const FVector Origin=Crew?Seat.At+FVector(0,0,123):Lead.GetActorLocation()+FVector(0,0,25);
    Hit.Point=Origin;
    if (!Lead.Campaign.Classes.IsValidIndex(Role) || Origin.ContainsNaN() ||
        Ray.ContainsNaN() || !Ray.IsNormalized()) return Hit;
    const auto& Kit=Crew?Lead.CrewLoadout(Role):Lead.Campaign.Classes[Role];
    const double Range=Kit.Range*100.;
    if (!(Range>0. && Range<=100000.)) return Hit;
    const FVector Muzzle=Crew ? Origin+Ray.Rotation().RotateVector(Kit.Muzzle-FVector(0,0,123)) : Lead.MuzzleLocation();
    if (Muzzle.ContainsNaN()) return Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierFire),false,&Lead);
    FHitResult Block;
    auto* World=Lead.GetWorld();
    // A lateral obstruction cancels this pellet even when the centre line
    // is clear. At point-blank range we can still hit a crate if both paths
    // meet the same solid. Damage is applied at the centre-line contact.
    if (FFrontierWorld::TraceSight(*World,Block,Origin,Muzzle,Query))
    {
        Hit.Point=Block.ImpactPoint;
        FHitResult Direct;
        if (!Block.bStartPenetrating && Block.GetComponent() &&
            FFrontierWorld::TraceSight(*World,Direct,Origin,Origin+Ray*FMath::Min(Range,(Muzzle-Origin).Size()),
                                       Query) && !Direct.bStartPenetrating &&
            Direct.GetComponent()==Block.GetComponent() && Direct.Item==Block.Item)
        {
            Hit.Point=Direct.ImpactPoint;
            Hit.Surface=Direct.GetComponent();
        }
        return Hit;
    }
    Hit.Point=Origin+Ray*Range;
    double Limit=Range;
    if (FFrontierWorld::TraceSight(*World,Block,Origin,Hit.Point,Query))
    {
        Hit.Surface=Block.GetComponent();
        Hit.Point=Block.ImpactPoint;
        if (Block.bStartPenetrating) { Hit.Surface=nullptr; return Hit; }
        Limit=Block.Distance;
    }
    if (Limit<=0.) return Hit;
    const FString* Key=nullptr;
    auto Consider=[&](int32 Id,const FrontierAim::TTarget<FVector>& Body,const FString* Stable)
    {
        if (Body.Height<=0. || Body.Base.ContainsNaN() ||
            FVector::DistSquared2D(Body.Base,Origin)>FMath::Square(Limit+Body.Radius+1.e-5)) return;
        const double Contact=Body.Contact(Origin,Ray,Limit);
        if (!(Contact>=0. && Contact<=Limit)) return;
        // A coincident solid always wins. Overlapping actors prefer a stable
        // mission identity, so restoring a different array order is harmless.
        if (Contact==Limit && ((Hit.Index==INDEX_NONE && Hit.Surface) ||
            (Hit.Index!=INDEX_NONE && (!Key || !Stable || Key->Compare(*Stable)<=0)))) return;
        Hit.Index=Id;
        Key=Stable;
        Limit=Contact;
    };
    if (M.bShip)
    {
        const int32 Sector=Lead.SectorIndex();
        for (int32 I=0;I<M.Patrol.Guards.Num();++I)
            Consider(I,M.Patrol.AimTarget(I,Sector),&M.Patrol.Guards[I].ObjectId);
    }
    else if (M.bCheckpoint)
        Consider(FrontierAim::Boss,M.Field.AimTarget(Lead,FrontierAim::Boss),&M.BossId);
    else
    {
        Consider(FrontierAim::Device,M.Field.AimTarget(Lead,FrontierAim::Device),nullptr);
        for (int32 I=0;I<M.Field.Agents.Num();++I)
            Consider(I,M.Field.AimTarget(Lead,I),&M.Field.Agents[I].ObjectId);
    }
    if (Hit.Index!=INDEX_NONE)
    {
        Hit.Point=Origin+Ray*Limit;
        Hit.Surface=nullptr;
    }
    // A weapon offset to the right can clip a corner where the centre ray
    // is clear. Only a genuinely visible impact is allowed to change HP.
    if ((Hit.Index!=INDEX_NONE || Hit.Surface) &&
        FFrontierWorld::TraceSight(*World,Block,Muzzle,Hit.Point,Query) &&
        (!Hit.Surface || Block.GetComponent()!=Hit.Surface))
    {
        Hit.Point=Block.ImpactPoint;
        Hit.Index=INDEX_NONE;
        Hit.Surface=nullptr;
    }
    return Hit;
}

// Local AI can choose a direction, never a victim or a confirmed hit. On
// trigger acceptance the resolver traces again, including outer pellets.
bool FFrontierHit::Select(const AFrontierPilot& Lead,const AFrontierPilot& Shooter,FVector& Ray)
{
    const auto& M=*Lead.Shared;
    const auto& Seat=M.Crew.Seat[Shooter.CrewSlot];
    const auto& Kit=Lead.CrewLoadout(Seat.Role);
    const auto From=Seat.At+FVector(0,0,123);
    const int32 Sector=M.bShip?Lead.SectorIndex():0;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierEscortAim),false,&Lead);
    const FString* Key=nullptr;
    double Best=Kit.Range*100.;
    auto Consider=[&](const FrontierAim::TTarget<FVector>& Body,const FString& Stable)
    {
        if (Body.Height<=0. || Body.Base.ContainsNaN()) return;
        const auto Point=Body.Base+FVector(0,0,Body.Height*.52);
        const auto Direction=(Point-From).GetSafeNormal();
        if (!Direction.IsNormalized()) return;
        const double Distance=Body.Contact(From,Direction,Best);
        if (!(Distance>=0. && Distance<=Best) || (Key && Distance==Best && Key->Compare(Stable)<=0)) return;
        const FVector Muzzle=From+Direction.Rotation().RotateVector(Kit.Muzzle-FVector(0,0,123));
        const auto Contact=From+Direction*Distance;
        auto Blocked=[&](const FVector& A,const FVector& B)
        {
            FHitResult Cover;
            return FFrontierWorld::TraceSight(*Lead.GetWorld(),Cover,A,B,Query);
        };
        if (Blocked(From,Contact) || Blocked(From,Muzzle) || Blocked(Muzzle,Contact)) return;
        Best=Distance;
        Key=&Stable;
        Ray=Direction;
    };
    if (M.bShip)
        for (int32 I=0;I<M.Patrol.Guards.Num();++I)
            Consider(M.Patrol.AimTarget(I,Sector),M.Patrol.Guards[I].ObjectId);
    else if (M.bCheckpoint)
        Consider(M.Field.AimTarget(Lead,FrontierAim::Boss),M.BossId);
    else
        for (int32 I=0;I<M.Field.Agents.Num();++I)
            Consider(M.Field.AimTarget(Lead,I),M.Field.Agents[I].ObjectId);
    return Key!=nullptr;
}

FVector FFrontierHit::Resolve(AFrontierPilot& Lead,AFrontierPilot& Shooter,const FVector& Ray,float Damage)
{
    if (!Lead.HasMissionAuthority() || !Shooter.HasAuthority() || Lead.Shared!=Shooter.Shared ||
        !Ray.IsNormalized() || Ray.ContainsNaN() || !(Damage>0.f && Damage<=2.e6f)) return FVector::ZeroVector;
    auto& M=*Lead.Shared;
    const int32 Slot=Shooter.CrewSlot;
    if (Slot<0 || Slot>=3 || M.Pilots[Slot].Get()!=&Shooter || (Slot==0)!=(&Lead==&Shooter) ||
        (Slot ? !Lead.CoopAllyAlive(Slot) || M.AttackAccount!=Shooter.ActiveAccount() :
                !(Lead.PilotGear->Life>0.f) || M.AttackAccount!=0)) return FVector::ZeroVector;
    const auto Hit=Trace(Lead,Shooter,Ray);
    const auto& Point=Hit.Point;
    const bool Body=Hit.Index!=INDEX_NONE;
    if (Body && !Slot)
        Damage*=FrontierBalance::Breach(Lead.RoleIndex,Lead.PilotGear->PowerLeft>0,
            FVector::Dist(Lead.GetActorLocation()+FVector(0,0,25),Point));
    if (Hit.Index==FrontierAim::Boss)
    {
        const auto& Kit=Slot?Lead.CrewLoadout(Shooter.RoleIndex):Lead.Campaign.Classes[Lead.RoleIndex];
        Damage*=FrontierBalance::BossPenetration(M.MapId,Kit.TalentMask);
        const float Armor=M.Duel.Armor;
        const float Pool=M.Duel.HP+Armor;
        M.Duel.Hit(Damage);
        if (M.Field.Agents.IsValidIndex(M.Field.Leader)) M.Field.Agents[M.Field.Leader].Disengage.Contact();
        Lead.CreditDamage(Pool,M.Duel.HP+M.Duel.Armor,M.BossId);
        M.WorldFx.BossHit(Lead,Point,Ray,Damage,Armor);
        if (M.Duel.HP<=0 && Lead.CanRecordCareer())
            Lead.bCareerWriteError|=!Lead.Career->RecordBoss(Lead.RoleIndex,M.MapId);
    }
    else if (Hit.Index==FrontierAim::Device)
    {
        auto& HP=M.Field.Breakable;
        HP=FMath::Max(0.f,HP-Damage);
        M.WorldFx.Contact(Lead,Point,Ray,Lead.Campaign.Jobs[0].Point.Z,0,0,HP<=0,false);
        Lead.PlayCue(TEXT("Hit"));
    }
    else if (Body && M.bShip)
    {
        auto& Target=M.Patrol.Guards[Hit.Index];
        const float Armor=Target.HP.Armor;
        M.Patrol.HitGuard(Lead,&Target,Damage);
        if (Lead.HasMissionView()) Target.Figure.Recoil(Ray,Damage,Armor>0,Armor>0 && Target.HP.Armor<=0,M.Patrol.Time);
        M.WorldFx.Contact(Lead,Point,Ray,Target.Location.Z,Armor,Target.HP.Armor,!Target.Alive(),Target.Post.Sector==4);
    }
    else if (Body)
    {
        M.Field.HitAgent(Lead,M.Field.Agents[Hit.Index],Point,Ray,Damage);
        if (Slot) M.Field.UnlockCoop(Lead);
    }
    M.WorldFx.Impact(Lead,Point,Damage,Hit.Surface,Body);
    return Point;
}

#if WITH_DEV_AUTOMATION_TESTS
// Isolated authority probe. Elevating the test lane keeps it clear of authored
// geometry without bypassing Chaos, the actual mission or the equipped class.
bool FFrontierHit::Verify(AFrontierPilot& Lead)
{
    if (!Lead.HasMissionAuthority() || !Lead.bCheckRun || !Lead.IsWeaponReady() || Lead.Shared->bCheckpoint)
        return false;
    auto& M=*Lead.Shared;
    const int32 Role=Lead.RoleIndex;
    const double Range=Lead.Campaign.Classes[Role].Range*100.;
    const auto Original=Lead.GetActorTransform();
    const FVector Centre=Original.GetLocation()+FVector(0,0,50000.);
    const FVector Ray=FVector::ForwardVector;
    TGuardValue<float> Pitch(Lead.AimPitch,0.f);
    TGuardValue<int32> Auto(Lead.AutoTarget,INDEX_NONE);
    TGuardValue<float> NoFlash(Lead.Flash,0.f);
    Lead.SetActorLocationAndRotation(Centre,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
    const FVector Origin=Centre+FVector(0,0,25);
    const auto Add=[&](const TCHAR* Name)
    {
        if (M.bShip)
        {
            const int32 Index=M.Patrol.Guards.AddDefaulted();
            auto& Target=M.Patrol.Guards[Index];
            Target.ObjectId=Name;
            Target.HP.Life=Target.MaxHP=100;
            Target.Post.Id=25;
            Target.Post.Sector=Lead.SectorIndex();
            return Index;
        }
        const int32 Index=M.Field.Agents.AddDefaulted();
        auto& Target=M.Field.Agents[Index];
        Target.ObjectId=Name;
        Target.HP=100;
        Target.Id=25;
        Target.Visible=true;
        return Index;
    };
    const int32 Front=Add(TEXT("QA-B"));
    const int32 Back=Add(TEXT("QA-A"));
    auto At=[&](int32 Id)->FVector&
    {
        return M.bShip?M.Patrol.Guards[Id].Location:M.Field.Agents[Id].Feet;
    };
    auto HP=[&](int32 Id)->float&
    {
        return M.bShip?M.Patrol.Guards[Id].HP.Life:M.Field.Agents[Id].HP;
    };
    const auto Test=[&](const FVector& Direction){ return Trace(Lead,Lead,Direction); };
    const FVector Base=Lead.Feet();
    At(Front)=Base+Ray*480.;
    At(Back)=Base+Ray*660.;
    bool OK=Test(Ray).Index==Front && Test(-Ray).Index==INDEX_NONE &&
            Test(Ray*1.1).Index==INDEX_NONE && Test(FVector::ZeroVector).Index==INDEX_NONE;
    const auto Check=[&](bool Pass,const TCHAR* Case)
    {
        if (!Pass) UE_LOG(LogTemp,Error,TEXT("FRONTIER_RAY FAIL case=%s index=%d front=%d back=%d"),
            Case,Test(Ray).Index,Front,Back);
        OK &= Pass;
    };
    Check(OK,TEXT("direction"));
    Lead.RefreshAim();
    Check(Lead.AimBody==Front && !Lead.AimSurface.IsValid() && Lead.SightPoint().Equals(Test(Ray).Point,.01),
        TEXT("pro preview hits nearest body"));
    At(Back)=At(Front);
    Check(Test(Ray).Index==Back,TEXT("coincident"));
    At(Back)=Base+Ray*660.;
    HP(Front)=0;
    Check(Test(Ray).Index==Back,TEXT("dead"));
    HP(Front)=100;
    At(Front)=Base+Ray*(Range+300.);
    At(Back)=Base+Ray*(Range+500.);
    Check(Test(Ray).Index==INDEX_NONE && Test(Ray).Point.Equals(Origin+Ray*Range,.01),TEXT("range"));
    At(Front)=Base+Ray*480.;
    auto* Block=NewObject<UBoxComponent>(&M);
    Block->SetGenerateOverlapEvents(false);
    Block->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Block->SetCollisionResponseToAllChannels(ECR_Ignore);
    Block->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Block->InitBoxExtent(FVector(8,150,150));
    Block->SetWorldLocation(Origin+Ray*360.);
    Block->RegisterComponent();
    const auto Cover=Test(Ray);
    Check(Cover.Index==INDEX_NONE && Cover.Surface==Block,TEXT("cover"));
    Lead.RefreshAim();
    Check(Lead.AimBody==INDEX_NONE && Lead.AimSurface.Get()==Block && Lead.SightPoint().Equals(Cover.Point,.01),
        TEXT("pro preview stops at cover"));
    Resolve(Lead,Lead,Ray,10.f);
    Check(HP(Front)==100 && HP(Back)==100,TEXT("HP"));
    // A diagonal through the square traversal hull can pass 78 cm from
    // the centre, missing even the wide reinforcing rings. The same ray
    // through the centre must stop on the visible shell, not the box.
    auto* Tank=NewObject<UBoxComponent>(&M);
    Tank->SetGenerateOverlapEvents(false);
    Tank->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Tank->SetCollisionResponseToAllChannels(ECR_Ignore);
    Tank->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Tank->InitBoxExtent(FVector(62.5,62.5,112.5));
    Tank->ComponentTags.Add(TEXT("FrontierRoundTank"));
    // Far enough along the lane for even the widest muzzle offset (49 cm)
    // to clear the shell before converging on the guard.
    Tank->SetWorldLocationAndRotation(Origin+Ray*315.,FRotator(0,45,0));
    Tank->RegisterComponent();
    const auto Shell=Test(Ray);
    Lead.RefreshAim();
    Check(Shell.Index==INDEX_NONE && Shell.Surface==Tank && Shell.Point.Equals(Origin+Ray*261.,.1) &&
          Lead.AimSurface.Get()==Tank && Lead.SightPoint().Equals(Shell.Point,.01),TEXT("tank shell"));
    for (double Side:{-78.,78.})
    {
        Tank->SetWorldLocation(Origin+Ray*315.+FVector(0,Side,0));
        FHitResult Raw;
        const FCollisionQueryParams Sight(SCENE_QUERY_STAT(FrontierTankQA),false,&Lead);
        Check(Lead.GetWorld()->LineTraceSingleByChannel(Raw,Origin,Origin+Ray*340.,ECC_Visibility,Sight) &&
            Raw.GetComponent()==Tank,TEXT("tank corner intersects traversal hull"));
        Lead.RefreshAim();
        Check(Lead.AimSurface.Get()==Block && Lead.SightPoint().Equals(Cover.Point,.01),TEXT("cover behind tank corner"));
        Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Lead.RefreshAim();
        Check(Lead.AimBody==Front && !Lead.AimSurface.IsValid() && Test(Ray).Index==Front,
              TEXT("enemy behind tank corner"));
        Block->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    }
    Tank->DestroyComponent();
    Block->SetBoxExtent(FVector(2));
    Block->SetWorldLocation((Lead.MuzzleLocation()+Origin)*.5);
    Check(Test(Ray).Index==INDEX_NONE,TEXT("barrel"));
    Lead.RefreshAim();
    Check(Lead.AimBody==INDEX_NONE && Lead.SightPoint().Equals(Test(Ray).Point,.01),TEXT("pro muzzle occlusion"));
    Block->SetBoxExtent(FVector(2,240,240));
    const auto Close=Test(Ray);
    Check(Close.Index==INDEX_NONE && Close.Surface==Block &&
          FMath::Abs(Close.Point.Y-Origin.Y)<.01 && FMath::Abs(Close.Point.Z-Origin.Z)<.01,TEXT("close"));
    Block->DestroyComponent();
    const auto Visible=Test(Ray);
    Check(Visible.Index==Front && !Visible.Surface,TEXT("visible"));
    {
        TGuardValue<float> Fall(M.WorldFx.DownAge,4.f);
        TGuardValue<FVector> Kick(M.WorldFx.DownImpulse,FVector(375,-42,15));
        const auto DuringFall=Test(Ray);
        Check(DuringFall.Index==Front && DuringFall.Point.Equals(Visible.Point,.001) &&
              Lead.GetActorLocation().Equals(Centre,.001),TEXT("ragdoll"));
    }
    if (M.bShip) M.Patrol.Guards.SetNum(Front,EAllowShrinking::No);
    else M.Field.Agents.SetNum(Front,EAllowShrinking::No);
    Lead.SetActorTransform(Original,false,nullptr,ETeleportType::TeleportPhysics);
    Check(Lead.GetActorTransform().Equals(Original,.001),TEXT("restore"));
    OK &= M.WorldFx.VerifyBlast(Lead);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_HIT %s map=%d role=%d ship=%d"),
        OK?TEXT("PASS"):TEXT("FAIL"),M.MapId,Role,int32(M.bShip));
    return OK;
}
#endif
